#include "owned_delegate.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QPainter>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

#include "bowgun_attachment_boxes.h"
#include "bowgun_panel.h"
#include "owned_kind.h"
#include "owned_model.h"
#include "data_structures/bowgun_attachment.h"
#include "data_structures/weapon_class.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int PADDING = 6;

    QString box_name(const data_structures::bowgun_attachment attachment) {
        return u"owned_attachment_%1"_s.arg(std::to_underlying(attachment));
    }

    QColor blend(const QColor& from, const QColor& to, const qreal part) {
        return QColor::fromRgbF(static_cast<float>(from.redF() + (to.redF() - from.redF()) * part), static_cast<float>(from.greenF() + (to.greenF() - from.greenF()) * part),
                                static_cast<float>(from.blueF() + (to.blueF() - from.blueF()) * part));
    }

    owned_kind kind_of(const QModelIndex& index) {
        return static_cast<owned_kind>(index.data(owned_model::kind_role).toInt());
    }
}

owned_delegate::owned_delegate(QWidget* panel_area, QObject* parent) : QStyledItemDelegate(parent), panel_area(panel_area) {
}

QSize owned_delegate::item_size(const QFontMetrics& metrics) {
    return {metrics.horizontalAdvance(QString(26, QChar('n'))) + 90, std::max(22, metrics.height() + 8)};
}

void owned_delegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    QStyleOptionViewItem item = option;
    initStyleOption(&item, index);
    const QWidget* widget = option.widget;
    QStyle* style = widget != nullptr ? widget->style() : QApplication::style();
    const QString value = index.data(owned_model::value_role).toString();
    const bool owned = index.data(owned_model::owned_role).toBool();
    const bool selected = (item.state & QStyle::State_Selected) != 0;
    if (!owned) {
        item.palette.setColor(QPalette::Text, item.palette.color(QPalette::Disabled, QPalette::Text));
    }
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &item, painter, widget);
    const int value_width = value.isEmpty() ? 0 : item.fontMetrics.horizontalAdvance(value) + 2 * PADDING;
    QStyleOptionViewItem name_part = item;
    name_part.rect.setRight(item.rect.right() - value_width);
    QStyledItemDelegate::paint(painter, name_part, index);
    painter->save();
    // a quiet line under each row
    painter->setPen(blend(item.palette.color(QPalette::Base), item.palette.color(QPalette::Text), 0.12));
    painter->drawLine(item.rect.bottomLeft(), item.rect.bottomRight());
    painter->setPen(item.palette.color(selected ? QPalette::HighlightedText : QPalette::Text));
    painter->setFont(item.font);
    painter->drawText(item.rect.adjusted(0, 0, -PADDING, 0), Qt::AlignRight | Qt::AlignVCenter, value);
    painter->restore();
}

void owned_delegate::set_column_width(const int width) {
    column_width = width;
}

QSize owned_delegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const {
    const QSize size = item_size(option.fontMetrics);
    return {column_width > 0 ? column_width : size.width(), size.height()};
}

QWidget* owned_delegate::createEditor(QWidget* parent, const QStyleOptionViewItem&, const QModelIndex& index) const {
    // every change is written at once, also when the player then leaves the editor for another field
    auto* self = const_cast<owned_delegate*>(this);
    QWidget* editor = nullptr;
    QBoxLayout* layout = nullptr;
    if (kind_of(index) == owned_kind::weapon) {
        auto* panel = new bowgun_panel(panel_area);
        connect(panel, &bowgun_panel::left, self, [self, panel] { Q_EMIT self->closeEditor(panel); });
        editor = panel;
        layout = new QVBoxLayout(editor);
    }
    else {
        editor = new QWidget(parent);
        editor->setAutoFillBackground(true);
        layout = new QHBoxLayout(editor);
        layout->setContentsMargins(2, 0, 2, 0);
        layout->setSpacing(6);
    }
    editor->setObjectName("owned_editor");
    const auto add_count = [&](const char* name, const int low, const int high, const QString& prefix) {
        auto* box = new QSpinBox(editor);
        box->setObjectName(name);
        box->setRange(low, high);
        box->setPrefix(prefix);
        layout->addWidget(box);
        return box;
    };
    // the box of the row says whether the hunter owns a piece or weapon
    switch (kind_of(index)) {
        case owned_kind::material:
            editor->setFocusProxy(add_count("owned_count", 0, HIGHEST_COUNT, QString()));
            break;
        case owned_kind::decoration:
            editor->setFocusProxy(add_count("owned_count", 0, HIGHEST_COUNT, qtTrId("owned.box") + u' '));
            (void) add_count("owned_attached", 0, HIGHEST_COUNT, qtTrId("owned.gear") + u' ');
            break;
        case owned_kind::armor:
            editor->setFocusProxy(add_count("owned_level", 1, index.data(owned_model::highest_level_role).toInt() + 1, qtTrId("owned.level-of").arg(QString())));
            break;
        case owned_kind::weapon: {
            // the model lets only a bowgun be edited
            const QVariant weapon_class = index.data(owned_model::weapon_class_role);
            if (!weapon_class.isValid()) {
                break;
            }
            editor->setFocusProxy(add_count("owned_stage", 1, data_structures::bowgun_state::highest_stage + 1, qtTrId("stat.mod").arg(QString())));
            std::vector<QCheckBox*> boxes;
            for (const auto& [text, attachment] : bowgun_attachment_boxes(static_cast<data_structures::weapon_class>(weapon_class.toInt()))) {
                auto* box = new QCheckBox(text, editor);
                box->setObjectName(box_name(attachment));
                layout->addWidget(box);
                boxes.push_back(box);
            }
            // the game takes one off when the other goes on
            connect(boxes[0], &QCheckBox::toggled, boxes[1], [other = boxes[1]](const bool on) { other->setChecked(other->isChecked() && !on); });
            connect(boxes[1], &QCheckBox::toggled, boxes[0], [other = boxes[0]](const bool on) { other->setChecked(other->isChecked() && !on); });
            break;
        }
    }
    for (const QSpinBox* box : editor->findChildren<QSpinBox*>(Qt::FindDirectChildrenOnly)) {
        connect(box, &QSpinBox::valueChanged, self, [self, editor] { Q_EMIT self->commitData(editor); });
    }
    for (const QCheckBox* box : editor->findChildren<QCheckBox*>(Qt::FindDirectChildrenOnly)) {
        connect(box, &QCheckBox::toggled, self, [self, editor] { Q_EMIT self->commitData(editor); });
    }
    return editor;
}

void owned_delegate::setEditorData(QWidget* editor, const QModelIndex& index) const {
    // filling is no change of the player
    std::vector<std::unique_ptr<QSignalBlocker>> quiet;
    for (QWidget* field : editor->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        quiet.push_back(std::make_unique<QSignalBlocker>(field));
    }
    const auto set_count = [&](const char* name, const int value) {
        if (auto* box = editor->findChild<QSpinBox*>(name); box != nullptr) {
            box->setValue(value);
        }
    };
    set_count("owned_count", index.data(owned_model::count_role).toInt());
    set_count("owned_attached", index.data(owned_model::attached_role).toInt());
    set_count("owned_level", index.data(owned_model::level_role).toInt() + 1);
    set_count("owned_stage", index.data(owned_model::stage_role).toInt() + 1);
    const int bits = index.data(owned_model::attachments_role).toInt();
    for (QCheckBox* box : editor->findChildren<QCheckBox*>(Qt::FindDirectChildrenOnly)) {
        if (box->objectName().startsWith("owned_attachment_")) {
            box->setChecked((bits & 1 << box->objectName().mid(17).toInt()) != 0);
        }
    }
}

void owned_delegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const {
    // every field is read first, each setData fills the open editor again from the model
    const auto value_of = [&](const char* name, const int shift) -> std::optional<int> {
        const auto* box = editor->findChild<QSpinBox*>(name);
        return box != nullptr ? std::optional<int>(box->value() - shift) : std::nullopt;
    };
    const std::vector<std::pair<int, std::optional<int>>> values = {{owned_model::count_role, value_of("owned_count", 0)},
                                                                    {owned_model::attached_role, value_of("owned_attached", 0)},
                                                                    {owned_model::level_role, value_of("owned_level", 1)},
                                                                    {owned_model::stage_role, value_of("owned_stage", 1)}};
    int bits = 0;
    for (const QCheckBox* box : editor->findChildren<QCheckBox*>(Qt::FindDirectChildrenOnly)) {
        if (box->objectName().startsWith("owned_attachment_") && box->isChecked()) {
            bits |= 1 << box->objectName().mid(17).toInt();
        }
    }
    // a level, stage or attachment is of an owned piece or bowgun, so a change makes it owned
    const bool changed = bits != index.data(owned_model::attachments_role).toInt()
        || std::ranges::any_of(values, [&index](const auto& entry) { return entry.second.has_value() && *entry.second != index.data(entry.first).toInt(); });
    const owned_kind kind = kind_of(index);
    if (changed && (kind == owned_kind::armor || kind == owned_kind::weapon) && !index.data(owned_model::owned_role).toBool()) {
        (void) model->setData(index, Qt::Checked, Qt::CheckStateRole);
    }
    for (const auto& [role, value] : values) {
        // a bowgun without its box keeps no state
        if (value.has_value() && index.data(role).isValid() && *value != index.data(role).toInt()) {
            (void) model->setData(index, *value, role);
        }
    }
    if (index.data(owned_model::attachments_role).isValid() && bits != index.data(owned_model::attachments_role).toInt()) {
        (void) model->setData(index, bits, owned_model::attachments_role);
    }
}

void owned_delegate::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const {
    if (auto* panel = qobject_cast<bowgun_panel*>(editor); panel != nullptr) {
        const auto* list = qobject_cast<const QAbstractItemView*>(option.widget);
        panel->place_beside({list->viewport()->mapTo(panel_area, option.rect.topLeft()), option.rect.size()});
        return;
    }
    const QSize hint = editor->sizeHint();
    const int height = std::max(hint.height(), option.rect.height());
    // over the value on the right, a wider editor grows to the left
    QRect place(option.rect.right() + 1 - hint.width(), option.rect.center().y() - height / 2, hint.width(), height);
    const QRect bounds = editor->parentWidget()->rect();
    place.moveRight(std::min(place.right(), bounds.right()));
    place.moveLeft(std::max(place.left(), bounds.left()));
    place.moveBottom(std::min(place.bottom(), bounds.bottom()));
    place.moveTop(std::max(place.top(), bounds.top()));
    editor->setGeometry(place);
}
