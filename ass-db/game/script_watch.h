//
// Watches the program of a monster while the code of the game runs it: which draws lead to a command to leave, those on its paths too.
//

#ifndef MHFU_ASS_DB_SCRIPT_WATCH_H
#define MHFU_ASS_DB_SCRIPT_WATCH_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <vector>

#include "../allegrex/machine.h"
#include "walk_choices.h"

namespace game {
    class route_chances;

    class script_watch {
    public:
        // the machine has to outlive it, areas are what the function tells
        script_watch(allegrex::machine& machine, std::function<int()> area);
        script_watch(const script_watch&) = delete;
        script_watch& operator=(const script_watch&) = delete;

        void turn(const route_chances& to);
        // the last command since the last call
        [[nodiscard]] std::optional<way_choice> take();

    private:
        struct draw {
            std::vector<int> cases;
            std::vector<std::uint32_t> starts; // of the branches, then the end of the last one
        };

        struct part {
            std::uint32_t from;
            std::uint32_t to;

            auto operator<=>(const part&) const = default;
        };

        // the functions of the game for single commands get the monster and the place after the command
        void watch(std::uint32_t function, const std::function<void(std::uint32_t monster, std::uint32_t at, const std::function<std::uint32_t()>& run)>& work);
        [[nodiscard]] const draw& draw_at(std::uint32_t monster, std::uint32_t at);
        // runs the draw at that place, with the branch that was taken least when the walk is turned
        std::uint32_t run_draw(std::uint32_t monster, std::uint32_t place, const std::vector<int>& cases, const std::function<std::uint32_t()>& run);
        // a stop of the path that the monster is on may be a draw of its own
        [[nodiscard]] std::uint32_t stop_of_path(std::uint32_t monster) const;
        void draw_stop(std::uint32_t monster, std::uint32_t at, const std::function<std::uint32_t()>& run);
        void follow_path(const std::function<std::uint32_t()>& run);
        [[nodiscard]] std::uint32_t end_of(std::uint32_t monster, std::uint32_t start);
        // the draws whose branches the command is in, also through the parts that were called from there
        void leave(std::uint32_t at);

        allegrex::machine& machine;
        std::function<int()> area;
        const route_chances* turned = nullptr;
        std::map<std::uint32_t, draw> draws;
        std::map<std::uint32_t, std::size_t> taken; // by the draw, the last time
        std::map<std::uint32_t, std::uint32_t> ends; // of the called parts
        std::map<part, std::uint32_t> called_from; // the last time
        std::optional<way_choice> last;
        std::optional<way_choice> picked; // the path, until the monster leaves the area
        std::vector<way_draw> stops; // drawn by the command that runs
    };
}

#endif //MHFU_ASS_DB_SCRIPT_WATCH_H
