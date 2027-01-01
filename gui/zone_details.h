//
// A zone in the reference: its map, its monsters, what can be gathered and its quests
//

#ifndef SETSMITH_ZONE_DETAILS_H
#define SETSMITH_ZONE_DETAILS_H

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "column_pair.h"
#include "map_mark.h"
#include "mapped_details.h"
#include "zone_places.h"
#include "zone_view.h"

class QCheckBox;
class QLineEdit;
class QModelIndex;
class QStandardItemModel;
class QToolButton;

class zone_details : public mapped_details {
    Q_OBJECT

private:
    int zone_id;
    const user_data::zone_page& zone; // of the data, which lives as long
    user_data::rank_filter filter;
    std::vector<user_data::reference_subject> sought; // the items and the monsters, in the order they were chosen
    zone_places places;
    const std::vector<user_data::guide_rank>& ranks; // of the places
    std::set<user_data::reference_subject> findable; // what has a place on the map
    QLineEdit* find = nullptr;
    std::optional<column_pair> top; // the map beside the monsters
    std::optional<column_pair> veggie_elder; // his trades beside his gifts
    bool leaving = false; // for other sought things
    bool typed = false; // the last one came from the field
    QVBoxLayout* point_place = nullptr; // under the map
    QWidget* point_told = nullptr;
    QLabel* gathering_heading = nullptr;
    QToolButton* all_areas = nullptr;
    QCheckBox* by_area = nullptr;
    QVBoxLayout* gathering_place = nullptr;
    link_table* gathering = nullptr;

    void add_sought_head();
    // what he takes for them
    void add_sought_trades();
    // how the sought large monsters go through the zone
    [[nodiscard]] std::vector<shown_route> sought_routes() const;
    void add_map(zone_view view);
    void add_finder(const std::map<QString, user_data::reference_subject>& names);
    // everything with a place on the map can be looked for
    [[nodiscard]] std::map<QString, user_data::reference_subject> names_to_find(const std::vector<map_mark>& all) const;
    // one more
    void seek(const QModelIndex& index);
    // one more or one less
    void toggle_sought(const user_data::reference_subject& subject);
    void change_sought(std::vector<user_data::reference_subject> wanted);
    // with a sign after everything that can be looked for
    [[nodiscard]] link_table* finding_table(int columns);
    void add_creatures(bool large);
    void add_gathering_part();
    void fill_gathering(std::optional<int> area);
    void add_other_quests();
    void add_quest_head(link_table* table);
    void add_quests();
    void add_veggie_elder();
    void tell_point(int point_id);

public:
    zone_details(std::shared_ptr<const reference_data> data, int zone, user_data::rank_filter filter, const zone_view& view, const std::vector<user_data::reference_subject>& sought, QWidget* parent);

    // whether a name was just chosen in the field
    [[nodiscard]] bool is_finding() const {
        return typed;
    }

    void go_on_finding();

    void fit(int width) override;

Q_SIGNALS:
    void sought_changed(const std::vector<user_data::reference_subject>& subjects);
    // the panel moves to it
    void part_wanted(QWidget* part);
};

#endif //SETSMITH_ZONE_DETAILS_H
