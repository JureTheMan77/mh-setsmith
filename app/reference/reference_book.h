//
// What only the reference needs of the game data: the quests, the monsters and where the items come from.
//

#ifndef MHFU_APP_REFERENCE_BOOK_H
#define MHFU_APP_REFERENCE_BOOK_H

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "common/sqlite_database.h"
#include "creature_page.h"
#include "creature_route.h"
#include "zone_route.h"
#include "item_facts.h"
#include "material_source.h"
#include "quest_page.h"
#include "rank_filter.h"
#include "vendor_book.h"
#include "zone_page.h"

namespace user_data {
    class reference_book {
    private:
        std::map<int, quest_page> quests;
        std::map<int, creature_page> creatures;
        std::map<int, route_sleep> sleeps; // by ROUTE.ID
        std::map<int, creature_route> routes; // by ROUTE.ID, of the monsters that are simulated by now
        std::map<int, item_facts> facts;
        std::map<int, zone_page> zones; // by MAP.ID
        std::map<std::string, game_picture> card_pictures; // by CARD_PICTURE.NAME
        vendor_book vendors;
        std::map<int, std::vector<material_source>> sources; // by item id
        std::set<int> lent; // item ids that a treasure hunt or the training gives, a hunter keeps none of them

        reference_book() = default;

        void load_items(const common::sqlite_database& database);
        void load_quests(const common::sqlite_database& database);
        void load_creatures(const common::sqlite_database& database);
        // those it does not have yet, returns whose they are
        void load_sleeps(const common::sqlite_database& database);
        std::set<int> load_routes(const common::sqlite_database& database);
        void load_zones(const common::sqlite_database& database);
        void load_card_pictures(const common::sqlite_database& database);
        void add_quest_sources();
        void add_creature_sources();
        void add_zone_sources();
        void add_vendor_sources();
        void sort_sources();
        // the name of what a source is from
        [[nodiscard]] std::string name_of(const reference_subject& subject) const;

    public:
        // reads the file only, throws when it is of another version or cannot be read
        [[nodiscard]] static reference_book load(const std::filesystem::path& file);

        // by number
        [[nodiscard]] const std::map<int, quest_page>& get_quests() const {
            return quests;
        }

        // what the game draws on the card of a quest by CARD_PICTURE.NAME, out_of_range for another name
        [[nodiscard]] const game_picture& card_picture(const std::string& name) const {
            return card_pictures.at(name);
        }

        // by CREATURE.ID
        [[nodiscard]] const std::map<int, creature_page>& get_creatures() const {
            return creatures;
        }

        // by MAP.ID
        [[nodiscard]] const std::map<int, zone_page>& get_zones() const {
            return zones;
        }

        [[nodiscard]] const vendor_book& get_vendors() const {
            return vendors;
        }

        [[nodiscard]] reference_subject subject_of_creature(int id) const;

        // out_of_range for an unknown one
        [[nodiscard]] const quest_page& quest(int id) const;
        [[nodiscard]] const creature_page& creature(int id) const;
        [[nodiscard]] const zone_page& zone(int id) const;
        [[nodiscard]] const item_facts& facts_of(int item_id) const;

        // out_of_range for an unknown route
        [[nodiscard]] const route_sleep& sleep_of(int route_id) const;

        // nullptr until its monster is simulated
        [[nodiscard]] const creature_route* route(int id) const;

        // Reads the ways of the monsters that were simulated since, returns whose they are. What was given out before stays valid.
        std::set<int> read_new_routes(const std::filesystem::path& file);

        // how the monster goes through the zone in the quests of these ranks, the way of the most quests first; those that look alike once, of those not simulated yet the ones with the same place to sleep
        [[nodiscard]] std::vector<zone_route> routes_of(int creature_id, int zone_id, rank_filter filter) const;

        // no source, but the monsters and the zones of a treasure hunt or of the training have it
        [[nodiscard]] bool is_only_lent(int item_id) const;

        // by way, then by rank and name; empty for an item nothing gives
        [[nodiscard]] const std::vector<material_source>& sources_of(int item_id) const;
    };
} // user_data

#endif //MHFU_APP_REFERENCE_BOOK_H
