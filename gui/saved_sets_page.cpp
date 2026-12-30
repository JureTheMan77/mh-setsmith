#include "saved_sets_page.h"

#include <algorithm>
#include <exception>
#include <ranges>
#include <utility>

#include <QLabel>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "card_column.h"
#include "empty_state.h"
#include "game_icons.h"
#include "goal_card.h"
#include "goal_state.h"
#include "notice_bar.h"
#include "notices/text_of.h"
#include "set_card.h"
#include "snapshot_command.h"
#include "user_data/goal_conversion.h"

saved_sets_page::saved_sets_page(goal_state* goals, owned_state* owned, QWidget* parent) : QWidget(parent), goals(goals), owned(owned) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    error = new notice_bar(this);
    error->setObjectName("goals_notice");
    layout->addWidget(error);
    undo_bar = new notice_bar(this);
    undo_bar->setObjectName("goals_undo");
    layout->addWidget(undo_bar);
    pages = new QStackedWidget(this);
    auto* scroll = new QScrollArea(pages);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* inner = new card_column(scroll);
    list = new QVBoxLayout(inner);
    list->setContentsMargins(0, 0, 6, 0);
    list->setSpacing(8);
    list->addStretch(1);
    scroll->setWidget(inner);
    pages->addWidget(scroll);
    empty = new empty_state(pages);
    empty->setObjectName("saved_sets_empty");
    pages->addWidget(empty);
    layout->addWidget(pages, 1);
    connect(goals, &goal_state::listed, this, [this] {
        // a read that worked, the error before is over
        error->clear();
        follow_goals();
    });
    connect(goals, &goal_state::failed, this, [this](const notices::notice_text& text) { error->show_notice(notice_kind::error, text); });
    connect(goals, &goal_state::removed, this, [this](const user_data::goal_set& goal) {
        deleted.push_back(goal);
        if (deleted.size() > static_cast<std::size_t>(HISTORY_STEPS)) {
            deleted.erase(deleted.begin());
        }
        show_last_deleted();
    });
    connect(undo_bar, &notice_bar::action_clicked, this, &saved_sets_page::restore_last);
    connect(undo_bar, &notice_bar::closed, this, [this] { deleted.clear(); });
    setEnabled(false);
}

void saved_sets_page::set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons) {
    game = std::move(new_game);
    icons = std::move(new_icons);
    // new game data builds every card again
    for (goal_card* card : std::exchange(shown, {})) {
        drop(card);
    }
    setEnabled(game != nullptr && goals->has_file());
    follow_goals();
}

void saved_sets_page::show_last_deleted() {
    if (deleted.empty()) {
        undo_bar->clear();
        return;
    }
    undo_bar->show_notice(notice_kind::info, notices::just(qtTrId("saved.deleted").arg(QString::fromStdString(deleted.back().get_name()))), qtTrId("common.undo"));
}

void saved_sets_page::restore_last() {
    // a goal that cannot be written stays, the error says why
    if (!deleted.empty() && goals->restore(deleted.back())) {
        deleted.pop_back();
    }
    show_last_deleted();
}

void saved_sets_page::drop(goal_card* card) {
    list->removeWidget(card);
    card->hide();
    // the card may be the sender of this change
    card->deleteLater();
}

void saved_sets_page::follow_goals() {
    std::vector<goal_card*> next;
    if (game != nullptr) {
        QWidget* inner = list->parentWidget();
        for (const user_data::goal_set& goal : goals->get()) {
            const auto kept = std::ranges::find(shown, goal.get_id(), &goal_card::goal_id);
            if (kept != shown.end()) {
                next.push_back(*kept);
                continue;
            }
            try {
                next.push_back(
                    new goal_card(user_data::resolve_goal(goal, game->get_data(), game->get_weapons(), game->get_decoration_costs()), game, icons, owned, goals, inner));
            }
            catch (const std::exception& failure) {
                error->show_notice(notice_kind::error, notices::text_of(failure, notices::notice_subject::saved_data));
            }
        }
    }
    for (goal_card* card : shown) {
        if (std::ranges::contains(next, card)) {
            list->removeWidget(card);
        }
        else {
            drop(card);
        }
    }
    shown = std::move(next);
    for (const auto& [index, card] : std::views::enumerate(shown)) {
        list->insertWidget(static_cast<int>(index), card);
    }
    const icon_drawer icon = game != nullptr ? icon_drawer(std::bind_front(&game_icons::piece, icons, data_structures::armor_piece_type::PLATE)) : icon_drawer();
    empty->show_state(icon, qtTrId("saved.no-saved-sets"), qtTrId("saved.no-saved-sets-hint"));
    // without game data or with goals that cannot be built the goals are there all the same
    pages->setCurrentIndex(game != nullptr && goals->get().empty() ? 1 : 0);
}
