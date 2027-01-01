//
// A monster in the reference: what it is weak to, its health and parts, what it gives and the quests it is in
//

#ifndef SETSMITH_CREATURE_DETAILS_H
#define SETSMITH_CREATURE_DETAILS_H

#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "column_pair.h"
#include "mapped_details.h"
#include "table_cell.h"

class creature_details : public mapped_details {
    Q_OBJECT

private:
    int id;
    const user_data::creature_page& creature; // of the data, which lives as long
    std::optional<column_pair> numbers; // the parts beside health and status
    std::vector<column_pair> gains; // the carves of a rank beside its rewards

    void add_weakness();
    void add_parts();
    void add_breaks();
    void add_healths();
    void add_statuses();
    void add_gains(user_data::rank_filter filter);
    void add_gain(QVBoxLayout* to, const std::vector<const user_data::creature_gain*>& of_column);
    void add_zones(user_data::rank_filter filter);
    // where the monster begins behind the colour the route has on the map, without one until it is drawn
    [[nodiscard]] table_cell route_cell(const user_data::zone_page& zone, const user_data::zone_route& route, std::size_t number, const std::set<int>& starts) const;
    void add_quests(user_data::rank_filter filter);

public:
    creature_details(std::shared_ptr<const reference_data> data, int creature, user_data::rank_filter filter, QWidget* parent, const zone_view& view = {});

    void fit(int width) override;
};

#endif //SETSMITH_CREATURE_DETAILS_H
