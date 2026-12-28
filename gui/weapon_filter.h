//
// The rows of the weapon table that match the search box, the element, the rank and Owned only
//

#ifndef SETSMITH_WEAPON_FILTER_H
#define SETSMITH_WEAPON_FILTER_H

#include <optional>

#include <QSortFilterProxyModel>
#include <QString>

#include "damage/hunt_rank.h"
#include "search_session/weapon_attribute.h"

class weapon_table_model;

class weapon_filter : public QSortFilterProxyModel {
    Q_OBJECT

private:
    const weapon_table_model* table;
    QString name;
    std::optional<user_data::weapon_attribute> attribute;
    std::optional<user_data::hunt_rank> rank;
    bool only_owned = false;

protected:
    [[nodiscard]] bool filterAcceptsRow(int row, const QModelIndex& parent) const override;
    // the kinds of hunters stay on top, equal values stand by name in both directions
    [[nodiscard]] bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

public:
    weapon_filter(weapon_table_model* table, QObject* parent);

    void set_name(const QString& text);
    // nothing: any element and none
    void set_attribute(std::optional<user_data::weapon_attribute> wanted);
    // nothing: any rank
    void set_rank(std::optional<user_data::hunt_rank> wanted);
    void set_only_owned(bool only);
};

#endif //SETSMITH_WEAPON_FILTER_H
