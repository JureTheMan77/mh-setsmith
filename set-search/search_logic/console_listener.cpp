#include "console_listener.h"

#include <format>
#include <iterator>
#include <ostream>
#include <print>

namespace search_logic {
    console_listener::console_listener(std::ostream& out) : out(out) {
    }

    void console_listener::message(const std::string& line) {
        const std::lock_guard<std::mutex> guard(lock);
        // a message shows at once
        std::println(out, "{}", line);
        out.flush();
    }

    void console_listener::found(const data_structures::armor_set& set, const std::string& note) {
        // built first and written under the lock
        std::string line = std::format("{}  {} | {} | {} | {} | {}", set.get_final_defence(), set.get_helmet()->get_name(), set.get_plate()->get_name(),
                                       set.get_gauntlets()->get_name(), set.get_waist()->get_name(), set.get_leggings()->get_name());
        if (!note.empty()) {
            std::format_to(std::back_inserter(line), "  ({})", note);
        }
        line.append("\n");
        const std::lock_guard<std::mutex> guard(lock);
        // shows at once, also when the output goes to a pipe
        out << line;
        out.flush();
    }

    void console_listener::unit_done(std::size_t, std::size_t) {
    }

    bool console_listener::should_stop() const {
        return false;
    }
} // search_logic
