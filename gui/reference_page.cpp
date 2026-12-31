#include "reference_page.h"

#include <algorithm>
#include <array>
#include <exception>
#include <functional>
#include <utility>

#include <QComboBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QScopedValueRollback>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>

#include "common/sqlite_error.h"
#include "empty_state.h"
#include "game_icons.h"
#include "rank_words.h"
#include "reference_list_model.h"
#include "reference_list_view.h"
#include "reference_panel.h"
#include "reference_row_delegate.h"

namespace {
    using user_data::reference_history;
    using user_data::reference_kind;
    using user_data::reference_order;
    using user_data::reference_place;
    using user_data::reference_subject;

    // the list takes a third of the page between these two
    constexpr int LEAST_LIST_WIDTH = 170;
    constexpr int LIST_WIDTH = 300;
}

reference_page::reference_page(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    auto* bar = new QHBoxLayout();
    const auto step_button = [&](const char* name, const char* icon, const Qt::ArrowType arrow, const QString& tip) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setIcon(QIcon::fromTheme(icon));
        if (button->icon().isNull()) {
            button->setArrowType(arrow);
        }
        button->setToolTip(tip);
        button->setAutoRaise(true);
        button->setEnabled(false);
        bar->addWidget(button);
        return button;
    };
    back = step_button("reference_back", "go-previous", Qt::LeftArrow, qtTrId("reference.back"));
    forward = step_button("reference_forward", "go-next", Qt::RightArrow, qtTrId("reference.forward"));
    find = new QLineEdit(this);
    find->setObjectName("reference_find");
    find->setPlaceholderText(qtTrId("reference.find"));
    find->setClearButtonEnabled(true);
    bar->addWidget(find, 1);
    ranks = new QComboBox(this);
    ranks->setObjectName("reference_rank");
    using enum user_data::rank_filter;
    for (const user_data::rank_filter filter : {all, low, high, g, treasure, training}) {
        ranks->addItem(rank_words::filter_name(filter), QVariant::fromValue(static_cast<int>(filter)));
    }
    bar->addWidget(ranks);
    layout->addLayout(bar);

    kinds = new QTabBar(this);
    kinds->setObjectName("reference_kinds");
    kinds->setExpanding(false);
    for (const reference_kind kind : user_data::REFERENCE_KINDS) {
        kinds->addTab(reference_list_model::kind_name(kind));
    }
    layout->addWidget(kinds);

    split = new QSplitter(this);
    split->setObjectName("reference_split");
    split->setChildrenCollapsible(false);
    auto* left = new QWidget(split);
    auto* left_layout = new QVBoxLayout(left);
    left_layout->setContentsMargins({});
    order = new QComboBox(left);
    order->setObjectName("reference_order");
    order->addItem(qtTrId("owned.game-order"), QVariant::fromValue(static_cast<int>(reference_order::game)));
    order->addItem(qtTrId("common.name"), QVariant::fromValue(static_cast<int>(reference_order::name)));
    left_layout->addWidget(order);
    list_pages = new QStackedWidget(left);
    left_layout->addWidget(list_pages, 1);
    rows = new reference_list_model(this);
    list = new reference_list_view(list_pages);
    list->setObjectName("reference_list");
    list->setModel(rows);
    list->setItemDelegate(new reference_row_delegate(list));
    list->setIconSize({reference_list_model::ICON_SIZE, reference_list_model::ICON_SIZE});
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    list_pages->addWidget(list);
    nothing = new empty_state(list_pages);
    nothing->setObjectName("reference_nothing");
    list_pages->addWidget(nothing);
    split->addWidget(left);
    panel = new reference_panel(split);
    panel->setObjectName("reference_panel");
    split->addWidget(panel);
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    connect(split, &QSplitter::splitterMoved, this, [this] { split_moved = true; });
    layout->addWidget(split, 1);

    connect(back, &QToolButton::clicked, this, [this] { go(&reference_history::back); });
    connect(forward, &QToolButton::clicked, this, [this] { go(&reference_history::forward); });
    connect(find, &QLineEdit::textChanged, this, &reference_page::search);
    // a click on the chosen tab clears the search too
    connect(kinds, &QTabBar::tabBarClicked, this, [this](const int tab) {
        if (tab >= 0 && tab == kinds->currentIndex()) {
            show_kind();
        }
    });
    connect(kinds, &QTabBar::currentChanged, this, [this] {
        if (!moving) {
            show_kind();
        }
    });
    connect(ranks, &QComboBox::currentIndexChanged, this, &reference_page::change_rank);
    connect(order, &QComboBox::currentIndexChanged, this, [this] {
        const QScopedValueRollback quiet(moving, true);
        fill_rows();
        select_shown();
    });
    connect(list->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& current) {
        if (const std::optional<reference_subject> subject = rows->subject_at(current); subject && !moving) {
            open(*subject);
        }
    });
    connect(list, &QTreeView::expanded, this, [this](const QModelIndex& index) {
        if (!is_searching()) {
            open_groups.insert(index.data(reference_list_model::group_role).toString());
        }
    });
    connect(list, &QTreeView::collapsed, this, [this](const QModelIndex& index) {
        if (!is_searching()) {
            open_groups.erase(index.data(reference_list_model::group_role).toString());
        }
    });
    connect(panel, &reference_panel::sought_changed, this, [this](const reference_subject& zone, const std::vector<reference_subject>& sought) { open(zone, sought); });
    connect(panel, &reference_panel::link_clicked, this, &reference_page::open_link);
    setEnabled(false);
}

void reference_page::set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons, const std::filesystem::path& new_file) {
    if (new_game == game) {
        return;
    }
    game = std::move(new_game);
    icons = std::move(new_icons);
    file = new_file;
    history.clear();
    shown.reset();
    // the rows point into the old data
    rows->set_data(nullptr);
    panel->set_data(nullptr);
    data.reset();
    {
        const QScopedValueRollback quiet(moving, true);
        find->clear();
        kinds->setCurrentIndex(0);
    }
    back->setEnabled(false);
    forward->setEnabled(false);
    setEnabled(game != nullptr);
    if (isVisible() && game != nullptr) {
        need_data();
        show_kind();
    }
}

void reference_page::set_cleared(const std::set<int>& bits) {
    rows->set_cleared(bits);
    panel->set_cleared(bits);
}

void reference_page::read_new_routes() {
    if (data == nullptr) {
        return;
    }
    try {
        panel->take_new_routes(data->read_new_routes(file));
    }
    catch (const common::sqlite_error&) {
        // locked for a moment, the next one brings them too
    }
}

void reference_page::showEvent(QShowEvent* event) {
    if (game != nullptr && !shown) {
        need_data();
        show_kind();
    }
    QWidget::showEvent(event);
    if (std::exchange(centre_later, false)) {
        list->scrollTo(list->currentIndex(), QAbstractItemView::PositionAtCenter);
    }
}

void reference_page::need_data() {
    if (data != nullptr || game == nullptr) {
        return;
    }
    try {
        data = std::make_shared<reference_data>(game, icons, user_data::reference_book::load(file));
    }
    catch (const std::exception& failure) {
        // the file was fine when the game was read from it
        nothing->show_state(icon_drawer(), qtTrId("reference.unreadable"), QString::fromUtf8(failure.what()));
        list_pages->setCurrentWidget(nothing);
        return;
    }
    rows->set_data(data);
    panel->set_data(data);
    fill_rows();
}

void reference_page::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    if (!split_moved) {
        const int list = std::clamp(width() / 3, LEAST_LIST_WIDTH, LIST_WIDTH);
        split->setSizes({list, std::max(1, width() - list)});
    }
}

std::optional<reference_subject> reference_page::subject_of(const shown_thing& thing) {
    need_data();
    if (data == nullptr) {
        return std::nullopt;
    }
    const int* item = std::get_if<int>(&thing);
    return item != nullptr ? data->get_catalog().of_item(*item) : data->get_catalog().of_gear(std::get<user_data::gear_ref>(thing));
}

reference_kind reference_page::chosen_kind() const {
    return static_cast<reference_kind>(kinds->currentIndex());
}

user_data::rank_filter reference_page::chosen_rank() const {
    return static_cast<user_data::rank_filter>(ranks->currentData().toInt());
}

bool reference_page::is_searching() const {
    return !find->text().trimmed().isEmpty();
}

void reference_page::offer_ranks() {
    ranks->setVisible(is_searching() || (data != nullptr && data->get_catalog().has_ranks(chosen_kind())));
}

void reference_page::change_rank() {
    if (moving || data == nullptr) {
        return;
    }
    panel->set_filter(chosen_rank());
    if (!is_searching()) {
        const QScopedValueRollback quiet(moving, true);
        fill_rows();
        select_shown();
    }
    else {
        search();
    }
}

void reference_page::fill_rows() {
    // hits have an order of their own
    order->setEnabled(true);
    // the quests have headings and one order, the monsters are by name anyway
    order->setVisible(chosen_kind() < reference_kind::quest);
    offer_ranks();
    rows->show_kind(chosen_kind(), static_cast<reference_order>(order->currentData().toInt()), chosen_rank());
    unfold();
}

void reference_page::unfold() {
    // only the groups have quests, whose rows are taller
    list->setUniformRowHeights(!rows->is_grouped());
    list->setRootIsDecorated(rows->is_grouped());
    if (!rows->is_grouped()) {
        return;
    }
    for (int number = 0; number < rows->rowCount(); number++) {
        const QModelIndex heading = rows->index(number, 0);
        list->setExpanded(heading, is_searching() || open_groups.contains(heading.data(reference_list_model::group_role).toString()));
    }
}

void reference_page::show_kind() {
    if (data == nullptr) {
        return;
    }
    {
        const QScopedValueRollback quiet(moving, true);
        find->clear();
        fill_rows();
        list_pages->setCurrentWidget(list);
    }
    if (shown && shown->get_kind() == chosen_kind()) {
        select_shown();
    }
    else if (const std::optional<reference_subject> first = rows->first_subject()) {
        // the groups are read first
        const std::set<QString> were_open = open_groups;
        open(*first);
        open_groups = were_open;
        unfold();
    }
}

void reference_page::search() {
    if (moving || data == nullptr) {
        return;
    }
    const std::string text = find->text().toStdString();
    if (!is_searching()) {
        fill_rows();
    }
    else {
        order->setEnabled(false);
        offer_ranks();
        rows->show_hits(data->get_catalog().find(text, chosen_rank()));
        unfold();
    }
    if (rows->rowCount() == 0) {
        nothing->show_state(icons->has_icons() ? icon_drawer(std::bind_front(&game_icons::material, icons)) : icon_drawer(), qtTrId("reference.nothing"));
        list_pages->setCurrentWidget(nothing);
        return;
    }
    list_pages->setCurrentWidget(list);
    list->scrollToTop();
    select_shown();
}

void reference_page::select_shown() {
    const QScopedValueRollback quiet(moving, true);
    const QModelIndex row = shown ? rows->row_of(*shown) : QModelIndex();
    // the list itself would bring it only to the edge
    const bool in_view = row.isValid() && list->viewport()->rect().contains(list->visualRect(row));
    list->setCurrentIndex(row);
    centre_later = !list->isVisible();
    if (row.isValid() && !in_view) {
        list->scrollTo(row, QAbstractItemView::PositionAtCenter);
    }
}

void reference_page::show_place(const reference_place& place) {
    const reference_subject& subject = place.get_subject();
    shown = subject;
    {
        const QScopedValueRollback quiet(moving, true);
        kinds->setCurrentIndex(static_cast<int>(subject.get_kind()));
        if (!rows->row_of(subject).isValid()) {
            find->clear();
            fill_rows();
            list_pages->setCurrentWidget(list);
        }
        if (!rows->row_of(subject).isValid()) {
            // the chosen rank hides it
            ranks->setCurrentIndex(0);
            fill_rows();
        }
    }
    select_shown();
    panel->show_subject(subject, chosen_rank(), place.get_scroll(), place.get_sought());
    back->setEnabled(history.can_go_back());
    forward->setEnabled(history.can_go_forward());
}

void reference_page::go(std::optional<reference_place> (reference_history::*step)()) {
    history.keep_scroll(panel->scroll());
    if (const std::optional<reference_place> place = (history.*step)()) {
        show_place(*place);
    }
}

bool reference_page::knows(const shown_thing& thing) {
    return subject_of(thing).has_value();
}

void reference_page::open(const shown_thing& thing) {
    if (const std::optional<reference_subject> subject = subject_of(thing)) {
        open(*subject);
    }
}

void reference_page::open_link(const reference_subject& subject) {
    using user_data::reference_kind;
    constexpr std::array ON_MAPS{reference_kind::material, reference_kind::decoration, reference_kind::large_monster, reference_kind::small_monster};
    const bool seeks = subject.get_kind() == reference_kind::zone && shown && std::ranges::contains(ON_MAPS, shown->get_kind());
    open(subject, seeks ? std::vector{*shown} : std::vector<reference_subject>());
}

void reference_page::open(const reference_subject& subject) {
    open(subject, std::vector<reference_subject>());
}

void reference_page::open(const reference_subject& subject, const std::vector<reference_subject>& sought) {
    need_data();
    if (data == nullptr || !data->get_catalog().knows(subject)) {
        return;
    }
    history.keep_scroll(panel->scroll());
    history.visit(subject, sought);
    show_place(reference_place(subject, 0, sought));
}
