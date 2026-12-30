#include "saved_page.h"

#include <QTabWidget>
#include <QVBoxLayout>

#include "goal_state.h"
#include "saved_search_state.h"
#include "saved_searches_page.h"
#include "saved_sets_page.h"

using namespace Qt::Literals::StringLiterals;

saved_page::saved_page(goal_state* goals, owned_state* owned, saved_search_state* searches, QWidget* parent)
    : QWidget(parent), goals(goals), searches(searches) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    tabs = new QTabWidget(this);
    tabs->setObjectName("saved_tabs");
    tabs->setDocumentMode(true);
    sets_page = new saved_sets_page(goals, owned, tabs);
    sets_page->setObjectName("saved_sets_page");
    tabs->addTab(sets_page, QString());
    searches_page = new saved_searches_page(searches, tabs);
    searches_page->setObjectName("saved_searches_page");
    tabs->addTab(searches_page, QString());
    layout->addWidget(tabs);
    connect(goals, &goal_state::listed, this, &saved_page::show_counts);
    connect(searches, &saved_search_state::listed, this, &saved_page::show_counts);
    show_counts();
}

void saved_page::show_counts() {
    tabs->setTabText(tabs->indexOf(sets_page), qtTrId("tab.sets-count").arg(goals->get().size()));
    tabs->setTabText(tabs->indexOf(searches_page), qtTrId("tab.searches-count").arg(searches->get().size()));
}

void saved_page::set_game(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons) {
    sets_page->set_game(game, icons);
    tabs->setTabEnabled(tabs->indexOf(sets_page), game != nullptr && goals->has_file());
    searches_page->set_game(game, icons);
    tabs->setTabEnabled(tabs->indexOf(searches_page), searches->has_file());
}

bool saved_page::has_enabled_tab() const {
    return tabs->isTabEnabled(tabs->indexOf(sets_page)) || tabs->isTabEnabled(tabs->indexOf(searches_page));
}
