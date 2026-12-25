#include "found_card.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "card_parts.h"
#include "cost_section.h"
#include "name_length.h"
#include "exclusion_list.h"
#include "flow_layout.h"
#include "goal_state.h"
#include "owned_state.h"
#include "rarity_colors.h"
#include "reason_line.h"
#include "search_session/set_overview.h"
#include "set_body.h"
#include "shown_gear.h"
#include "user_data/goal_conversion.h"
#include "user_data/weapon_paths.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    // the cost starts with the weapon the search named, when the data has it
    card_set found_content(const data_structures::armor_set& set, const user_data::loaded_game& game, const std::vector<std::string>& desired_thresholds,
                           const std::string& weapon_name, const bool blademaster, const bool male, const std::vector<std::string>& extra_thresholds) {
        std::optional<int> start_weapon;
        if (const std::optional<data_structures::weapon> named = weapon_name.empty() ? std::nullopt : game.get_weapons().find(weapon_name)) {
            start_weapon = named->get_id();
        }
        return {set, desired_thresholds, weapon_name, blademaster, male, start_weapon, user_data::cost_choices(), extra_thresholds};
    }
}

using namespace card_parts;

found_card::found_card(const data_structures::armor_set& set, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons,
                       const std::vector<std::string>& desired_thresholds, const std::string& weapon_name, const bool blademaster, const bool male,
                       exclusion_list* exclusions, owned_state* owned, goal_state* goals, const std::vector<std::string>& extra_thresholds, QWidget* parent)
    : set_card(parent), content(found_content(set, *game, desired_thresholds, weapon_name, blademaster, male, extra_thresholds)), game(std::move(game)),
      icons(or_none(std::move(icons))), exclusions(exclusions), owned(owned), goals(goals) {
    for (const auto& piece : pieces_of(set)) {
        piece_names.push_back(piece->get_name());
    }
    for (const auto& jewels : {set.get_equipped_decorations(), set.get_plate_decorations()}) {
        for (const auto& [id, count] : jewels) {
            decoration_names.push_back(this->game->get_decoration_lookup().at(id).get_name());
        }
    }
    build_header();
    connect(exclusions, &exclusion_list::changed, this, &found_card::show_exclusions);
    connect(exclusions, &exclusion_list::locked_changed, this, &found_card::show_exclusions);
    show_exclusions();
    show_locked();
    if (owned != nullptr) {
        connect(owned, &owned_state::changed, this, &found_card::show_locked);
    }
}

void found_card::show_locked() {
    const search_logic::hunter_sex sex = content.is_male() ? search_logic::hunter_sex::male : search_logic::hunter_sex::female;
    QStringList locked;
    for (const auto& [kind, names] : {std::pair(exclusion_kind::piece, &piece_names), {exclusion_kind::decoration, &decoration_names}}) {
        for (const std::string& name : *names) {
            const QString text = QString::fromStdString(name);
            if (owned != nullptr && !locked.contains(text) && owned->is_locked(game, kind, name, sex)) {
                locked.append(text);
            }
        }
    }
    locked_badge->setToolTip(locked.join("\n"));
    locked_badge->setVisible(!locked.empty());
}

void found_card::build_header() {
    const data_structures::armor_set& set = content.get_set();
    const user_data::set_overview overview = user_data::overview_of(set, content.get_plain_thresholds());
    QWidget* header = header_widget();
    QHBoxLayout* row = header_row();

    defence = defence_label(QString::number(overview.get_defence() + game->defence_beside_armor(content.get_start_weapon())), false, header);
    defence->setObjectName("defence");
    row->addWidget(defence);
    keep_live_text(defence);

    auto* piece_icons = new QHBoxLayout();
    piece_icons->setSpacing(3);
    for (const auto& piece : pieces_of(set)) {
        QLabel* icon = pixmap_label(std::bind_front(&game_icons::piece, icons, piece->get_type(), rarity_color(game->rarity_of(piece->get_id())), PIECE_ICON),
                                    QString::fromStdString(piece->get_name()), PIECE_ICON, header);
        show_gear(icon, user_data::gear_ref(user_data::gear_kind::piece, piece->get_id()));
        piece_icons->addWidget(icon);
    }
    row->addLayout(piece_icons);

    auto* chips_area = new QWidget(header);
    auto* chips = new flow_layout(6, chips_area);
    const auto add_skills = [&](const std::vector<std::string>& names, const char* chip) {
        for (const std::string& name : names) {
            skill_chips.push_back(chip_label(QString::fromStdString(name), chip, chips_area));
            chips->addWidget(skill_chips.back());
            keep_header_text(QString::fromStdString(name));
        }
    };
    add_skills(overview.get_wanted(), "wanted");
    add_skills(overview.get_extras(), "extra");
    add_skills(overview.get_penalties(), "penalty");
    if (overview.has_torso_inc()) {
        chips->addWidget(badge_label("Torso Inc", "warn", chips_area));
        keep_header_text("Torso Inc");
    }
    row->addWidget(chips_area, 1, Qt::AlignVCenter);

    locked_badge = badge_label("Locked", "warn", header);
    locked_badge->setObjectName("locked_badge");
    locked_badge->hide();
    row->addWidget(locked_badge, 0, Qt::AlignVCenter);
    left_out_badge = badge_label("Left out", "bad", header);
    left_out_badge->setObjectName("left_out_badge");
    left_out_badge->hide();
    row->addWidget(left_out_badge, 0, Qt::AlignVCenter);
    row->addWidget(muted_label(decos_text(overview.get_decoration_count()), header));
    keep_header_text(decos_text(overview.get_decoration_count()));
    end_header();
}

QWidget* found_card::build_body() {
    built = new set_body(content, game, icons, exclusions, owned, nullptr, this);
    if (weapon_kept) {
        built->keep_weapon();
    }
    connect(built->get_cost(), &cost_section::computed, this, [this] { defence->setText(QString::number(built->get_defence())); });
    return built;
}

void found_card::body_built() {
    if (goals == nullptr || !goals->has_file()) {
        return;
    }
    save_name = new QLineEdit(header_widget());
    save_name->setObjectName("save_name");
    save_name->setMaxLength(NAME_LENGTH);
    save_name->setPlaceholderText(QString::fromStdString(user_data::goal_name(content.get_desired_thresholds(), content.get_set().get_reached_thresholds())));
    save_name->setToolTip("Name of the saved set");
    save_name->setAccessibleName("Name of the saved set");
    save_name->hide();
    save_button = new QPushButton("Save Set", header_widget());
    save_button->setObjectName("save_set");
    save_button->setIcon(QIcon::fromTheme("document-save"));
    save_button->hide();
    // between the Left out badge and the decorations, as before the body existed
    header_row()->insertWidget(header_row()->indexOf(left_out_badge) + 1, save_name, 0, Qt::AlignVCenter);
    header_row()->insertWidget(header_row()->indexOf(save_name) + 1, save_button, 0, Qt::AlignVCenter);
    // why Save set failed stands under the header
    save_reason = new reason_line(this);
    save_reason->setObjectName("save_reason");
    auto* card_layout = qobject_cast<QVBoxLayout*>(layout());
    Q_ASSERT(card_layout != nullptr);
    card_layout->insertWidget(1, save_reason);
    connect(save_button, &QPushButton::clicked, this, [this] {
        const QString typed = save_name->text().trimmed();
        if (!goals->add((typed.isEmpty() ? save_name->placeholderText() : typed).toStdString(), current_content())) {
            save_button->setText("Not saved");
            save_reason->show_reason(goals->last_error());
        }
    });
    connect(save_name, &QLineEdit::returnPressed, save_button, &QPushButton::click);
    connect(goals, &goal_state::listed, this, &found_card::show_saved);
    connect(built->get_cost(), &cost_section::computed, this, &found_card::show_saved);
}

void found_card::toggled() {
    for (QLabel* chip : skill_chips) {
        chip->setVisible(!is_open());
    }
    if (save_button != nullptr) {
        save_button->setVisible(is_open());
        save_name->setVisible(is_open());
        show_saved();
    }
    if (is_open()) {
        built->catch_up();
    }
}

void found_card::show_exclusions() {
    const bool any = std::ranges::any_of(piece_names, [this](const std::string& name) { return exclusions->contains(exclusion_kind::piece, name); })
        || std::ranges::any_of(decoration_names, [this](const std::string& name) { return exclusions->contains(exclusion_kind::decoration, name); });
    left_out_badge->setVisible(any);
}

user_data::goal_content found_card::current_content() const {
    const cost_section* cost = built->get_cost();
    const std::optional<int> weapon = cost->get_weapon_id();
    return user_data::goal_content_of(content.get_set(), content.is_blademaster(), content.is_male(),
                                      weapon ? user_data::weapon_by_id(game->get_weapons(), *weapon).get_name() : std::string(), content.get_desired_thresholds(),
                                      cost->get_choices(), game->get_data(), game->get_decoration_costs(), game->get_weapons());
}

void found_card::show_saved() {
    if (!is_open()) {
        return;
    }
    const bool saved = goals->contains(current_content());
    // Qt would hand the focus of a disabled button or a hidden name on to another card or row, and the list would scroll there
    if (saved && (save_button->hasFocus() || save_name->hasFocus())) {
        setFocus();
    }
    save_button->setText(saved ? "Saved" : "Save Set");
    save_button->setEnabled(!saved);
    // a saved set needs no name, another one starts again from the suggestion
    if (saved) {
        save_name->clear();
    }
    save_name->setVisible(!saved);
    save_reason->clear();
}
