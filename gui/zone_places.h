//
// What of a zone has a place on its map, for the ranks that are shown
//

#ifndef SETSMITH_ZONE_PLACES_H
#define SETSMITH_ZONE_PLACES_H

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
    // carved or as a reward, in the rank it stands there
    [[nodiscard]] bool gives(const user_data::zone_creature& one, int item) const;

public:
    zone_places(std::shared_ptr<const reference_data> data, int zone_id, std::vector<user_data::guide_rank> shown, std::vector<user_data::reference_subject> sought);

    [[nodiscard]] static std::vector<user_data::guide_rank> ranks_of(user_data::rank_filter filter);
    // a hunter keeps nothing of a treasure hunt and of the training, they count only for what is nowhere else
    [[nodiscard]] static std::vector<user_data::guide_rank> ranks_of_item(const user_data::reference_book& book, int item, user_data::rank_filter filter);

    // some monsters come from outside of the picture
    [[nodiscard]] static bool is_on_picture(const user_data::zone_page& zone, const user_data::zone_creature& one);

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
    // the items of the monsters on the map, in the ranks they stand there
    [[nodiscard]] std::set<int> given_by_monsters() const;
    // whether a point or a monster on the map gives the item
    [[nodiscard]] bool has(int item) const;
    // when the monster stands there and, for an item, gives it; empty for every other mark. The first quests of the guild are of the low rank.
    [[nodiscard]] std::vector<user_data::guide_rank> ranks_at(const map_mark& mark, const user_data::reference_subject& subject) const;
    // whether the point or the monster gives it, the elder has it or the monster is there
    [[nodiscard]] bool is_at(const map_mark& mark, const user_data::reference_subject& subject) const;
    // the places of these things in the list, by the areas as they are numbered
    [[nodiscard]] std::vector<std::size_t> places_of(const std::vector<map_mark>& all, const std::vector<user_data::reference_subject>& things) const;
};

#endif //SETSMITH_ZONE_PLACES_H
