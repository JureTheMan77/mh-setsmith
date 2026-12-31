//
// What the reference knows of a zone.
//

#ifndef MHFU_APP_ZONE_PAGE_H
#define MHFU_APP_ZONE_PAGE_H

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gather_change.h"
#include "gather_point.h"
#include "gather_share.h"
#include "guide_rank.h"
#include "zone_creature.h"
#include "game_picture.h"

namespace user_data {
    class zone_page {
    private:
        //// these fields cannot be changed
        std::string name;
        game_picture picture;
        std::string card_sign;
        std::map<int, std::optional<int>> labels; // by area
        std::vector<gather_point> points;
        std::vector<zone_creature> creatures;
        std::vector<int> quests;
        ////

        [[nodiscard]] std::vector<gather_share> in_order(std::vector<gather_share> shares) const;

    public:
        zone_page(std::string name, game_picture picture, std::string card_sign, std::map<int, std::optional<int>> labels, std::vector<gather_point> points, std::vector<zone_creature> creatures, std::vector<int> quests);

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const game_picture& get_picture() const {
            return picture;
        }

        // reference_book::card_picture
        [[nodiscard]] const std::string& get_card_sign() const {
            return card_sign;
        }

        // the number on the picture, 0 for the camp, nothing for the secret area
        [[nodiscard]] std::optional<int> label_of(int area) const;

        [[nodiscard]] const std::vector<gather_point>& get_points() const {
            return points;
        }

        // out_of_range for a point of another zone
        [[nodiscard]] const gather_point& point(int id) const;

        // every monster once for a rank and an area
        [[nodiscard]] const std::vector<zone_creature>& get_creatures() const {
            return creatures;
        }

        // by section and stars
        [[nodiscard]] const std::vector<int>& get_quests() const {
            return quests;
        }

        // what the areas give in a rank, by the numbers on the picture and then by way, the secret one last
        [[nodiscard]] std::vector<gather_share> shares_in(guide_rank rank) const;

        // the same for the points a quest changes
        [[nodiscard]] std::vector<gather_share> shares_of(const std::vector<gather_change>& changes) const;
    };
} // user_data

#endif //MHFU_APP_ZONE_PAGE_H
