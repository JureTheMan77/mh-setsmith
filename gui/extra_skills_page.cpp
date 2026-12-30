#include "extra_skills_page.h"

#include <algorithm>
#include <ranges>
#include <utility>

#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStringList>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "card_colours.h"
#include "empty_state.h"
#include "extra_row.h"
#include "extra_row_delegate.h"
#include "extra_sets_panel.h"
#include "game_icons.h"
#include "tinted_label.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    enum column : int { skills_column = 0, defence_column, branches_column, next_column, add_column, count_column };

    // the tooltips of the round buttons
    constexpr const char* ALL_ROWS = QT_TRID_NOOP("extra.next-in-every-row");
    constexpr const char* ONE_ROW = QT_TRID_NOOP("extra.next-in-this-row");
    constexpr const char* NOTHING_LEFT = QT_TRID_NOOP("extra.no-new-combinations");

    // the rows above and below the view that have their buttons already when they scroll in
    constexpr int ROWS_AROUND = 10;

    // the room between the icons of a combination
    constexpr int ICON_GAP = 2;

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

    std::vector<std::optional<int>> branch_defences_of(const QTreeWidgetItem* item) {
        std::vector<std::optional<int>> out;
        for (const QVariant& defence : item->data(branches_column, Qt::UserRole).toList()) {
            out.push_back(defence.isValid() ? std::optional(defence.toInt()) : std::nullopt);
        }
        return out;
    }

    int width_of_icons(const std::size_t count) {
        return static_cast<int>(count) * (skill_icons::SIZE + ICON_GAP) - ICON_GAP;
    }
}

extra_skills_page::extra_skills_page(QWidget* parent) : QWidget(parent), queue(this) {
    for_label = new QLabel(this);
    for_label->setObjectName("extra_for");
    state = new tinted_label(muted_colour, this);
    state->setObjectName("extra_state");
    next_all = new QPushButton(qtTrId("extra.next-for-all"), this);
    next_all->setObjectName("extra_next_all");
    next_all->setToolTip(qtTrId(ALL_ROWS));
    next_all->setEnabled(false);
    list = new QTreeWidget(this);
    list->setObjectName("extra_list");
    list->setHeaderLabels({qtTrId("skills.skills"), qtTrId("stat.defence"), qtTrId("extra.branches"), "", "", "+"});
    // shown right after the skills
    list->header()->moveSection(count_column, skills_column + 1);
    list->headerItem()->setToolTip(count_column, qtTrId("extra.number-of-levels"));
    // the first click has the most on top
    for (int column = 0; column < list->columnCount(); column++) {
        list->headerItem()->setData(column, Qt::InitialSortOrderRole, column == skills_column ? Qt::AscendingOrder : Qt::DescendingOrder);
    }
    list->setRootIsDecorated(false);
    list->setAlternatingRowColors(true);
    // a double click adds, the click before it opened the row
    list->setExpandsOnDoubleClick(false);
    // an open row may be higher than the list
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setSortingEnabled(true);
    list->sortByColumn(defence_column, Qt::DescendingOrder);
    list->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    list->header()->setSectionResizeMode(skills_column, QHeaderView::Stretch);
    list->setColumnHidden(branches_column, true);
    list->setColumnHidden(count_column, true);
    list->header()->setStretchLastSection(false);
    list->setItemDelegate(new extra_row_delegate(list));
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
    connect(list, &QTreeWidget::itemClicked, this, [](QTreeWidgetItem* item) { item->setExpanded(!item->isExpanded()); });
    connect(list, &QTreeWidget::itemExpanded, this, &extra_skills_page::open_row);
    // not itemActivated, which is one click on some desktops; Enter comes through the event filter
    connect(list, &QTreeWidget::itemDoubleClicked, this, [this](const QTreeWidgetItem* item) { choose(item); });
    list->installEventFilter(this);
    connect(next_all, &QPushButton::clicked, this, &extra_skills_page::next_round_for_all_requested);
    place_widgets.setSingleShot(true);
    connect(&place_widgets, &QTimer::timeout, this, &extra_skills_page::place_rows);
    // other rows came into view; not at once, the list may be in the middle of its layout
    dress_again.setSingleShot(true);
    connect(&dress_again, &QTimer::timeout, this, &extra_skills_page::dress_rows);
    const auto dress_soon = [this] { dress_again.start(); };
    connect(list->verticalScrollBar(), &QScrollBar::valueChanged, this, dress_soon);
    connect(list->verticalScrollBar(), &QScrollBar::rangeChanged, this, dress_soon);
    connect(list->header(), &QHeaderView::sortIndicatorChanged, this, dress_soon);
    // the panels are as wide as the list
    connect(list->header(), &QHeaderView::sectionResized, this, [this] {
        for (const auto& [panel, place] : panels) {
            fit(panel, place);
        }
    });
}

extra_skills_page::~extra_skills_page() {
    // the list still scrolls and resizes while it goes, its slots need the timers and the panels
    delete list;
}

void extra_skills_page::clear_rows() {
    queue.clear();
    opened = nullptr;
    held = nullptr;
    round_book = nullptr;
    first_count.reset();
    levels.clear();
    dressed.clear();
    panels.clear();
    list->clear();
    cards.reset();
    list->setRootIsDecorated(false);
    list->setIconSize(QSize(skill_icons::SIZE, skill_icons::SIZE));
    base_defence.reset();
    beside_armor = 0;
    if (list->sortColumn() == count_column) {
        list->sortByColumn(defence_column, Qt::DescendingOrder);
    }
    list->setColumnHidden(count_column, true);
    set_branch_names({});
    shown = 0;
    first_round = true;
}

void extra_skills_page::clear() {
    for_label->clear();
    state->clear();
    clear_rows();
    next_all->setEnabled(false);
    has_run = false;
    pages->setCurrentWidget(empty);
}

void extra_skills_page::set_icons(std::shared_ptr<const game_icons> new_icons) {
    icons = std::move(new_icons);
    show_empty();
}

void extra_skills_page::show_empty() {
    const icon_drawer icon = icons != nullptr && icons->has_icons() ? icon_drawer(std::bind_front(&game_icons::decoration, icons)) : icon_drawer();
    empty->show_state(icon, qtTrId("extra.none-yet"), qtTrId("extra.none-yet-hint"));
}

void extra_skills_page::show_running(const std::string& condition) {
    for_label->setText(qtTrId("extra.for").arg(QString::fromStdString(condition)));
    state->setText(qtTrId("search.searching"));
    clear_rows();
    pages->setCurrentWidget(list);
    has_run = true;
}

void extra_skills_page::set_branch_names(const std::vector<std::string>& names) {
    if (names == branches) {
        return;
    }
    branches = names;
    list->setColumnHidden(branches_column, branches.size() <= 1);
    for (int row = 0; row < list->topLevelItemCount(); row++) {
        show_branches(list->topLevelItem(row));
    }
}

void extra_skills_page::set_skill_icons(std::shared_ptr<const skill_icons> new_icons) {
    skills_drawn = std::move(new_icons);
}

void extra_skills_page::set_levels(std::map<std::string, int> new_levels) {
    levels = std::move(new_levels);
}

void extra_skills_page::set_cards(card_context context) {
    cards = std::move(context);
    beside_armor = cards->get_game()->defence_beside_armor(cards->get_conditions().get_weapon_name());
    list->setRootIsDecorated(true);
}

void extra_skills_page::set_base_defence(const int defence) {
    if (base_defence == defence) {
        return;
    }
    base_defence = defence;
    for (int row = 0; row < list->topLevelItemCount(); row++) {
        show_defence(list->topLevelItem(row));
    }
}

void extra_skills_page::show_defence(QTreeWidgetItem* item) const {
    const int defence = item->data(defence_column, extra_row::SORT_ROLE).toInt();
    if (!base_defence.has_value()) {
        item->setText(defence_column, QString::number(defence + beside_armor));
        return;
    }
    // more than without it for a skill that raises the defence itself
    const int more = defence - *base_defence;
    const QString difference = more == 0 ? u"="_s : more > 0 ? u"+%1"_s.arg(more) : u"−%1"_s.arg(-more);
    item->setText(defence_column, u"%1 (%2)"_s.arg(defence + beside_armor).arg(difference));
}

void extra_skills_page::show_branches(QTreeWidgetItem* item) const {
    const std::vector<std::optional<int>> defences = branch_defences_of(item);
    if (branches.size() <= 1 || defences.size() != branches.size()) {
        item->setText(branches_column, QString());
        item->setData(branches_column, extra_row::SORT_ROLE, QVariant());
        return;
    }
    const auto reached = static_cast<int>(std::ranges::count_if(defences, [](const std::optional<int>& defence) { return defence.has_value(); }));
    item->setText(branches_column, qtTrId("extra.branches-reached").arg(reached).arg(defences.size()));
    item->setData(branches_column, extra_row::SORT_ROLE, reached);
    item->setData(branches_column, extra_row::MUTED_ROLE, static_cast<std::size_t>(reached) == defences.size());
}

QIcon extra_skills_page::icon_of(const std::vector<std::string>& skills) const {
    if (skills_drawn == nullptr) {
        return {};
    }
    std::vector<QIcon> drawn;
    for (const std::string& skill : skills) {
        if (QIcon icon = skills_drawn->icon_of(skill); !icon.isNull()) {
            drawn.push_back(std::move(icon));
        }
    }
    if (drawn.size() <= 1) {
        return drawn.empty() ? QIcon() : drawn.front();
    }
    QIcon out;
    for (const qreal ratio : {1.0, 2.0}) {
        QPixmap row(QSize(width_of_icons(drawn.size()), skill_icons::SIZE) * ratio);
        row.setDevicePixelRatio(ratio);
        row.fill(Qt::transparent);
        QPainter painter(&row);
        for (const auto& [index, icon] : std::views::enumerate(drawn)) {
            painter.drawPixmap(static_cast<int>(index) * (skill_icons::SIZE + ICON_GAP), 0, icon.pixmap(QSize(skill_icons::SIZE, skill_icons::SIZE), ratio));
        }
        painter.end();
        out.addPixmap(row);
    }
    return out;
}

void extra_skills_page::begin_round() {
    state->setText(qtTrId("search.searching"));
    shown = 0;
    first_round = false;
}

void extra_skills_page::show_stopping() {
    state->setText(qtTrId("search.stopping"));
}

QTreeWidgetItem* extra_skills_page::make_row(const user_data::extra_combination& combination) {
    auto* item = new extra_row;
    const QStringList skills = to_list(combination.get_skills());
    item->setText(skills_column, skills.join(", "));
    item->setData(skills_column, Qt::UserRole, skills);
    item->setIcon(skills_column, icon_of(combination.get_skills()));
    if (const int width = width_of_icons(combination.get_skills().size()); width > list->iconSize().width()) {
        list->setIconSize(QSize(width, skill_icons::SIZE));
    }
    int count = 0;
    for (const std::string& skill : combination.get_skills()) {
        const auto found = levels.find(skill);
        count += found != levels.end() ? found->second : 1;
    }
    item->setText(count_column, QString::number(count));
    item->setTextAlignment(count_column, Qt::AlignRight | Qt::AlignVCenter);
    item->setData(count_column, extra_row::SORT_ROLE, count);
    item->setData(count_column, extra_row::SECOND_ROLE, combination.get_best_defence());
    // one count in every row tells nothing
    if (first_count.value_or(count) != count) {
        list->setColumnHidden(count_column, false);
    }
    first_count = first_count.value_or(count);
    item->setData(defence_column, extra_row::SORT_ROLE, combination.get_best_defence());
    item->setTextAlignment(defence_column, Qt::AlignRight | Qt::AlignVCenter);
    show_defence(item);
    QVariantList defences;
    for (const std::optional<int>& defence : combination.get_branch_defences()) {
        defences << (defence.has_value() ? QVariant(defence.value()) : QVariant());
    }
    item->setData(branches_column, Qt::UserRole, defences);
    show_branches(item);
    if (cards.has_value()) {
        // the place of the panel, which is made when the row opens
        auto* place = new QTreeWidgetItem(item);
        place->setFlags(Qt::ItemIsEnabled);
    }
    return item;
}

void extra_skills_page::dress_rows() {
    QTreeWidgetItem* top = list->itemAt(0, 0);
    if (top != nullptr && top->parent() != nullptr) {
        top = top->parent();
    }
    std::set<QTreeWidgetItem*> near;
    const int first = top != nullptr ? list->indexOfTopLevelItem(top) : 0;
    int below = 0;
    for (int row = std::max(0, first - ROWS_AROUND); row < list->topLevelItemCount() && below < ROWS_AROUND; row++) {
        QTreeWidgetItem* item = list->topLevelItem(row);
        near.insert(item);
        below += row > first && !is_in_list(item) ? 1 : 0;
    }
    std::erase_if(dressed, [&](QTreeWidgetItem* item) {
        if (near.contains(item)) {
            return false;
        }
        for (const int column : {next_column, add_column}) {
            take_focus_from(list->itemWidget(item, column));
            list->removeItemWidget(item, column);
        }
        return true;
    });
    for (QTreeWidgetItem* item : near) {
        if (dressed.insert(item).second) {
            dress_row(item);
        }
    }
}

void extra_skills_page::take_focus_from(const QWidget* button) {
    if (button->hasFocus()) {
        list->setFocus();
    }
}

void extra_skills_page::dress_row(QTreeWidgetItem* item) {
    auto* next = new QPushButton("+1");
    next->setObjectName("extra_next");
    connect(next, &QPushButton::clicked, this, [this, item] { Q_EMIT next_round_requested(combination_of(item)); });
    list->setItemWidget(item, next_column, next);
    update_next_button(item);
    auto* add = new QPushButton(qtTrId("common.add"));
    add->setObjectName("extra_add");
    add->setToolTip(qtTrId("extra.add-tip"));
    add->setEnabled(can_add);
    connect(add, &QPushButton::clicked, this, [this, item] { choose(item); });
    list->setItemWidget(item, add_column, add);
}

void extra_skills_page::choose(const QTreeWidgetItem* item) {
    if (can_add && item->parent() == nullptr) {
        Q_EMIT combination_chosen(combination_of(item));
    }
}

void extra_skills_page::open_row(QTreeWidgetItem* item) {
    if (!cards.has_value() || item->parent() != nullptr || item->childCount() == 0) {
        return;
    }
    QTreeWidgetItem* place = item->child(0);
    auto* panel = qobject_cast<extra_sets_panel*>(list->itemWidget(place, skills_column));
    if (panel == nullptr) {
        panel = new extra_sets_panel(
            *cards, &queue,
            user_data::extra_combination(combination_of(item), item->data(defence_column, extra_row::SORT_ROLE).toInt(), branch_defences_of(item)), branches);
        // here and not for every new row, each call lays the whole list out
        place->setFirstColumnSpanned(true);
        list->setItemWidget(place, skills_column, panel);
        panels.emplace(panel, place);
        panel->installEventFilter(this);
    }
    panel->search();
    opened = item;
    hold_place();
    fit(panel, place);
    place_widgets.start();
}

bool extra_skills_page::is_in_list(const QTreeWidgetItem* item) const {
    const QRect at = list->visualItemRect(item);
    return at.bottom() >= 0 && at.top() < list->viewport()->height();
}

void extra_skills_page::hold_place() {
    if (held != nullptr) {
        return;
    }
    // a row scrolled away or folded since the click is not brought back
    if (opened != nullptr && (!opened->isExpanded() || !is_in_list(opened))) {
        opened = nullptr;
    }
    held = opened != nullptr ? opened : list->itemAt(0, 0);
    held_top = held != nullptr ? list->visualItemRect(held).top() : 0;
}

void extra_skills_page::place_rows() {
    QScrollBar* scroll = list->verticalScrollBar();
    list->doItemsLayout();
    if (const QTreeWidgetItem* still = std::exchange(held, nullptr); still != nullptr) {
        scroll->setValue(scroll->value() + list->visualItemRect(still).top() - held_top);
    }
    if (opened == nullptr) {
        return;
    }
    const int top = list->visualItemRect(opened).top();
    const int below = list->visualItemRect(opened->child(0)).bottom() + 1 - list->viewport()->height();
    if (top < 0 || below > 0) {
        scroll->setValue(scroll->value() + (top < 0 ? top : std::min(top, below)));
    }
    const auto* panel = qobject_cast<extra_sets_panel*>(list->itemWidget(opened->child(0), skills_column));
    if (panel == nullptr) {
        opened = nullptr;
        return;
    }
    // a card that came just now starts the timer again
    fit(panel, opened->child(0));
    if (!panel->is_waiting() && !place_widgets.isActive()) {
        opened = nullptr;
    }
}

void extra_skills_page::fit(const extra_sets_panel* panel, QTreeWidgetItem* place) {
    // a panel stands two steps in: the row and its child
    const int height = panel->needed_height(list->viewport()->width() - 2 * list->indentation());
    if (place->sizeHint(skills_column).height() != height) {
        // before the list learns the height, it may move its rows before the timer ends
        hold_place();
        place->setSizeHint(skills_column, QSize(0, height));
        place_widgets.start();
    }
}

bool extra_skills_page::eventFilter(QObject* watched, QEvent* event) {
    // Enter on a button of the list climbs to the list too, but adds nothing
    if (watched == list && event->type() == QEvent::KeyPress && list->hasFocus()) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (const QTreeWidgetItem* row = list->currentItem(); row != nullptr && (key == Qt::Key_Return || key == Qt::Key_Enter)) {
            choose(row);
            return true;
        }
    }
    // a card opened, folded or got another part
    if (event->type() == QEvent::LayoutRequest) {
        if (const auto found = panels.find(qobject_cast<extra_sets_panel*>(watched)); found != panels.end()) {
            fit(found->first, found->second);
        }
    }
    return QWidget::eventFilter(watched, event);
}

void extra_skills_page::show_found(const std::vector<user_data::extra_combination>& found) {
    if (shown >= found.size()) {
        return;
    }
    // new rows may come above the ones the player reads, those stay in place; at the top of a closed list the best rows show
    QScrollBar* scroll = list->verticalScrollBar();
    const bool reading = scroll->value() > 0 || std::ranges::any_of(panels | std::views::values, [](const QTreeWidgetItem* place) { return place->parent()->isExpanded(); });
    const QTreeWidgetItem* first = reading ? list->itemAt(0, 0) : nullptr;
    const int top = first != nullptr ? list->visualItemRect(first).top() : 0;
    // the rows of a round only grow during the round
    QList<QTreeWidgetItem*> rows;
    for (std::size_t index = shown; index < found.size(); index++) {
        rows.append(make_row(found.at(index)));
    }
    shown = found.size();
    // a sorted list takes rows one by one and lays itself out after each
    list->setSortingEnabled(false);
    list->addTopLevelItems(rows);
    list->setSortingEnabled(true);
    if (first != nullptr) {
        scroll->setValue(scroll->value() + list->visualItemRect(first).top() - top);
    }
    dress_rows();
}

void extra_skills_page::show_finished(const user_data::extra_result& result, const double seconds) {
    if (const std::optional<int> base = result.get_base_defence()) {
        set_base_defence(*base);
    }
    show_found(result.get_found());
    const std::size_t count = result.get_found().size();
    const QString time = QLocale().toString(seconds, 'f', 1);
    if (!result.is_complete()) {
        state->setText(qtTrId("search.stopped"));
    }
    else if (!result.has_base_sets()) {
        state->setText(qtTrId("results.no-sets-found"));
    }
    else if (first_round) {
        state->setText(count == 0 ? qtTrId("extra.none") : qtTrId("extra.summary").arg(count).arg(time));
    }
    else {
        state->setText(count == 0 ? qtTrId("extra.no-new-combinations") : qtTrId("extra.new-summary").arg(count).arg(time));
    }
}

void extra_skills_page::show_failed(const std::vector<user_data::extra_combination>& found) {
    show_found(found);
    state->setText(qtTrId("search.failed"));
}

void extra_skills_page::set_adding_enabled(const bool enabled) {
    if (can_add == enabled) {
        return;
    }
    can_add = enabled;
    for (QTreeWidgetItem* item : dressed) {
        QWidget* add = list->itemWidget(item, add_column);
        if (!enabled) {
            take_focus_from(add);
        }
        add->setEnabled(enabled);
    }
}

void extra_skills_page::update_round_buttons(const user_data::combination_book* book, const bool idle) {
    const bool can_extend = idle && book != nullptr && book->can_extend();
    round_book = can_extend ? book : nullptr;
    for (QTreeWidgetItem* item : dressed) {
        update_next_button(item);
    }
    // every reachable combination is a row, one with something left is enough
    bool any = false;
    for (int row = 0; can_extend && !any && row < list->topLevelItemCount(); row++) {
        any = has_next_round(list->topLevelItem(row));
    }
    next_all->setEnabled(any);
    next_all->setToolTip(qtTrId(can_extend && !any ? NOTHING_LEFT : ALL_ROWS));
}

bool extra_skills_page::has_next_round(QTreeWidgetItem* item) const {
    if (item->data(next_column, Qt::UserRole).toBool()) {
        return false;
    }
    if (round_book != nullptr && !round_book->has_next_round(combination_of(item))) {
        item->setData(next_column, Qt::UserRole, true);
        return false;
    }
    return true;
}

void extra_skills_page::update_next_button(QTreeWidgetItem* item) {
    QWidget* next = list->itemWidget(item, next_column);
    const bool left = has_next_round(item);
    const bool enabled = round_book != nullptr && left;
    if (!enabled) {
        take_focus_from(next);
    }
    next->setEnabled(enabled);
    next->setToolTip(qtTrId(left ? ONE_ROW : NOTHING_LEFT));
}

std::optional<std::size_t> extra_skills_page::found_count() const {
    if (!has_run) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(list->topLevelItemCount());
}
