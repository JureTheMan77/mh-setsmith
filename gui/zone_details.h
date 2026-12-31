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
#include "thing_details.h"
#include "zone_view.h"

class QLineEdit;
class QModelIndex;
class QStandardItemModel;
class QToolButton;
class zone_map;

class zone_details : public thing_details {
    Q_OBJECT

private:
    int zone_id;
    const user_data::zone_page& zone; // of the data, which lives as long
    user_data::rank_filter filter;
    std::vector<user_data::guide_rank> ranks; // the shown ones that have something to gather
    std::vector<user_data::reference_subject> sought; // the items and the monsters, in the order they were chosen
    std::set<user_data::reference_subject> findable; // what has a place on the map
    QLineEdit* find = nullptr;
    std::optional<column_pair> top; // the map beside the monsters
    std::optional<column_pair> veggie_elder; // his trades beside his gifts
    zone_map* map = nullptr;
    int width = 0; // of the panel
    bool leaving = false; // for other sought things
    bool typed = false; // the last one came from the field
    QVBoxLayout* point_place = nullptr; // under the map
    QWidget* point_told = nullptr;
    QLabel* gathering_heading = nullptr;
    QToolButton* all_areas = nullptr;
    QVBoxLayout* gathering_place = nullptr;
    link_table* gathering = nullptr;

    [[nodiscard]] std::vector<map_mark> marks() const;
    // nothing for a monster
    [[nodiscard]] static std::optional<int> item_of(const user_data::reference_subject& subject);
    // whether the point gives it, the elder has it or the monster is there
    [[nodiscard]] bool is_at(const map_mark& mark, const user_data::reference_subject& subject) const;
    // what the point gives in every rank, those with the same list together
    [[nodiscard]] shown_sheet sheet_of(const user_data::gather_point& point, int tool) const;
    // what he takes for the item and how often he gives it then, 0 for a gift without a trade
    [[nodiscard]] std::map<int, int> trades_for(int item) const;
    // the places of the sought ones in the list, by the areas as they are numbered
    [[nodiscard]] std::vector<std::size_t> sought_of(const std::vector<map_mark>& all) const;
    void add_sought_head();
    // the numbers on the map with their areas and chances
    void add_sought_table(const std::vector<map_mark>& found);
    // what he takes for them
    void add_sought_trades();
    // how the sought large monsters go through the zone
    [[nodiscard]] std::vector<shown_route> sought_routes() const;
    // what the secret area takes of the picture, empty for a zone without one
    [[nodiscard]] QRectF secret_place() const;
    [[nodiscard]] std::vector<const user_data::zone_creature*> shown_creatures(bool large) const;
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

    void fit(int new_width) override;

Q_SIGNALS:
    void layer_switched(map_layer layer, bool shown);
    void zoom_chosen(int zoom);
    void sought_changed(const std::vector<user_data::reference_subject>& subjects);
    // the panel moves to it
    void part_wanted(QWidget* part);
};

#endif //SETSMITH_ZONE_DETAILS_H
