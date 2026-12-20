//
// the stage and attachments of one bowgun, as the box of the save game keeps them
//

#ifndef MHFU_SET_SEARCH_BOWGUN_STATE_H
#define MHFU_SET_SEARCH_BOWGUN_STATE_H
#include <format>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "bowgun_attachment.h"

namespace data_structures {
    class bowgun_state {
    private:
        //// these fields cannot be changed
        // 0 to 4, the game shows it as Mod Level 1 to 5
        int stage;
        std::set<bowgun_attachment> attachments;
        ////
    public:
        static constexpr int highest_stage = 4;

        // as the game hands it out: stage 0, nothing attached, fixed scope
        bowgun_state() : stage(0) {
        }

        // invalid_argument for a state no bowgun can hold, whether its class has the attachments is up to bowgun_refit
        bowgun_state(const int stage, std::set<bowgun_attachment> attachments) : stage(stage), attachments(std::move(attachments)) {
            if (stage < 0 || stage > highest_stage) {
                throw std::invalid_argument(std::format("A bowgun has no stage {}, only 0 to {}", stage, highest_stage));
            }
            if ((has(bowgun_attachment::silencer) && has(bowgun_attachment::long_barrel)) || (has(bowgun_attachment::shield) && has(bowgun_attachment::power_barrel))) {
                throw std::invalid_argument("A bowgun cannot carry its barrel together with its other attachment");
            }
        }

        [[nodiscard]] int get_stage() const {
            return stage;
        }

        [[nodiscard]] const std::set<bowgun_attachment>& get_attachments() const {
            return attachments;
        }

        [[nodiscard]] bool has(const bowgun_attachment attachment) const {
            return attachments.contains(attachment);
        }

        [[nodiscard]] bool operator==(const bowgun_state&) const = default;
    };
} // data_structures

#endif //MHFU_SET_SEARCH_BOWGUN_STATE_H
