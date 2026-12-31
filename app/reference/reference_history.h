//
// What was looked at in the reference, for a step back and forward as in a browser.
//

#ifndef MHFU_APP_REFERENCE_HISTORY_H
#define MHFU_APP_REFERENCE_HISTORY_H

#include <cstddef>
#include <optional>
#include <vector>

#include "reference_place.h"

namespace user_data {
    class reference_history {
    private:
        std::vector<reference_place> places;
        std::size_t current = 0; // means nothing while places is empty

    public:
        // forgets what lies ahead; the current one again changes nothing
        void visit(const reference_subject& subject, const std::optional<reference_subject>& sought = std::nullopt);

        // how far down the current one is read, nothing before the first visit
        void keep_scroll(int scroll);

        [[nodiscard]] bool can_go_back() const;
        [[nodiscard]] bool can_go_forward() const;

        // where the step leads, nothing at the end
        std::optional<reference_place> back();
        std::optional<reference_place> forward();

        void clear();
    };
} // user_data

#endif //MHFU_APP_REFERENCE_HISTORY_H
