#include "checked_list.h"

#include <algorithm>
#include <utility>

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QScopedValueRollback>
#include <QSpinBox>
#include <QVBoxLayout>

#include "amount_box.h"

checked_list::checked_list(const QString& placeholder, QWidget* parent) : QWidget(parent) {
    filter = new QLineEdit(this);
    filter->setObjectName("filter");
    filter->setPlaceholderText(placeholder);
    filter->setClearButtonEnabled(true);
    // a long name beside the filter never squeezes it below a few words
    filter->setMinimumWidth(filter->fontMetrics().averageCharWidth() * 12);
    names = new QListWidget(this);
    names->setObjectName("names");
    names->setAlternatingRowColors(true);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    filter_line = new QHBoxLayout();
    filter_line->addWidget(filter, 1);
    layout->addLayout(filter_line);
    layout->addWidget(names, 1);
    connect(filter, &QLineEdit::textChanged, this, &checked_list::apply_filter);
    connect(names, &QListWidget::itemChanged, this, &checked_list::item_changed);
    // the rows are not user checkable, so that a click on the box does not toggle twice
    connect(names, &QListWidget::itemClicked, this, &checked_list::toggle);
    names->installEventFilter(this);
}

void checked_list::put_before_filter(QWidget* widget) {
    filter_line->insertWidget(0, widget);
    setTabOrder(widget, filter);
}

void checked_list::set_names(const std::vector<std::string>& all) {
    const QScopedValueRollback quiet(filling, true);
    names->clear();
    for (const std::string& name : all) {
        auto* item = new QListWidgetItem(QString::fromStdString(name), names);
        item->setFlags(Qt::ItemIsEnabled);
        item->setCheckState(Qt::Unchecked);
    }
    apply_filter();
}

void checked_list::set_icons(const std::function<QIcon(const std::string&)>& icon_of) {
    // a new icon also reports the row as changed, which is no new choice
    const QScopedValueRollback quiet(filling, true);
    for (int row = 0; row < names->count(); row++) {
        QListWidgetItem* item = names->item(row);
        item->setIcon(icon_of ? icon_of(item->text().toStdString()) : QIcon());
    }
}

void checked_list::set_things(const std::function<std::optional<shown_thing>(const std::string&)>& thing_of) {
    const QScopedValueRollback quiet(filling, true);
    for (int row = 0; row < names->count(); row++) {
        QListWidgetItem* item = names->item(row);
        const std::optional<shown_thing> thing = thing_of ? thing_of(item->text().toStdString()) : std::nullopt;
        item->setData(GEAR_ROLE, thing ? QVariant::fromValue(*thing) : QVariant());
    }
}

std::vector<std::string> checked_list::checked() const {
    std::vector<std::string> out;
    for (int row = 0; row < names->count(); row++) {
        if (names->item(row)->checkState() == Qt::Checked) {
            out.push_back(names->item(row)->text().toStdString());
        }
    }
    return out;
}

std::vector<std::string> checked_list::set_checked(const std::vector<std::string>& wanted) {
    const QScopedValueRollback quiet(filling, true);
    const std::set<std::string> wanted_names(wanted.begin(), wanted.end());
    std::set<std::string> found;
    for (int row = 0; row < names->count(); row++) {
        QListWidgetItem* item = names->item(row);
        const std::string name = item->text().toStdString();
        const Qt::CheckState state = wanted_names.contains(name) ? Qt::Checked : Qt::Unchecked;
        if (state == Qt::Checked) {
            found.insert(name);
        }
        if (item->checkState() != state) {
            item->setCheckState(state);
        }
    }
    std::vector<std::string> missing;
    for (const std::string& name : wanted) {
        if (!found.contains(name) && std::ranges::find(missing, name) == missing.end()) {
            missing.push_back(name);
        }
    }
    return missing;
}

void checked_list::set_counted(const int most) {
    const QScopedValueRollback quiet(filling, true);
    highest = most;
    // room for the box, so that no row changes its height when checked
    const int height = std::max(names->sizeHintForRow(0), QSpinBox().sizeHint().height());
    for (int row = 0; row < names->count(); row++) {
        QListWidgetItem* item = names->item(row);
        item->setSizeHint(QSize(0, height));
        show_count(item);
    }
}

int checked_list::count_of(const std::string& name) const {
    for (QListWidgetItem* item : names->findItems(QString::fromStdString(name), Qt::MatchExactly)) {
        if (const QWidget* over = names->itemWidget(item); over != nullptr) {
            return over->findChild<QSpinBox*>()->value();
        }
    }
    return 1;
}

void checked_list::show_count(QListWidgetItem* item) {
    const bool wanted = highest > 0 && item->checkState() == Qt::Checked;
    if (wanted == (names->itemWidget(item) != nullptr)) {
        return;
    }
    if (!wanted) {
        names->removeItemWidget(item);
        return;
    }
    // the rest of the row stays free for a click
    auto* over = new QWidget();
    auto* layout = new QHBoxLayout(over);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* count = new amount_box(over);
    count->setRange(1, highest);
    layout->addWidget(count, 0, Qt::AlignRight | Qt::AlignVCenter);
    names->setItemWidget(item, over);
}

void checked_list::set_blocked(const std::set<std::string>& blocked) {
    // new flags also report the row as changed, which is no new choice
    const QScopedValueRollback quiet(filling, true);
    for (int row = 0; row < names->count(); row++) {
        QListWidgetItem* item = names->item(row);
        const Qt::ItemFlags flags = blocked.contains(item->text().toStdString()) ? Qt::NoItemFlags : Qt::ItemIsEnabled;
        if (item->flags() != flags) {
            item->setFlags(flags);
        }
    }
}

void checked_list::narrow_to(std::optional<std::set<std::string>> shown) {
    narrowed = std::move(shown);
    apply_filter();
}

void checked_list::focus_filter() {
    filter->setFocus(Qt::OtherFocusReason);
    filter->selectAll();
}

void checked_list::toggle(QListWidgetItem* item) {
    if (item != nullptr && (item->flags() & Qt::ItemIsEnabled)) {
        item->setCheckState(item->checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
    }
}

bool checked_list::eventFilter(QObject* watched, QEvent* event) {
    if (watched == names && event->type() == QEvent::KeyPress) {
        const int key = static_cast<const QKeyEvent*>(event)->key();
        if (key == Qt::Key_Space || key == Qt::Key_Select) {
            // the current row may be hidden by the filter
            if (QListWidgetItem* current = names->currentItem(); current != nullptr && !current->isHidden()) {
                toggle(current);
            }
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void checked_list::apply_filter() {
    const QString text = filter->text();
    for (int row = 0; row < names->count(); row++) {
        QListWidgetItem* item = names->item(row);
        const bool in_group = !narrowed.has_value() || narrowed->contains(item->text().toStdString());
        item->setHidden(!in_group || (!text.isEmpty() && !item->text().contains(text, Qt::CaseInsensitive)));
    }
}

void checked_list::item_changed(QListWidgetItem* item) {
    if (highest > 0) {
        show_count(item);
    }
    if (filling) {
        return;
    }
    Q_EMIT toggled(item->text().toStdString(), item->checkState() == Qt::Checked);
}
