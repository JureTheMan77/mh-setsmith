//
// The cells of the weapon table: coloured parts with icons and the sharpness bar
//

#ifndef SETSMITH_WEAPON_DELEGATE_H
#define SETSMITH_WEAPON_DELEGATE_H

#include <QStyledItemDelegate>

class weapon_filter;
class weapon_table_model;

class weapon_delegate : public QStyledItemDelegate {
    Q_OBJECT

private:
    const weapon_table_model* table;
    const weapon_filter* filter;

public:
    weapon_delegate(const weapon_table_model* table, const weapon_filter* filter, QObject* parent);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

#endif //SETSMITH_WEAPON_DELEGATE_H
