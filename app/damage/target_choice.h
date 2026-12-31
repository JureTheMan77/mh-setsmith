//
// Which part of a moving monster to hit when. An attack on a part can bring the monster down, so the best target now is not always the one that takes the most.
//

#ifndef MHFU_APP_TARGET_CHOICE_H
#define MHFU_APP_TARGET_CHOICE_H

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "chosen_shares.h"
#include "fight_phase.h"
#include "lost_time.h"
#include "target.h"

namespace user_data {
    // a part at a height, all heights between two attacks are the same one
    struct aim_option {
        std::size_t part;
        int low;

        [[nodiscard]] bool operator==(const aim_option&) const = default;
    };

    class target_choice {
    private:
        // the options of some of the time, by their places
        struct moment {
            double share;
            std::vector<std::size_t> open;
        };

        // of the health of one part
        struct reaction {
            double frames = 0; // for every damage to the part, 0 when it does not react
            std::vector<moment> moments{};
        };

        // the damage in a frame of every reaction and of the whole fight
        struct outcome {
            std::vector<double> of_reactions;
            double rate = 0;
        };

        //// these fields cannot be changed
        std::vector<aim_option> options;
        std::array<std::vector<moment>, fight_phase_count> moments; // by phase
        std::vector<reaction> reactions; // a monster that lies has none
        std::vector<std::vector<double>> counted; // by part, how much of its damage every reaction counts
        lost_time lost;
        ////

        // the part of the time that is left for the hunter while the monster stands
        [[nodiscard]] double kept_at(fight_phase phase, std::size_t option) const;
        // how many frames of a reaction a damage to the part brings
        [[nodiscard]] double frames_of(std::size_t part, std::size_t reaction) const;
        [[nodiscard]] double worth_of(std::size_t option, std::span<const double> rates, std::span<const double> to_parts, const outcome& known) const;
        [[nodiscard]] outcome solved(fight_phase phase, std::span<const double> rates, std::span<const double> to_parts) const;

    public:
        // reaches are how high the attacks of the weapon get, a blade has to be near the monster
        target_choice(const target& monster, std::vector<int> reaches, bool is_blade, lost_time lost = {});

        [[nodiscard]] const std::vector<aim_option>& get_options() const {
            return options;
        }

        // the places of the options that are in reach at some time
        [[nodiscard]] std::vector<std::size_t> open_in(fight_phase phase) const;

        // rates is the damage in a frame of every option before the rank takes its part, to_parts what of it counts against the health of the part
        [[nodiscard]] chosen_shares best(fight_phase phase, std::span<const double> rates, std::span<const double> to_parts) const;

        [[nodiscard]] chosen_shares best(const std::span<const double> rates, const std::span<const double> to_parts) const {
            return best(fight_phase::calm, rates, to_parts);
        }

        // all of it counts
        [[nodiscard]] chosen_shares best(const std::span<const double> rates) const {
            return best(rates, rates);
        }
    };
} // user_data

#endif //MHFU_APP_TARGET_CHOICE_H
