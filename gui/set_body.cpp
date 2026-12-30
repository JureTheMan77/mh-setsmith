#include "set_body.h"

#include <algorithm>
#include <functional>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QToolButton>
#include <QVBoxLayout>

#include "card_parts.h"
#include "cost_section.h"
#include "damage_worker.h"
#include "exclusion_list.h"
#include "flow_layout.h"
#include "hunter_kind.h"
#include "icons.h"
#include "monster_state.h"
#include "owned_state.h"
#include "rarity_colors.h"
#include "search_session/decoration_placement.h"
#include "search_session/set_costing.h"
#include "search_session/weapon_damage.h"
#include "search_session/weapon_in_set.h"
#include "shown_gear.h"
#include "slot_row.h"
#include "song_words.h"
#include "user_data/weapon_paths.h"
#include "weapon_section.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    // the columns of the pieces and the weapon
    enum column { ICON = 0, LEAVE_OUT, NAME, DEFENCE, SLOTS, JEWELS, COLUMNS };

    // the jewels with their counts, in the order of the first one
    std::vector<std::pair<int, int>> counted_jewels(const std::vector<int>& jewels) {
        std::vector<std::pair<int, int>> counted;
        for (const int id : jewels) {
            const auto found = std::ranges::find_if(counted, [id](const std::pair<int, int>& entry) { return entry.first == id; });
            if (found != counted.end()) {
                found->second++;
            } else {
                counted.emplace_back(id, 1);
            }
        }
        return counted;
    }
}

using namespace card_parts;

set_body::set_body(const card_set& content, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, exclusion_list* exclusions,
                   owned_state* owned, QWidget* top_row, QWidget* parent)
    : QWidget(parent), content(content), game(std::move(game)), icons(or_none(std::move(icons))), exclusions(exclusions), owned(owned) {
    const data_structures::armor_set& set = this->content.get_set();
    const std::map<int, data_structures::decoration>& lookup = this->game->get_decoration_lookup();
    const user_data::decoration_placement placement = user_data::place_decorations(set, lookup);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(rule(this));
    if (top_row != nullptr) {
        layout->addWidget(top_row);
    }
    cost = new cost_section(set, this->game, this->icons, this->content.get_start_weapon(), this->content.is_male(), owned, this->content.get_start_choices(), this);

    auto* pieces = new QGridLayout();
    pieces->setHorizontalSpacing(10);
    pieces->setVerticalSpacing(4);
    pieces->setColumnStretch(JEWELS, 1);
    const std::array<std::shared_ptr<const data_structures::armor_piece>, 5> set_pieces = pieces_of(set);
    for (const auto& [index, piece] : std::views::enumerate(set_pieces)) {
        const int row = static_cast<int>(index);
        const std::vector<int>& jewels = placement.get_containers().at(index);
        QLabel* icon = pixmap_label(std::bind_front(&game_icons::piece, this->icons, piece->get_type(), rarity_color(this->game->rarity_of(piece->get_id())), PIECE_ICON),
                                    qtTrId("set.rarity").arg(this->game->rarity_of(piece->get_id())), PIECE_ICON, this);
        show_gear(icon, user_data::gear_ref(user_data::gear_kind::piece, piece->get_id()));
        locks.emplace_back(exclusion_kind::piece, piece->get_name(), lock_on(icon, piece->get_name()), icon, icon->toolTip());
        pieces->addWidget(icon, row, ICON, 1, icon_span());
        auto* name = new QHBoxLayout();
        name->setSpacing(6);
        QLabel* piece_name = text_label(QString::fromStdString(piece->get_name()), this);
        show_gear(piece_name, user_data::gear_ref(user_data::gear_kind::piece, piece->get_id()));
        name->addWidget(piece_name);
        if (index == 1 && set.has_torso_inc()) {
            QLabel* factor = badge_label(u"×%1"_s.arg(set.get_torso_inc_factor()), "warn", this);
            factor->setObjectName("torso_inc_factor");
            factor->setToolTip("Torso Inc");
            name->addWidget(factor);
        }
        name->addStretch(1);
        pieces->addLayout(name, row, NAME);
        QLabel* defence = text_label(QString::number(piece->get_defence()), this);
        defence->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        pieces->addWidget(defence, row, DEFENCE);
        pieces->addWidget(new slot_row(piece->get_decoration_slots(), slot_colours(jewels, *this->game), this->icons, this), row, SLOTS);
        pieces->addWidget(jewels_row(jewels, this), row, JEWELS, Qt::AlignVCenter);
        if (exclusions != nullptr) {
            pieces->addWidget(leave_out_button(exclusion_kind::piece, piece->get_name(), piece_name, this), row, LEAVE_OUT);
        }
    }
    weapon_grid_row = static_cast<int>(set_pieces.size());
    weapon_jewels = placement.get_containers().at(user_data::decoration_placement::WEAPON);
    // the room the placement leaves, which is the room the searcher counted
    free_room = placement.get_free_room();
    pieces_grid = pieces;
    // its leave out buttons keep their clicks, the rest of the row opens the weapon
    weapon_jewels_row = jewels_row(weapon_jewels, this);
    weapon_jewels_row->setObjectName("weapon_jewels");
    weapon_jewels_row->setCursor(Qt::PointingHandCursor);
    weapon_jewels_row->installEventFilter(this);
    pieces->addWidget(weapon_jewels_row, weapon_grid_row, JEWELS, Qt::AlignVCenter);
    weapon_toggle = new QToolButton(this);
    weapon_toggle->setObjectName("weapon_toggle");
    weapon_toggle->setText("▸");
    weapon_toggle->setAccessibleName(qtTrId("set.weapon-details"));
    weapon_toggle->setAutoRaise(true);
    weapon_toggle->setCursor(Qt::PointingHandCursor);
    weapon_name_row = new QWidget(this);
    weapon_name_row->setCursor(Qt::PointingHandCursor);
    weapon_name_row->installEventFilter(this);
    auto* name_line = new QHBoxLayout(weapon_name_row);
    name_line->setContentsMargins(0, 0, 0, 0);
    name_line->setSpacing(10);
    name_line->addWidget(weapon_toggle);
    name_line->addStretch(1);
    // a weapon has no defence in this column
    pieces->addWidget(weapon_name_row, weapon_grid_row, NAME, 1, SLOTS - NAME);
    const user_data::worn_defence armor(set.get_sum_defence(), set.get_final_defence());
    weapon_part = new weapon_section(cost, this->game, this->icons, this->content.is_blademaster(), set.get_weapon_decoration_slots(),
                                     this->content.get_start_weapon().has_value() ? std::nullopt : std::optional(no_weapon_name()),
                                     set.get_reached_thresholds(), armor, owned, this);
    weapon_part->hide();
    pieces->addWidget(weapon_part, weapon_grid_row + 1, 0, 1, COLUMNS);
    connect(weapon_toggle, &QToolButton::clicked, this, [this] {
        weapon_part->setVisible(weapon_part->isHidden());
        weapon_toggle->setText(weapon_part->isHidden() ? "▸" : "▾");
    });
    connect(cost, &cost_section::computed, this, &set_body::show_weapon);
    layout->addLayout(pieces);
    layout->addWidget(rule(this));

    auto* facts = new QGridLayout();
    facts->setHorizontalSpacing(12);
    facts->setVerticalSpacing(6);
    facts->setColumnStretch(1, 1);

    auto* skills_area = new QWidget(this);
    auto* skills = new flow_layout(6, skills_area);
    std::vector<std::pair<QString, const char*>> chips;
    for (const data_structures::skill_threshold& threshold : set.get_reached_thresholds()) {
        const QString name = QString::fromStdString(threshold.get_name());
        if (std::ranges::contains(this->content.get_plain_thresholds(), threshold.get_name())) {
            chips.emplace_back(name, "wanted");
        } else {
            chips.emplace_back(name, threshold.get_value() < 0 ? "penalty" : "extra");
        }
    }
    // wanted first, then the extras, the penalties last
    std::ranges::stable_sort(chips, [](const auto& left, const auto& right) {
        const auto rank = [](const char* chip) { return chip == std::string_view("wanted") ? 0 : chip == std::string_view("extra") ? 1 : 2; };
        return rank(left.second) < rank(right.second);
    });
    for (const auto& [name, chip] : chips) {
        skills->addWidget(chip_label(name, chip, skills_area));
    }
    facts->addWidget(muted_label(qtTrId("skills.skills"), this), 0, 0, Qt::AlignTop);
    facts->addWidget(skills_area, 0, 1);

    // its two rows, filled by show_weapon
    weapon_values.emplace(this->icons, facts, 1, this);
    worker = new damage_worker(this->game, reached(), armor, this);
    connect(worker, &damage_worker::counted, this, [this](const std::shared_ptr<const damage_worker::results>& damage) {
        if (const std::optional<data_structures::weapon> chosen = chosen_weapon(); chosen && damage != nullptr && !damage->empty()) {
            show_weapon_values(*chosen, &damage->front());
        }
    });

    defence = new QLabel(this);
    defence->setObjectName("defence_line");
    defence->setTextFormat(Qt::RichText);
    facts->addWidget(muted_label(qtTrId("stat.defence"), this), 3, 0);
    facts->addWidget(defence, 3, 1);

    auto* resistances = new QHBoxLayout();
    resistances->setSpacing(4);
    const std::array<std::pair<element, int>, 5> values = {
        std::pair(element::fire, set.get_final_fire_resistance()), std::pair(element::water, set.get_final_water_resistance()),
        std::pair(element::thunder, set.get_final_thunder_resistance()), std::pair(element::ice, set.get_final_ice_resistance()),
        std::pair(element::dragon, set.get_final_dragon_resistance())};
    for (const auto& [kind, value] : values) {
        resistances->addWidget(icon_label(element_icon(kind), QString(), this));
        QLabel* number = text_label(signed_number(value), this);
        if (value != 0) {
            number->setProperty("tone", value > 0 ? "good" : "bad");
        }
        number->setMinimumWidth(number->fontMetrics().horizontalAdvance("−88"));
        resistances->addWidget(number);
        resistances->addSpacing(8);
    }
    resistances->addStretch(1);
    facts->addWidget(muted_label(qtTrId("set.resistances"), this), 4, 0);
    facts->addLayout(resistances, 4, 1);

    free_label = text_label(QString(), this);
    free_label->setObjectName("free_slots");
    facts->addWidget(muted_label(qtTrId("set.free-slots"), this), 5, 0);
    facts->addWidget(free_label, 5, 1);
    layout->addLayout(facts);
    layout->addWidget(rule(this));
    layout->addWidget(cost);
    show_weapon();
    if (exclusions != nullptr) {
        connect(exclusions, &exclusion_list::changed, this, &set_body::show_exclusions);
        connect(exclusions, &exclusion_list::locked_changed, this, &set_body::show_exclusions);
        show_exclusions();
    }
    if (owned != nullptr) {
        connect(owned, &owned_state::changed, this, &set_body::show_locks);
        show_locks();
        connect(owned, &owned_state::changed, this, [this] {
            if (!isHidden()) {
                cost->refresh();
                return;
            }
            stale = true;
        });
        connect(owned->get_monster(), &monster_state::changed, this, [this] {
            if (!isHidden()) {
                show_weapon();
                return;
            }
            stale = true;
        });
    }
}

int set_body::icon_span() const {
    return exclusions != nullptr ? 1 : NAME - ICON;
}

QToolButton* set_body::leave_out_button(const exclusion_kind kind, const std::string& name, QLabel* label, QWidget* parent) {
    auto* button = new QToolButton(parent);
    button->setObjectName(kind == exclusion_kind::piece ? "leave_out_piece" : "leave_out_decoration");
    button->setText("⊘");
    button->setCheckable(true);
    button->setCursor(Qt::PointingHandCursor);
    button->setToolTip(qtTrId("leave-out.leave-out"));
    button->setAccessibleName(qtTrId("leave-out.leave-out-name").arg(QString::fromStdString(name)));
    connect(button, &QToolButton::clicked, this, [this, kind, name] {
        exclusions->toggle(kind, name);
        // a locked list keeps its names, so the check goes back
        show_exclusions();
    });
    marks.emplace_back(kind, name, label, button);
    return button;
}

QWidget* set_body::jewels_row(const std::vector<int>& jewels, QWidget* parent) {
    auto* row_widget = new QWidget(parent);
    // in a narrow window the jewels wrap, each stays whole
    auto* row = new flow_layout(10, row_widget);
    for (const auto& [id, count] : counted_jewels(jewels)) {
        const std::string& name = game->get_decoration_lookup().at(id).get_name();
        auto* jewel = new QWidget(row_widget);
        show_gear(jewel, user_data::gear_ref(user_data::gear_kind::decoration, id));
        auto* parts = new QHBoxLayout(jewel);
        parts->setContentsMargins(0, 0, 0, 0);
        parts->setSpacing(2);
        QLabel* label = muted_label(count > 1 ? u"%1× %2"_s.arg(count).arg(QString::fromStdString(name)) : QString::fromStdString(name), jewel);
        const QColor colour = QColor::fromRgb(static_cast<QRgb>(game->decoration_colour_of(id).value_or(0xFFFFFF)));
        QLabel* icon = pixmap_label(std::bind_front(&game_icons::decoration, icons, colour, JEWEL_ICON), QString(), JEWEL_ICON, jewel);
        locks.emplace_back(exclusion_kind::decoration, name, lock_on(icon, name), jewel, QString());
        parts->addWidget(icon);
        parts->addWidget(label);
        if (exclusions != nullptr) {
            parts->addWidget(leave_out_button(exclusion_kind::decoration, name, label, jewel));
        }
        row->addWidget(jewel);
    }
    return row_widget;
}

void set_body::show_exclusions() {
    for (const auto& [kind, name, label, button] : marks) {
        const bool left_out = exclusions->contains(kind, name);
        QFont font = label->font();
        font.setStrikeOut(left_out);
        label->setFont(font);
        button->setChecked(left_out);
        button->setEnabled(!exclusions->is_locked());
    }
}

void set_body::show_locks() {
    const search_logic::hunter_sex sex = content.is_male() ? search_logic::hunter_sex::male : search_logic::hunter_sex::female;
    for (const auto& [kind, name, lock, tipped, tip] : locks) {
        const bool locked = owned->is_locked(game, kind, name, sex);
        lock->setVisible(locked);
        tipped->setToolTip(!locked ? tip : tip.isEmpty() ? qtTrId("set.locked") : qtTrId("set.name-locked").arg(tip));
    }
}

void set_body::show_weapon() {
    for (QWidget* cell : weapon_cells) {
        cell->parentWidget()->layout()->removeWidget(cell);
        cell->hide();
        cell->deleteLater();
    }
    weapon_cells.clear();
    const data_structures::armor_set& set = content.get_set();
    const std::optional<data_structures::weapon> chosen = chosen_weapon();
    const QString name = chosen ? QString::fromStdString(chosen->get_name()) : no_weapon_name();
    // no weapon or none found by the name: the game's icon of no weapon
    const std::optional<data_structures::weapon_class> weapon_class = chosen ? std::optional(chosen->get_class()) : std::nullopt;
    const QColor colour = rarity_color(chosen ? game->weapon_rarity_of(chosen->get_id()) : 1);
    const int slots = chosen ? chosen->get_decoration_slots() : set.get_weapon_decoration_slots();
    QLabel* icon = pixmap_label(std::bind_front(&game_icons::weapon, icons, weapon_class, colour, PIECE_ICON), name, PIECE_ICON, this);
    icon->setObjectName("weapon_icon");
    QLabel* label = text_label(name, weapon_name_row);
    label->setObjectName("weapon_name");
    if (chosen) {
        show_gear(icon, user_data::gear_ref(user_data::gear_kind::weapon, chosen->get_id()));
        show_gear(label, user_data::gear_ref(user_data::gear_kind::weapon, chosen->get_id()));
    }
    auto* slots_row = new slot_row(slots, slot_colours(weapon_jewels, *game), icons, this);
    pieces_grid->addWidget(icon, weapon_grid_row, ICON, 1, icon_span());
    qobject_cast<QHBoxLayout*>(weapon_name_row->layout())->insertWidget(0, label);
    pieces_grid->addWidget(slots_row, weapon_grid_row, SLOTS);
    weapon_cells = {icon, label, slots_row};
    for (QWidget* cell : weapon_cells) {
        cell->setCursor(Qt::PointingHandCursor);
        cell->installEventFilter(this);
    }
    // a weapon with more slots leaves its extra slots free
    std::array<int, 6> room = free_room;
    room.at(user_data::decoration_placement::WEAPON) += slots - set.get_weapon_decoration_slots();
    const std::array<int, 4> by_size = user_data::free_by_size(room, user_data::decoration_placement::EVERY_CONTAINER);
    QStringList free;
    for (int size = 1; size <= 3; size++) {
        if (by_size.at(size) > 0) {
            free.append(qtTrId("set.free-slots-of-size").arg(size).arg(by_size.at(size)));
        }
    }
    free_label->setText(free.isEmpty() ? qtTrId("common.none") : free.join(" · "));

    const int from_weapon = game->weapon_defence_of(chosen ? std::optional(chosen->get_id()) : std::nullopt);
    QStringList parts = {qtTrId("set.defence-base").arg(user_data::loaded_game::HUNTER_DEFENCE), qtTrId("set.defence-pieces").arg(set.get_sum_defence()),
                         qtTrId("set.defence-skill").arg(signed_number(set.get_defence_from_skills()))};
    if (from_weapon != 0) {
        parts.append(qtTrId("set.defence-weapon").arg(from_weapon));
    }
    defence->setText(u"<b>%1</b> (%2)"_s.arg(get_defence()).arg(parts.join(", ")));
    if (!chosen) {
        worker->stop();
        weapon_values->clear();
        return;
    }
    show_weapon_values(*chosen, nullptr);
    if (!target().is_simulated()) {
        worker->stop();
        return;
    }
    worker->start({{chosen->get_id(), state_of(*chosen)}}, target(), owned != nullptr && owned->get_monster()->get().uses_close_coating());
}

std::optional<data_structures::weapon> set_body::chosen_weapon() const {
    const std::optional<int> id = cost->get_weapon_id();
    return id ? std::optional(user_data::weapon_by_id(game->get_weapons(), *id)) : std::nullopt;
}

data_structures::bowgun_state set_body::state_of(const data_structures::weapon& chosen) const {
    return user_data::bowgun_goal(chosen, owned != nullptr ? owned->get() : user_data::owned_list({}, {}, {}, {}), cost->get_choices());
}

user_data::target set_body::target() const {
    return owned != nullptr ? owned->get_monster()->get_target() : user_data::target::none();
}

std::set<int> set_body::reached() const {
    std::set<int> out;
    for (const data_structures::skill_threshold& threshold : content.get_set().get_reached_thresholds()) {
        out.insert(threshold.get_threshold_id());
    }
    return out;
}

void set_body::show_weapon_values(const data_structures::weapon& chosen, const user_data::weapon_damage* damage) {
    const data_structures::bowgun_state state = state_of(chosen);
    weapon_values->show(chosen.get_id(), user_data::weapon_with_skills(game->weapon_stats_of(chosen.get_id()), reached(), state), damage, target(),
                        data_structures::is_bowgun(chosen.get_class()) ? std::optional(state.get_stage()) : std::nullopt, songs_of(*game, chosen.get_id()));
}

void set_body::keep_weapon() {
    weapon_part->keep_weapon();
}

int set_body::get_defence() const {
    return content.get_set().get_final_defence() + game->defence_beside_armor(cost->get_weapon_id());
}

QString set_body::no_weapon_name() const {
    return content.get_weapon_name().empty() ? hunter_kind_name(content.is_blademaster() ? hunter_kind::blademaster : hunter_kind::gunner)
                                             : QString::fromStdString(content.get_weapon_name());
}

QString set_body::cost_text() const {
    return cost->get_text();
}

QString set_body::weapon_text() const {
    return weapon_part->isHidden() ? QString() : weapon_part->text();
}

void set_body::catch_up() {
    if (stale) {
        stale = false;
        cost->refresh();
    }
}

bool set_body::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton
        && (std::ranges::contains(weapon_cells, watched) || watched == weapon_jewels_row || watched == weapon_name_row)) {
        weapon_toggle->click();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}
