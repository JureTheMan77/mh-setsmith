//
// A zone in the reference: its map, its monsters, what can be gathered and its quests
//

#ifndef SETSMITH_ZONE_DETAILS_H
#define SETSMITH_ZONE_DETAILS_H

#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "column_pair.h"
#include "map_mark.h"
#include "thing_details.h"

class QToolButton;
class zone_map;

class zone_details : public thing_details {
    Q_OBJECT

private:
    int zone_id;
    const user_data::zone_page& zone; // of the data, which lives as long
    user_data::rank_filter filter;
    std::vector<user_data::guide_rank> ranks; // the shown ones that have something to gather
    std::optional<column_pair> top; // the map beside the monsters
    std::optional<column_pair> veggie_elder; // his trades beside his gifts
    zone_map* map = nullptr;
    QVBoxLayout* point_place = nullptr; // under the map
    QWidget* point_told = nullptr;
    QLabel* gathering_heading = nullptr;
    QToolButton* all_areas = nullptr;
    QVBoxLayout* gathering_place = nullptr;
    link_table* gathering = nullptr;

    [[nodiscard]] std::vector<map_mark> marks() const;
    // what the secret area takes of the picture, empty for a zone without one
    [[nodiscard]] QRectF secret_place() const;
    [[nodiscard]] std::vector<const user_data::zone_creature*> shown_creatures(bool large) const;
    void add_map(const std::set<map_layer>& layers);
    void add_creatures(bool large);
    void add_gathering_part();
    void fill_gathering(std::optional<int> area);
    void add_other_quests();
    void add_quests();
    void add_veggie_elder();
    void tell_point(int point_id);

public:
    zone_details(std::shared_ptr<const reference_data> data, int zone, user_data::rank_filter filter, const std::set<map_layer>& layers, QWidget* parent);

    void fit(int width) override;

Q_SIGNALS:
    void layer_switched(map_layer layer, bool shown);
    // the panel moves to it
    void part_wanted(QWidget* part);
};

#endif //SETSMITH_ZONE_DETAILS_H
