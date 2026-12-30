#include "owned_list_view.h"

#include <algorithm>
#include <utility>

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QKeyEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "empty_state.h"
#include "game_icons.h"
#include "owned_add_dialog.h"
#include "owned_delegate.h"
#include "owned_model.h"

owned_list_view::owned_list_view(const owned_kind kind, QWidget* parent) : QWidget(parent), kind(kind) {
    items = new owned_model(kind, this);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 6, 0, 0);
    auto* bar = new QHBoxLayout();
    find = new QLineEdit(this);
    find->setObjectName("owned_find");
    find->setPlaceholderText(qtTrId("owned.find"));
    find->setClearButtonEnabled(true);
    bar->addWidget(find, 1);
    sort = new QComboBox(this);
    sort->setObjectName("owned_sort");
    for (const auto& [text, order] : owned_model::orders(kind)) {
        sort->addItem(text, std::to_underlying(order));
    }
    bar->addWidget(sort);
    only_owned = new QCheckBox(qtTrId("owned.only-owned"), this);
    only_owned->setObjectName("owned_only");
    const bool addable = kind == owned_kind::armor || kind == owned_kind::weapon;
    only_owned->setChecked(addable);
    bar->addWidget(only_owned);
    if (addable) {
        add = new QPushButton(qtTrId("owned.add"), this);
        add->setObjectName("owned_add");
        add->setIcon(QIcon::fromTheme("list-add"));
        bar->addWidget(add);
        connect(add, &QPushButton::clicked, this, &owned_list_view::open_add);
    }
    layout->addLayout(bar);

    // the list is as high as its columns, the area around it scrolls
    pages = new QStackedWidget(this);
    scroll = new QScrollArea(pages);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setBackgroundRole(QPalette::Base);
    list = new QListView();
    list->setObjectName("owned_items");
    list->setModel(items);
    delegate = new owned_delegate(scroll->viewport(), list);
    list->setItemDelegate(delegate);
    list->setFlow(QListView::TopToBottom);
    list->setWrapping(true);
    list->setResizeMode(QListView::Adjust);
    list->setUniformItemSizes(true);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setFrameShape(QFrame::NoFrame);
    list->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    scroll->setWidget(list);
    pages->addWidget(scroll);
    empty = new empty_state(pages);
    empty->setObjectName("owned_empty");
    pages->addWidget(empty);
    layout->addWidget(pages, 1);
    scroll->viewport()->installEventFilter(this);
    list->installEventFilter(this);

    connect(empty, &empty_state::action_clicked, this, &owned_list_view::open_add);
    connect(find, &QLineEdit::textChanged, this, &owned_list_view::refilter);
    connect(sort, &QComboBox::currentIndexChanged, this, &owned_list_view::refilter);
    connect(only_owned, &QCheckBox::toggled, this, &owned_list_view::refilter);
    connect(items, &owned_model::modelReset, this, &owned_list_view::lay_out);
    connect(items, &owned_model::modelReset, this, &owned_list_view::show_empty);
    // the keys move the current row, the area follows it
    connect(list->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& current) {
        const QRect place = list->visualRect(current);
        scroll->ensureVisible(place.center().x(), place.center().y(), 0, place.height());
    });
    refilter();
}

void owned_list_view::refilter() {
    items->set_filter(find->text(), static_cast<owned_model::order>(sort->currentData().toInt()), only_owned->isChecked());
}

void owned_list_view::lay_out() {
    const int width = scroll->viewport()->width();
    const QSize item = owned_delegate::item_size(list->fontMetrics());
    const int columns = std::max(1, width / item.width());
    const int rows = std::max(1, (items->rowCount() + columns - 1) / columns);
    column_rows = rows;
    const int column_width = std::max(item.width(), width / columns);
    delegate->set_column_width(column_width);
    list->setGridSize(QSize(column_width, item.height()));
    // half a row more, so that rounding never makes room for one more row and so one more column
    list->setFixedHeight(rows * item.height() + item.height() / 2);
}

void owned_list_view::show_empty() {
    if (!only_owned->isChecked() || items->owned_count() > 0 || items->item_count() == 0) {
        pages->setCurrentWidget(scroll);
        return;
    }
    icon_drawer icon;
    const std::shared_ptr<const game_icons>& icons = items->get_icons();
    if (icons != nullptr && icons->has_icons()) {
        switch (kind) {
            case owned_kind::material: icon = std::bind_front(&game_icons::material, icons); break;
            case owned_kind::decoration: icon = std::bind_front(&game_icons::decoration, icons); break;
            case owned_kind::armor: icon = std::bind_front(&game_icons::piece, icons, data_structures::armor_piece_type::HELMET); break;
            case owned_kind::weapon: icon = std::bind_front(&game_icons::weapon, icons, data_structures::weapon_class::great_sword); break;
        }
    }
    switch (kind) {
        case owned_kind::armor: empty->show_state(icon, qtTrId("owned.nothing"), qtTrId("owned.nothing-hint-piece"), qtTrId("owned.add")); break;
        case owned_kind::weapon: empty->show_state(icon, qtTrId("owned.nothing"), qtTrId("owned.nothing-hint-weapon"), qtTrId("owned.add")); break;
        default: empty->show_state(icon, qtTrId("owned.nothing"), qtTrId("owned.nothing-hint-item")); break;
    }
    pages->setCurrentWidget(empty);
}

void owned_list_view::open_add() {
    auto* dialog = new owned_add_dialog(kind, items->missing(), this);
    dialog->setObjectName("owned_add_dialog");
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
        const QModelIndex first = items->add_owned(dialog->chosen());
        if (first.isValid()) {
            list->setCurrentIndex(first);
        }
    });
    dialog->open();
}

bool owned_list_view::eventFilter(QObject* watched, QEvent* event) {
    if (watched == scroll->viewport() && event->type() == QEvent::Resize) {
        lay_out();
    }
    // the list is as high as its columns, its own Page Down would jump to the end of the column
    if (watched == list && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        const QModelIndex current = list->currentIndex();
        if ((key == Qt::Key_PageDown || key == Qt::Key_PageUp) && current.isValid()) {
            const int step = std::max(1, scroll->viewport()->height() / owned_delegate::item_size(list->fontMetrics()).height() - 1);
            const int top = current.row() / column_rows * column_rows;
            const int bottom = std::min(top + column_rows, items->rowCount()) - 1;
            const int row = std::clamp(current.row() + (key == Qt::Key_PageDown ? step : -step), top, bottom);
            list->setCurrentIndex(items->index(row, 0));
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}
