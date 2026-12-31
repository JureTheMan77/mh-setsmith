//
// A place of a zone where a hunter gathers and what it gives in each rank.
//

#ifndef MHFU_APP_GATHER_POINT_H
#define MHFU_APP_GATHER_POINT_H

#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "chance_row.h"
#include "gather_way.h"
#include "guide_rank.h"
#include "picture_spot.h"

namespace user_data {
    class gather_point {
    private:
        //// these fields cannot be changed
        int id;
        int area;
        gather_way way;
        std::optional<picture_spot> spot;
        std::map<guide_rank, std::vector<chance_row>> lists;
        ////

    public:
        gather_point(const int id, const int area, const gather_way way, const std::optional<picture_spot>& spot, std::map<guide_rank, std::vector<chance_row>> lists)
            : id(id), area(area), way(way), spot(spot), lists(std::move(lists)) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        // as the game counts them, zone_page::label_of has the number on the picture
        [[nodiscard]] int get_area() const {
            return area;
        }

        [[nodiscard]] gather_way get_way() const {
            return way;
        }

        // nothing where the picture does not show the area
        [[nodiscard]] const std::optional<picture_spot>& get_spot() const {
            return spot;
        }

        // in most quests of the rank, a rank without the point is not here; less than 100 percent when it sometimes gives nothing
        [[nodiscard]] const std::map<guide_rank, std::vector<chance_row>>& get_lists() const {
            return lists;
        }
    };
} // user_data

#endif //MHFU_APP_GATHER_POINT_H
