//
// The listener of the command line, it prints what the search printed before listeners existed
//

#ifndef MHFU_SET_SEARCH_CONSOLE_LISTENER_H
#define MHFU_SET_SEARCH_CONSOLE_LISTENER_H

#include <mutex>
#include <ostream>
#include <string>

#include "search_listener.h"

namespace search_logic {
    class console_listener : public search_listener {
    private:
        std::ostream& out;
        // the workers write whole lines, main disables the sync with the C streams, so the stream does no locking for us
        std::mutex lock;

    public:
        explicit console_listener(std::ostream& out);

        void message(const std::string& line) override;

        // one compact line per found set instead of the whole block
        void found(const data_structures::armor_set& set, const std::string& note) override;

        void unit_done(std::size_t done, std::size_t unit_count) override;

        // the command line never stops a search
        [[nodiscard]] bool should_stop() const override;
    };
} // search_logic

#endif //MHFU_SET_SEARCH_CONSOLE_LISTENER_H
