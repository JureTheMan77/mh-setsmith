//
// What a weapon does to a monster in a fight.
//

#ifndef MHFU_APP_DAMAGE_RESULT_H
#define MHFU_APP_DAMAGE_RESULT_H

#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "class_plan.h"
#include "course_result.h"
#include "damage_split.h"
#include "fired_shots.h"

namespace user_data {
    class damage_result {
    private:
        //// these fields cannot be changed
        damage_split damage;
        std::vector<std::string> moves;
        std::size_t part;
        int sharpenings;
        bool bounces;
        int recitals;
        std::vector<fired_shots> shots;
        int reloads;
        double frames;
        std::optional<course_result> course{};
        ////

    public:
        damage_result(const damage_split& damage, std::vector<std::string> moves, const std::size_t part, const int sharpenings, const bool bounces, const int recitals = 0, std::vector<fired_shots> shots = {},
                      const int reloads = 0, const double frames = fight_frames)
            : damage(damage), moves(std::move(moves)), part(part), sharpenings(sharpenings), bounces(bounces), recitals(recitals), shots(std::move(shots)), reloads(reloads), frames(frames) {
        }

        [[nodiscard]] damage_result with_course(const course_result& other) const {
            damage_result out = *this;
            out.course = other;
            out.frames = other.get_frames();
            return out;
        }

        // how long it took, 30 in a second
        [[nodiscard]] double get_frames() const {
            return frames;
        }

        // what happened to the monster, nothing for a part of a fight
        [[nodiscard]] const std::optional<course_result>& get_course() const {
            return course;
        }

        [[nodiscard]] int get_per_minute() const {
            constexpr double minute = 60 * 30;
            return static_cast<int>(std::lround(damage.get_total() * minute / frames));
        }

        [[nodiscard]] const damage_split& get_damage() const {
            return damage;
        }

        [[nodiscard]] int get_total() const {
            return static_cast<int>(std::lround(damage.get_total()));
        }

        // the best chain with the best colour, by the labels of the game data
        [[nodiscard]] const std::vector<std::string>& get_moves() const {
            return moves;
        }

        // the place of the part that takes the most
        [[nodiscard]] std::size_t get_part() const {
            return part;
        }

        [[nodiscard]] int get_sharpenings() const {
            return sharpenings;
        }

        // whether the part is too hard for the best colour
        [[nodiscard]] bool is_bouncing() const {
            return bounces;
        }

        // how many times the songs are played again
        [[nodiscard]] int get_recitals() const {
            return recitals;
        }

        // of a bow or a bowgun, in the order they are shot
        [[nodiscard]] const std::vector<fired_shots>& get_shots() const {
            return shots;
        }

        // how many times a bowgun is loaded
        [[nodiscard]] int get_reloads() const {
            return reloads;
        }
    };
} // user_data

#endif //MHFU_APP_DAMAGE_RESULT_H
