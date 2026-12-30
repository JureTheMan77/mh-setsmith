#include "results_view.h"

#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStringList>
#include <QVBoxLayout>

#include "card_column.h"
#include "empty_state.h"
#include "found_card.h"
#include "game_icons.h"
#include "missing_card.h"
#include "set_card.h"

using namespace Qt::Literals::StringLiterals;

results_view::results_view(exclusion_list* exclusions, owned_state* owned, goal_state* goals, QWidget* parent)
    : QWidget(parent), card_icons(game_icons::none()), exclusions(exclusions), owned(owned), goals(goals), icons(game_icons::none()) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    state = new QLabel(this);
    state->setObjectName("results_state");
    state->hide();
    layout->addWidget(state);
    missing_notice = new QLabel(this);
    missing_notice->setObjectName("missing_notice");
    missing_notice->setWordWrap(true);
    missing_notice->hide();
    layout->addWidget(missing_notice);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* inner = new card_column(scroll);
    list = new QVBoxLayout(inner);
    list->setContentsMargins(0, 0, 6, 0);
    list->setSpacing(8);
    more = new QPushButton(qtTrId("results.show-more"), inner);
    more->setObjectName("show_more");
    more->hide();
    list->addWidget(more, 0, Qt::AlignHCenter);
    list->addStretch(1);
    scroll->setWidget(inner);
    pages = new QStackedWidget(this);
    pages->addWidget(scroll);
    empty = new empty_state(pages);
    empty->setObjectName("results_empty");
    pages->addWidget(empty);
    layout->addWidget(pages, 1);
    connect(more, &QPushButton::clicked, this, [this] { add_cards(); });
    connect(empty, &empty_state::action_clicked, this, &results_view::search_again_requested);
    show_no_search();
}

void results_view::show_sets(const std::vector<std::optional<data_structures::armor_set>>& sets, const std::vector<user_data::saved_set>& saved,
                             const std::vector<user_data::missing_name>& missing, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> shown_icons,
                             const user_data::search_conditions& conditions, const bool live) {
    clear_cards();
    this->live = live;
    this->result.reset();
    this->sets = sets;
    this->saved = saved;
    this->missing = missing;
    this->game = std::move(game);
    card_icons = std::move(shown_icons);
    this->conditions = conditions;
    show_missing(missing);
    add_cards();
    search_again = false;
    pages->setCurrentIndex(0);
}

void results_view::show_missing(const std::vector<user_data::missing_name>& missing) {
    QStringList names;
    for (const user_data::missing_name& name : missing) {
        names.append(QString::fromStdString(name.get_name()));
    }
    missing_notice->setText(qtTrId("results.not-in-game-data").arg(names.join(", ")));
    missing_notice->setVisible(!names.isEmpty());
}

void results_view::show_result(std::shared_ptr<const search_logic::search_result> result, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> shown_icons,
                               const user_data::search_conditions& conditions) {
    clear_cards();
    live = false;
    this->result = std::move(result);
    sets.clear();
    saved.clear();
    missing.clear();
    this->game = std::move(game);
    card_icons = std::move(shown_icons);
    this->conditions = conditions;
    missing_notice->hide();
    add_cards();
    search_again = false;
    pages->setCurrentIndex(0);
}

void results_view::clear_cards() {
    for (set_card* card : cards) {
        delete card;
    }
    cards.clear();
}

const data_structures::armor_set* results_view::set_at(const std::size_t index) const {
    if (result != nullptr) {
        return &result->get_sets().at(index);
    }
    return sets.at(index).has_value() ? &sets.at(index).value() : nullptr;
}

void results_view::add_cards() {
    const std::size_t end = std::min(set_count(), cards.size() + PAGE);
    for (std::size_t index = cards.size(); index < end; index++) {
        const data_structures::armor_set* set = set_at(index);
        set_card* card = nullptr;
        if (set != nullptr) {
            auto* found = new found_card(*set, game, card_icons, conditions->wanted_thresholds(), conditions->get_weapon_name(), conditions->is_blademaster(), conditions->is_male(),
                                         exclusions, owned, goals);
            if (live) {
                found->keep_weapon();
            }
            card = found;
        }
        else {
            card = new missing_card(saved.at(index), missing, card_icons);
        }
        list->insertWidget(static_cast<int>(cards.size()), card);
        cards.push_back(card);
    }
    more->setVisible(cards.size() < set_count());
}

void results_view::set_icons(std::shared_ptr<const game_icons> new_icons) {
    icons = std::move(new_icons);
    show_empty();
}

void results_view::show_no_search() {
    no_sets_limits.reset();
    search_again = false;
    pages->setCurrentWidget(empty);
    show_empty();
}

void results_view::show_no_sets(const QString& limits) {
    no_sets_limits = limits;
    search_again = false;
    pages->setCurrentWidget(empty);
    show_empty();
}

void results_view::show_search_again() {
    no_sets_limits.reset();
    search_again = true;
    pages->setCurrentWidget(empty);
    show_empty();
}

void results_view::show_empty() {
    const icon_drawer icon = icons != nullptr && icons->has_icons() ? icon_drawer(std::bind_front(&game_icons::piece, icons, data_structures::armor_piece_type::HELMET))
                                                                   : icon_drawer();
    if (no_sets_limits.has_value()) {
        empty->show_state(icon, qtTrId("results.no-sets-found"), *no_sets_limits);
    }
    else if (search_again) {
        empty->show_state(icon, qtTrId("results.no-sets-yet"), qtTrId("results.press-search"), qtTrId("search.search"));
    }
    else {
        empty->show_state(icon, qtTrId("results.no-search-yet"), qtTrId("results.pick-skills"));
    }
}

void results_view::set_state_text(const QString& text) {
    state->setText(text);
    state->setVisible(!text.isEmpty());
}

std::size_t results_view::set_count() const {
    return result != nullptr ? result->get_sets().size() : sets.size();
}

std::vector<QString> results_view::shown_headers() const {
    std::vector<QString> headers;
    headers.reserve(cards.size());
    for (const set_card* card : cards) {
        headers.push_back(card->header_text());
    }
    return headers;
}
