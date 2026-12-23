#include "extra_skills_page.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QStackedWidget>
#include <QStringList>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <ranges>

#include "branch_delegate.h"
#include "card_colours.h"
#include "empty_state.h"
#include "extra_row.h"
#include "game_icons.h"
#include "tinted_label.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    enum column : int { skills_column = 0, count_column, defence_column, branches_column, next_column, add_column };

    // the tooltips of the round buttons
    constexpr const char* ALL_ROWS = "Run Find Extra Skills again on every row";
    constexpr const char* NOTHING_LEFT = "No new combinations";

    QStringList to_list(const std::vector<std::string>& names) {
        QStringList out;
        for (const std::string& name : names) {
            out << QString::fromStdString(name);
        }
        return out;
    }

    std::vector<std::string> combination_of(const QTreeWidgetItem* item) {
        std::vector<std::string> out;
        for (const QString& name : item->data(skills_column, Qt::UserRole).toStringList()) {
            out.push_back(name.toStdString());
        }
        return out;
    }
}

extra_skills_page::extra_skills_page(QWidget* parent) : QWidget(parent) {
    for_label = new QLabel(this);
    for_label->setObjectName("extra_for");
    state = new tinted_label(muted_colour, this);
    state->setObjectName("extra_state");
    next_all = new QPushButton("+1 for All Rows (Slow)", this);
    next_all->setObjectName("extra_next_all");
    next_all->setToolTip(ALL_ROWS);
    next_all->setEnabled(false);
    list = new QTreeWidget(this);
    list->setObjectName("extra_list");
    list->setColumnCount(6);
    list->setHeaderLabels({"Skills", "+", "Defence", "Branches", "", ""});
    list->setRootIsDecorated(false);
    list->setAlternatingRowColors(true);
    list->setItemDelegateForColumn(skills_column, new branch_delegate(list));
    list->setSortingEnabled(true);
    list->sortByColumn(skills_column, Qt::AscendingOrder);
    list->header()->setSectionResizeMode(skills_column, QHeaderView::Stretch);
    list->header()->setSectionResizeMode(count_column, QHeaderView::ResizeToContents);
    list->header()->setSectionResizeMode(defence_column, QHeaderView::ResizeToContents);
    list->header()->setSectionResizeMode(branches_column, QHeaderView::ResizeToContents);
    list->setColumnHidden(branches_column, true);
    list->header()->setSectionResizeMode(next_column, QHeaderView::ResizeToContents);
    list->header()->setSectionResizeMode(add_column, QHeaderView::ResizeToContents);
    list->header()->setStretchLastSection(false);
    // one row of text above the list, so that the list never moves
    auto* top = new QHBoxLayout;
    top->addWidget(for_label, 1);
    top->addWidget(state);
    top->addWidget(next_all);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 6, 0, 0);
    layout->addLayout(top);
    pages = new QStackedWidget(this);
    pages->addWidget(list);
    empty = new empty_state(pages);
    empty->setObjectName("extra_empty");
    pages->addWidget(empty);
    pages->setCurrentWidget(empty);
    show_empty();
    layout->addWidget(pages, 1);
    // a double click or Enter adds the combination, a click only selects, a branch adds nothing
    const auto chosen = [this](const QTreeWidgetItem* item) {
        if (item->parent() == nullptr) {
            Q_EMIT combination_chosen(combination_of(item));
        }
    };
    connect(list, &QTreeWidget::itemActivated, this, chosen);
    connect(next_all, &QPushButton::clicked, this, &extra_skills_page::next_round_for_all_requested);
}

void extra_skills_page::clear() {
    for_label->clear();
    state->clear();
    list->clear();
    set_branch_names({});
    next_all->setEnabled(false);
    shown = 0;
    has_run = false;
    first_round = true;
    pages->setCurrentWidget(empty);
}

void extra_skills_page::set_icons(std::shared_ptr<const game_icons> new_icons) {
    icons = std::move(new_icons);
    show_empty();
}

void extra_skills_page::show_empty() {
    const icon_drawer icon = icons != nullptr && icons->has_icons() ? icon_drawer(std::bind_front(&game_icons::decoration, icons)) : icon_drawer();
    empty->show_state(icon, "No extra skills yet", "Find Extra Skills looks for one skill more.");
}

void extra_skills_page::show_running(const std::string& condition) {
    for_label->setText("For: " + QString::fromStdString(condition));
    state->setText("Searching");
    list->clear();
    pages->setCurrentWidget(list);
    set_branch_names({});
    shown = 0;
    has_run = true;
    first_round = true;
}

void extra_skills_page::set_branch_names(const std::vector<std::string>& names) {
    if (names == branches) {
        return;
    }
    branches = names;
    const bool many = branches.size() > 1;
    list->setColumnHidden(branches_column, !many);
    list->setRootIsDecorated(many);
    for (int row = 0; row < list->topLevelItemCount(); row++) {
        show_branches(list->topLevelItem(row));
    }
}

void extra_skills_page::show_branches(QTreeWidgetItem* item) const {
    qDeleteAll(item->takeChildren());
    item->setText(branches_column, QString());
    item->setData(branches_column, extra_row::SORT_ROLE, QVariant());
    const QVariantList defences = item->data(branches_column, Qt::UserRole).toList();
    if (branches.size() <= 1 || static_cast<std::size_t>(defences.size()) != branches.size()) {
        return;
    }
    const auto reached = static_cast<int>(std::ranges::count_if(defences, [](const QVariant& defence) { return defence.isValid(); }));
    item->setText(branches_column, reached == defences.size() ? u"all"_s : u"%1 of %2"_s.arg(reached).arg(defences.size()));
    item->setData(branches_column, extra_row::SORT_ROLE, reached);
    const QString extra = item->text(skills_column);
    for (const auto& [index, names] : std::views::enumerate(branches)) {
        const QVariant& defence = defences.at(index);
        // the Branches cell tells how many do not reach the row
        if (!defence.isValid()) {
            continue;
        }
        auto* branch = new extra_row(item);
        branch->setText(skills_column, names.empty() ? extra : extra + ", " + QString::fromStdString(names));
        branch->setData(skills_column, extra_row::BOLD_ROLE, static_cast<int>(extra.size()));
        branch->setData(defence_column, Qt::DisplayRole, defence);
        branch->setTextAlignment(defence_column, Qt::AlignRight | Qt::AlignVCenter);
        branch->setData(skills_column, extra_row::BRANCH_ROLE, static_cast<int>(index));
    }
}

void extra_skills_page::begin_round() {
    state->setText("Searching");
    shown = 0;
    first_round = false;
}

void extra_skills_page::show_stopping() {
    state->setText("Stopping");
}

void extra_skills_page::add_row(const user_data::extra_combination& combination) {
    auto* item = new extra_row;
    const QStringList skills = to_list(combination.get_skills());
    item->setText(skills_column, skills.join(", "));
    item->setData(skills_column, Qt::UserRole, skills);
    // numbers, so that the columns sort by value
    item->setData(count_column, Qt::DisplayRole, static_cast<int>(combination.get_skills().size()));
    item->setTextAlignment(count_column, Qt::AlignRight | Qt::AlignVCenter);
    item->setData(defence_column, Qt::DisplayRole, combination.get_best_defence());
    item->setTextAlignment(defence_column, Qt::AlignRight | Qt::AlignVCenter);
    QVariantList defences;
    for (const std::optional<int>& defence : combination.get_branch_defences()) {
        defences << (defence.has_value() ? QVariant(defence.value()) : QVariant());
    }
    item->setData(branches_column, Qt::UserRole, defences);
    show_branches(item);
    list->addTopLevelItem(item);
    auto* next = new QPushButton("+1");
    next->setObjectName("extra_next");
    next->setToolTip("Run Find Extra Skills again on this row");
    next->setEnabled(false);
    connect(next, &QPushButton::clicked, this, [this, item] { Q_EMIT next_round_requested(combination_of(item)); });
    list->setItemWidget(item, next_column, next);
    auto* add = new QPushButton("Add");
    add->setObjectName("extra_add");
    add->setToolTip("Add these skills to the search");
    connect(add, &QPushButton::clicked, this, [this, item] { Q_EMIT combination_chosen(combination_of(item)); });
    list->setItemWidget(item, add_column, add);
}

void extra_skills_page::show_found(const std::vector<user_data::extra_combination>& found) {
    // the rows of a round only grow during the round
    for (std::size_t index = shown; index < found.size(); index++) {
        add_row(found.at(index));
    }
    shown = std::max(shown, found.size());
}

void extra_skills_page::show_finished(const user_data::extra_result& result, const double seconds) {
    show_found(result.get_found());
    const std::size_t count = result.get_found().size();
    const QString time = QLocale().toString(seconds, 'f', 1);
    if (!result.is_complete()) {
        state->setText("Stopped");
    }
    else if (!result.has_base_sets()) {
        state->setText("No sets found");
    }
    else if (first_round) {
        state->setText(count == 0 ? u"No extra skills"_s : u"%1 extra skills · %2 s"_s.arg(count).arg(time));
    }
    else {
        state->setText(count == 0 ? u"No new combinations"_s : u"%1 new combinations · %2 s"_s.arg(count).arg(time));
    }
}

void extra_skills_page::show_failed(const std::vector<user_data::extra_combination>& found) {
    show_found(found);
    state->setText("Failed");
}

void extra_skills_page::set_list_enabled(const bool enabled) {
    list->setEnabled(enabled);
}

void extra_skills_page::update_round_buttons(const user_data::combination_book* book, const bool idle) {
    const bool can_extend = idle && book != nullptr && book->can_extend();
    bool any = false;
    for (int row = 0; row < list->topLevelItemCount(); row++) {
        QTreeWidgetItem* item = list->topLevelItem(row);
        auto* next = qobject_cast<QPushButton*>(list->itemWidget(item, next_column));
        if (next == nullptr) {
            continue;
        }
        // a row with nothing left stays so, the book is not asked about it again
        bool left = !item->data(next_column, Qt::UserRole).toBool();
        if (can_extend && left && !book->has_next_round(combination_of(item))) {
            left = false;
            item->setData(next_column, Qt::UserRole, true);
            next->setToolTip(NOTHING_LEFT);
        }
        next->setEnabled(can_extend && left);
        any = any || left;
    }
    next_all->setEnabled(can_extend && any);
    // every reachable combination is a row
    next_all->setToolTip(can_extend && !any ? NOTHING_LEFT : ALL_ROWS);
}

std::optional<std::size_t> extra_skills_page::found_count() const {
    if (!has_run) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(list->topLevelItemCount());
}
