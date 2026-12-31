//
// What of a zone has a place on its map, for the ranks that are shown
//

#ifndef SETSMITH_ZONE_PLACES_H
#define SETSMITH_ZONE_PLACES_H

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include <QRectF>

#include "map_mark.h"
#include "reference/rank_filter.h"
#include "reference/reference_subject.h"
#include "reference/zone_page.h"
#include "reference_data.h"
#include "shown_sheet.h"

class zone_places {
private:
    std::shared_ptr<const reference_data> data;
    int zone_id;
    const user_data::zone_page* zone; // of the data
    std::vector<user_data::guide_rank> shown;
    std::vector<user_data::guide_rank> ranks; // the shown ones that have something to gather
    std::vector<user_data::reference_subject> sought; // stand out in what a point tells

    // what the point gives in every rank, those with the same list together
    [[nodiscard]] shown_sheet sheet_of(const user_data::gather_point& point, int tool) const;

public:
    zone_places(std::shared_ptr<const reference_data> data, int zone_id, std::vector<user_data::guide_rank> shown, std::vector<user_data::reference_subject> sought);

    [[nodiscard]] static std::vector<user_data::guide_rank> ranks_of(user_data::rank_filter filter);

    [[nodiscard]] const user_data::zone_page& get_zone() const {
        return *zone;
    }

    [[nodiscard]] const std::vector<user_data::guide_rank>& get_ranks() const {
        return ranks;
    }

    [[nodiscard]] std::vector<const user_data::zone_creature*> creatures(bool large) const;
    [[nodiscard]] std::vector<map_mark> marks() const;
    // what the secret area takes of the picture, empty for a zone without one
    [[nodiscard]] QRectF secret_place() const;

    // nothing for a monster
    [[nodiscard]] static std::optional<int> item_of(const user_data::reference_subject& subject);
    // what the elder takes for the item and how often he gives it then, 0 for a gift without a trade
    [[nodiscard]] std::map<int, int> trades_for(int item) const;
    // whether the point gives it, the elder has it or the monster is there
    [[nodiscard]] bool is_at(const map_mark& mark, const user_data::reference_subject& subject) const;
    // the places of these things in the list, by the areas as they are numbered
    [[nodiscard]] std::vector<std::size_t> places_of(const std::vector<map_mark>& all, const std::vector<user_data::reference_subject>& things) const;
};

#endif //SETSMITH_ZONE_PLACES_H
