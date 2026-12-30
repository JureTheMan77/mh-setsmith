#include "saved_searches_page.h"

#include <algorithm>
#include <ranges>
#include <utility>

#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "card_column.h"
#include "empty_state.h"
#include "game_icons.h"
#include "notice_bar.h"
#include "notices/text_of.h"
#include "saved_search_state.h"
#include "search_card.h"
#include "set_card.h"
#include "snapshot_command.h"

saved_searches_page::saved_searches_page(saved_search_state* searches, QWidget* parent) : QWidget(parent), searches(searches) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    error = new notice_bar(this);
    error->setObjectName("searches_notice");
    layout->addWidget(error);
    undo_bar = new notice_bar(this);
    undo_bar->setObjectName("searches_undo");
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
    empty->setObjectName("saved_searches_empty");
    pages->addWidget(empty);
    layout->addWidget(pages, 1);
    connect(searches, &saved_search_state::listed, this, [this] {
        // a read that worked, the error before is over
        error->clear();
        follow_searches();
    });
    connect(searches, &saved_search_state::failed, this, [this](const notices::notice_text& text) { error->show_notice(notice_kind::error, text); });
    connect(searches, &saved_search_state::removed, this, [this](const user_data::saved_search& search) {
        deleted.push_back(search);
        if (deleted.size() > static_cast<std::size_t>(HISTORY_STEPS)) {
            deleted.erase(deleted.begin());
        }
        show_last_deleted();
    });
    connect(undo_bar, &notice_bar::action_clicked, this, &saved_searches_page::restore_last);
    connect(undo_bar, &notice_bar::closed, this, [this] { deleted.clear(); });
    follow_searches();
}

void saved_searches_page::set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons) {
    game = std::move(new_game);
    icons = std::move(new_icons);
    follow_searches();
}

void saved_searches_page::set_open_enabled(const bool enabled) {
    open_enabled = enabled;
    for (search_card* card : shown) {
        card->set_open_enabled(enabled);
    }
}

void saved_searches_page::show_last_deleted() {
    if (deleted.empty()) {
        undo_bar->clear();
        return;
    }
    undo_bar->show_notice(notice_kind::info, notices::just(qtTrId("saved.deleted").arg(QString::fromStdString(deleted.back().get_name()))), qtTrId("common.undo"));
}

void saved_searches_page::restore_last() {
    // a search that cannot be written stays, the error says why
    if (!deleted.empty() && searches->restore(deleted.back())) {
        deleted.pop_back();
    }
    show_last_deleted();
}

void saved_searches_page::follow_searches() {
    std::vector<search_card*> next;
    QWidget* inner = list->parentWidget();
    for (const user_data::search_summary& summary : searches->get()) {
        const auto kept = std::ranges::find_if(shown, [&summary](const search_card* card) { return card->shows(summary); });
        if (kept != shown.end()) {
            next.push_back(*kept);
            continue;
        }
        auto* card = new search_card(summary, searches, inner);
        card->set_open_enabled(open_enabled);
        connect(card, &search_card::open_requested, this, &saved_searches_page::open_requested);
        next.push_back(card);
    }
    for (search_card* card : shown) {
        list->removeWidget(card);
        if (!std::ranges::contains(next, card)) {
            card->hide();
            // the card may be the sender of this change
            card->deleteLater();
        }
    }
    shown = std::move(next);
    for (const auto& [index, card] : std::views::enumerate(shown)) {
        list->insertWidget(static_cast<int>(index), card);
    }
    const icon_drawer icon = game != nullptr ? icon_drawer(std::bind_front(&game_icons::piece, icons, data_structures::armor_piece_type::HELMET)) : icon_drawer();
    empty->show_state(icon, qtTrId("saved.no-saved-searches"), qtTrId("saved.no-saved-searches-hint"));
    pages->setCurrentIndex(searches->get().empty() ? 1 : 0);
}
