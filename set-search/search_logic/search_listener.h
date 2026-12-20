//
// What a running search tells its caller, and how the caller stops it
//

#ifndef MHFU_SET_SEARCH_SEARCH_LISTENER_H
#define MHFU_SET_SEARCH_SEARCH_LISTENER_H

#include <cstddef>
#include <format>
#include <string>

#include "../data_structures/armor_set.h"

namespace search_logic {
    class search_listener {
    public:
        virtual ~search_listener() = default;

        // a line about the search itself: how the work is split, or that there is nothing to search
        virtual void message(const std::string& line) = 0;

        // the condition has more branches than the search handles quickly, before any work
        virtual void many_branches(const std::size_t count) {
            message(std::format("{} branches in the condition, the search can take long.", count));
        }

        // every set the workers find, from several threads at once; note is "no decorations", "torso inc" or empty
        virtual void found(const data_structures::armor_set& set, const std::string& note) = 0;

        // after each unit of work, from several threads at once
        virtual void unit_done(std::size_t done, std::size_t unit_count) = 0;

        [[nodiscard]] virtual bool should_stop() const = 0;
    };
} // search_logic

#endif //MHFU_SET_SEARCH_SEARCH_LISTENER_H
