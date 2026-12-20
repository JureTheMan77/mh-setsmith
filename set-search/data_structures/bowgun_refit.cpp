#include "bowgun_refit.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace data_structures {
    namespace {
        // a level up from stage s costs a tenth of the price times this, FUN_0885e65c
        constexpr std::array<std::uint32_t, bowgun_state::highest_stage> level_up_factor = {2, 3, 8, 15};
        constexpr std::uint32_t attachment_factor = 3;
        constexpr std::uint32_t zoom_scope_factor = 1;
        constexpr std::uint32_t removal_price = 10;

        // the three menu places of a bowgun class: first attachment, barrel and scope
        struct places {
            bowgun_attachment first;
            bowgun_attachment barrel;
        };

        places places_of(const weapon& bowgun) {
            if (bowgun.get_class() == weapon_class::light_bowgun) {
                return {bowgun_attachment::silencer, bowgun_attachment::long_barrel};
            }
            if (bowgun.get_class() == weapon_class::heavy_bowgun) {
                return {bowgun_attachment::shield, bowgun_attachment::power_barrel};
            }
            throw std::invalid_argument(bowgun.get_name() + " is no bowgun, only bowguns are refitted");
        }

        // the stage and the pairs that exclude each other are checked when the state is made
        bool fits_places(const places& own, const bowgun_state& state) {
            return std::ranges::all_of(state.get_attachments(), [&](const bowgun_attachment attachment) {
                return attachment == own.first || attachment == own.barrel || attachment == bowgun_attachment::zoom_scope;
            });
        }

        void require_allowed(const weapon& bowgun, const places& own, const bowgun_state& state) {
            if (!fits_places(own, state)) {
                throw std::invalid_argument(bowgun.get_name() + " cannot take this attachment, it belongs to the other bowgun class");
            }
        }
    }

    bool bowgun_refit::fits(const weapon& bowgun, const bowgun_state& state) {
        return fits_places(places_of(bowgun), state);
    }

    bowgun_refit_cost bowgun_refit::cost(const weapon& bowgun, const bowgun_state& from, const bowgun_state& to) {
        const places own = places_of(bowgun);
        require_allowed(bowgun, own, from);
        require_allowed(bowgun, own, to);
        if (to.get_stage() < from.get_stage()) {
            throw std::invalid_argument(std::format("{} cannot go back from stage {} to {}", bowgun.get_name(), from.get_stage(), to.get_stage()));
        }
        const std::uint32_t tenth = bowgun.get_price() / 10;
        std::vector<bowgun_refit_step> steps;
        for (int stage = from.get_stage(); stage < to.get_stage(); stage++) {
            steps.emplace_back(bowgun_refit_action::level_up, std::nullopt, stage + 1, tenth * level_up_factor.at(stage));
        }
        const auto change = [&](const bowgun_attachment attachment, const std::uint32_t factor, const std::optional<bowgun_attachment> opposite) {
            if (to.has(attachment) && !from.has(attachment)) {
                steps.emplace_back(bowgun_refit_action::attach, attachment, to.get_stage(), tenth * factor);
            }
            // installing the opposite attachment removes this one without a charge of its own
            else if (from.has(attachment) && !to.has(attachment) && !(opposite.has_value() && to.has(opposite.value()))) {
                steps.emplace_back(bowgun_refit_action::remove, attachment, to.get_stage(), removal_price);
            }
        };
        change(own.first, attachment_factor, own.barrel);
        change(own.barrel, attachment_factor, own.first);
        change(bowgun_attachment::zoom_scope, zoom_scope_factor, std::nullopt);
        return bowgun_refit_cost(std::move(steps));
    }
} // data_structures
