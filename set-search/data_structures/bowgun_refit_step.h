//
// one paid entry of the Improve Weapon menu of a bowgun
//

#ifndef MHFU_SET_SEARCH_BOWGUN_REFIT_STEP_H
#define MHFU_SET_SEARCH_BOWGUN_REFIT_STEP_H
#include <cstdint>
#include <optional>

#include "bowgun_attachment.h"
#include "bowgun_refit_action.h"

namespace data_structures {
    class bowgun_refit_step {
    private:
        //// these fields cannot be changed
        bowgun_refit_action action;
        // empty for a level up
        std::optional<bowgun_attachment> attachment;
        // the stage of the bowgun after this step
        int stage_after;
        std::uint32_t price;
        ////
    public:
        bowgun_refit_step(const bowgun_refit_action action, const std::optional<bowgun_attachment> attachment, const int stage_after, const std::uint32_t price)
            : action(action), attachment(attachment), stage_after(stage_after), price(price) {
        }

        [[nodiscard]] bowgun_refit_action get_action() const {
            return action;
        }

        [[nodiscard]] std::optional<bowgun_attachment> get_attachment() const {
            return attachment;
        }

        [[nodiscard]] int get_stage_after() const {
            return stage_after;
        }

        [[nodiscard]] std::uint32_t get_price() const {
            return price;
        }
    };
} // data_structures

#endif //MHFU_SET_SEARCH_BOWGUN_REFIT_STEP_H
