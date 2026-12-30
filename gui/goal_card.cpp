#include "goal_card.h"

#include <array>
#include <expected>
#include <functional>
#include <ranges>
#include <utility>

#include <QHBoxLayout>
#include <QLabel>
#include <QStyle>

#include "card_parts.h"
#include "cost_section.h"
#include "cost_text.h"
#include "elided_label.h"
#include "goal_name_row.h"
#include "goal_state.h"
#include "missing_body.h"
#include "missing_parts.h"
#include "owned_state.h"
#include "rarity_colors.h"
#include "search_session/goal_progress.h"
#include "search_session/set_costing.h"
#include "set_body.h"
#include "shown_gear.h"
#include "user_data/goal_conversion.h"
#include "user_data/weapon_paths.h"

using namespace Qt::Literals::StringLiterals;
using namespace card_parts;

goal_card::goal_card(const user_data::resolved_goal& resolved, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons,
                     owned_state* owned, goal_state* goals, QWidget* parent)
    : set_card(parent), game(std::move(game)), icons(or_none(std::move(icons))), owned(owned), goals(goals), goal(resolved.get_goal().get_id()),
      title_text(QString::fromStdString(resolved.get_goal().get_name())) {
    const user_data::goal_content& saved = resolved.get_goal().get_content();
    // a missing set knows its reached skills by name, the game data gives their values
    fallback_name = user_data::goal_name(saved.get_desired_thresholds(), resolved.get_set() ? resolved.get_set()->get_reached_thresholds()
                                                                                           : this->game->get_data().thresholds_of_names(saved.get_set().get_reached_thresholds()));
    if (!resolved.get_set().has_value()) {
        missing_set = saved.get_set();
        missing_names = missing_parts::used_missing_names(*missing_set, resolved.get_missing(), {saved.get_weapon_name()});
        build_missing_header();
        return;
    }
    content.emplace(*resolved.get_set(), saved.get_desired_thresholds(), saved.get_weapon_name(), saved.is_blademaster(), saved.is_male(), resolved.get_weapon_id(),
                    resolved.get_choices());
    build_header();
    if (owned != nullptr) {
        connect(owned, &owned_state::changed, this, [this] {
            // an open body draws its cost again, which shows the progress
            if (!is_open()) {
                show_progress(goal_cost());
            }
        });
    }
    show_progress(goal_cost());
}

void goal_card::build_header() {
    QWidget* header = header_widget();
    QHBoxLayout* row = header_row();
    defence = defence_label(QString::number(content->get_set().get_final_defence() + game->defence_beside_armor(content->get_start_weapon())), false, header);
    defence->setObjectName("defence");
    row->addWidget(defence);
    keep_live_text(defence);
    goal_icons = new QHBoxLayout();
    goal_icons->setSpacing(3);
    row->addLayout(goal_icons);
    title = new elided_label(title_text, header);
    title->setTextFormat(Qt::PlainText);
    title->setToolTip(title_text);
    title->setObjectName("goal_title");
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    row->addWidget(title, 1);
    progress = muted_label(QString(), header);
    progress->setObjectName("goal_progress");
    row->addWidget(progress);
    keep_live_text(title);
    keep_live_text(progress);
    end_header();
}

void goal_card::build_missing_header() {
    title = text_label(title_text, header_widget());
    title->setObjectName("goal_title");
    for (const QString& text : missing_parts::fill_header(header_widget(), header_row(), *missing_set, missing_names, title)) {
        keep_header_text(text);
    }
    keep_live_text(title);
    end_header();
}

std::optional<user_data::set_cost> goal_card::goal_cost() const {
    // only the built goal has a cost
    Q_ASSERT(content.has_value());
    const user_data::owned_list nothing({}, {}, {}, {});
    const cost_section* cost = built != nullptr ? built->get_cost() : nullptr;
    const std::expected<user_data::set_cost, user_data::cost_gap> computed =
        user_data::cost_of_set(content->get_set(), cost != nullptr ? cost->get_weapon_id() : content->get_start_weapon(), owned != nullptr ? owned->get() : nothing,
                               cost != nullptr ? cost->get_choices() : content->get_start_choices(), game->get_armor_costs(!content->is_male()), game->get_weapons(),
                               game->get_decoration_costs());
    // nothing for data the costs do not know
    return computed ? std::optional(*computed) : std::nullopt;
}

void goal_card::show_progress(const std::optional<user_data::set_cost>& computed) {
    Q_ASSERT(content.has_value());
    const std::optional<int> weapon = built != nullptr ? built->get_cost()->get_weapon_id() : content->get_start_weapon();
    std::array<bool, 5> have{};
    bool weapon_have = false;
    if (computed.has_value()) {
        const user_data::goal_progress done = user_data::progress_of(*computed);
        have = done.get_pieces_owned();
        weapon_have = done.get_weapon_owned().value_or(false);
        progress->setText(done.is_done() ? qtTrId("saved.done")
                                         : u"%1  %2%3"_s.arg(qtTrId("saved.pieces-owned").arg(done.get_owned_count())).arg(money_text(done.get_price()), done.has_unknown() ? " + ?" : ""));
        progress->setProperty("tone", done.is_done() ? u"good"_s : QString());
    }
    else {
        progress->setText(qtTrId("cost.unknown"));
        progress->setProperty("tone", QString());
    }
    // the card style sheet colours by the property, which it reads only when it polishes
    progress->style()->unpolish(progress);
    progress->style()->polish(progress);
    for (QLabel* old : goal_icon_labels) {
        goal_icons->removeWidget(old);
        old->hide();
        old->deleteLater();
    }
    goal_icon_labels.clear();
    QWidget* header = header_widget();
    const std::array<std::shared_ptr<const data_structures::armor_piece>, 5> pieces = pieces_of(content->get_set());
    for (const auto& [piece, owned] : std::views::zip(pieces, have)) {
        goal_icon_labels.push_back(
            owned_icon(std::bind_front(&game_icons::piece, icons, piece->get_type(), rarity_color(game->rarity_of(piece->get_id())), PIECE_ICON),
                       owned, QString::fromStdString(piece->get_name()), header));
        show_gear(goal_icon_labels.back(), user_data::gear_ref(user_data::gear_kind::piece, piece->get_id()));
    }
    if (weapon.has_value()) {
        const data_structures::weapon& chosen = user_data::weapon_by_id(game->get_weapons(), *weapon);
        goal_icon_labels.push_back(owned_icon(std::bind_front(&game_icons::weapon, icons, std::optional(chosen.get_class()),
                                                              rarity_color(game->weapon_rarity_of(chosen.get_id())), PIECE_ICON),
                                              weapon_have, QString::fromStdString(chosen.get_name()), header));
        show_gear(goal_icon_labels.back(), user_data::gear_ref(user_data::gear_kind::weapon, chosen.get_id()));
    }
    else {
        // the room of the weapon icon, so that the names line up
        auto* room = new QLabel(header);
        room->setFixedSize(PIECE_ICON, PIECE_ICON);
        goal_icon_labels.push_back(room);
    }
    for (QLabel* label : goal_icon_labels) {
        goal_icons->addWidget(label);
    }
}

QWidget* goal_card::name_row() {
    auto* row = new goal_name_row(goal, title_text, fallback_name, goals, nullptr);
    connect(row, &goal_name_row::renamed, this, [this](const QString& renamed) {
        title_text = renamed;
        title->setText(title_text);
        title->setToolTip(title_text);
    });
    return row;
}

QWidget* goal_card::build_body() {
    if (!content.has_value()) {
        return new missing_body(*missing_set, missing_names, icons, name_row(), this);
    }
    built = new set_body(*content, game, icons, nullptr, owned, name_row(), this);
    cost_section* cost = built->get_cost();
    cost->keep_ways_of_other_weapons();
    connect(cost, &cost_section::way_chosen, this, [this](const user_data::cost_row_kind kind, const int id, const user_data::cost_way& way) {
        (void) goals->set_way(goal, user_data::name_way(kind, id, way, content->get_set(), game->get_decoration_costs(), game->get_weapons()));
    });
    connect(cost, &cost_section::weapon_chosen, this, [this](const std::optional<int> id) {
        (void) goals->set_weapon(goal, id ? user_data::weapon_by_id(game->get_weapons(), *id).get_name() : std::string());
    });
    connect(cost, &cost_section::bowgun_target_chosen, this, [this](const int id, const data_structures::bowgun_state& target) {
        (void) goals->set_bowgun_target(goal, user_data::weapon_by_id(game->get_weapons(), id).get_name(), target);
    });
    connect(cost, &cost_section::computed, this, [this] {
        defence->setText(QString::number(built->get_defence()));
        show_progress(built->get_cost()->get_cost());
    });
    return built;
}

void goal_card::toggled() {
    if (is_open() && built != nullptr) {
        built->catch_up();
    }
}
