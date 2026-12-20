//
// the search parameters, read from the command line instead of being compiled in
//

#ifndef MHFU_SET_SEARCH_OPTIONS_H
#define MHFU_SET_SEARCH_OPTIONS_H
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "data_structures/exclusions.h"
#include "data_structures/weapon.h"
#include "search_logic/search_request.h"

namespace cli {
    class options {
    private:
        //// these fields cannot be changed
        // the SQLite file with the game data
        std::filesystem::path database_file;
        // the condition, all of the threshold names as the game prints them, at least one, the hunter and the limits
        search_logic::search_request request;
        // pieces, decorations and materials left out of the search, and the rarity bounds of pieces
        data_structures::exclusions excluded;
        // a weapon of the game, its style and slots replace those of the request once it is found
        std::optional<std::string> weapon_name;
        bool extra_skills;
        // 0 means one worker per core
        unsigned int threads;
        ////
    public:
        options(std::filesystem::path database_file, search_logic::search_request request, data_structures::exclusions excluded,
                std::optional<std::string> weapon_name, const bool extra_skills, const unsigned int threads)
            : database_file(std::move(database_file)), request(std::move(request)), excluded(std::move(excluded)),
              weapon_name(std::move(weapon_name)), extra_skills(extra_skills), threads(threads) {
        }

        [[nodiscard]] const std::filesystem::path& get_database_file() const {
            return database_file;
        }

        // the names of the request's condition, which has no groups on the command line
        [[nodiscard]] const std::vector<std::string>& get_desired_skill_thresholds() const {
            return request.get_condition().get_thresholds();
        }

        [[nodiscard]] const search_logic::search_request& get_request() const {
            return request;
        }

        [[nodiscard]] const data_structures::exclusions& get_exclusions() const {
            return excluded;
        }

        [[nodiscard]] const std::optional<std::string>& get_weapon_name() const {
            return weapon_name;
        }

        // a copy with the style, slots and game spelling of the named weapon, bows and bowguns search as gunner
        [[nodiscard]] options with_weapon(const data_structures::weapon& weapon) const {
            options copy = *this;
            copy.request = request.with_hunter_class(weapon.is_ranged() ? search_logic::hunter_class::gunner : search_logic::hunter_class::blademaster)
                               .with_weapon_decoration_slots(weapon.get_decoration_slots());
            copy.weapon_name = weapon.get_name();
            return copy;
        }

        [[nodiscard]] bool wants_extra_skills() const {
            return extra_skills;
        }

        [[nodiscard]] unsigned int get_threads() const {
            return threads;
        }

        // the effective parameters, so a run says what it searched for
        [[nodiscard]] std::string describe() const;
    };
} // cli

#endif //MHFU_SET_SEARCH_OPTIONS_H
