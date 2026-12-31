//
// Everything the fights of the monsters and their ways through the zones need of the ISO, so that it can be closed before they start.
//

#ifndef MHFU_ASS_DB_FIGHT_SOURCES_H
#define MHFU_ASS_DB_FIGHT_SOURCES_H

#include <cstddef>
#include <map>
#include <vector>

#include "../iso/iso_image.h"
#include "game_data.h"
#include "loaded_module.h"
#include "monster_motion.h"

namespace game {
    struct simulated_monsters {
        std::vector<monster> monsters;
        std::vector<creature_route> routes; // the whole list of the tables, those of other monsters are only planned
    };

    class fight_sources {
    private:
        //// these fields cannot be changed
        loaded_module eboot;
        loaded_module task;
        loaded_module sub;
        std::vector<monster> monsters; // as the tables of the game tell them
        std::vector<monster_source> sources; // in the same order
        std::map<int, monster_files> others; // of the kinds that another one fights for
        std::vector<map_sheet> maps;
        std::vector<creature_route> routes; // planned
        std::vector<std::vector<std::size_t>> ways; // places in the routes, in the order of the monsters
        ////

        [[nodiscard]] std::vector<creature_route> follow(const std::vector<std::size_t>& numbers, const motion_watch& watch) const;
        [[nodiscard]] simulated_monsters simulate(std::vector<monster> fighting, const std::vector<monster_source>& with, const std::vector<std::size_t>& numbers, const motion_watch& watch) const;

    public:
        fight_sources(const iso::iso_image& image, const data& tables);

        [[nodiscard]] const std::vector<monster>& get_monsters() const {
            return monsters;
        }

        // The fights and then the ways, told as one work. Throws reading_stopped when it was asked to stop.
        [[nodiscard]] simulated_monsters simulate_all(const motion_watch& watch) const;
        // the one at that place of the list, the same as among all
        [[nodiscard]] simulated_monsters simulate_one(std::size_t number, const motion_watch& watch) const;
        // the ways alone
        [[nodiscard]] std::vector<creature_route> follow_all(const motion_watch& watch) const;
    };
}

#endif //MHFU_ASS_DB_FIGHT_SOURCES_H
