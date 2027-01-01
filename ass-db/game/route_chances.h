//
// How likely every way out of an area is, from the chances in the program of a monster and not from how often it went.
//

#ifndef MHFU_ASS_DB_ROUTE_CHANCES_H
#define MHFU_ASS_DB_ROUTE_CHANCES_H

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <vector>

#include "route_chain.h"
#include "walk_choices.h"

namespace game {
    // areas are numbers that only have to differ
    class route_chances {
    public:
        // The first walk tells where the monster begins and how many choices it has in its time. The others only tell where more of the branches lead.
        void begin();
        // the time of the walk is over
        void end();
        // the choice it left with, before the area it came into
        // Throws when a branch leads somewhere else than before: something is drawn that is not in the choices.
        void choose(const way_choice& choice);
        void come_into(int area);

        // whether the draw has decided a way so far
        [[nodiscard]] bool decides(std::uint32_t place) const;
        // the branch of the draw that it took least so far
        [[nodiscard]] std::size_t rarest(int area, std::uint32_t place, const std::vector<int>& cases) const;
        // whether it may come to a branch whose end nobody has seen
        [[nodiscard]] bool misses_some() const;

        // whether nobody has seen yet where its last branch ends
        [[nodiscard]] bool is_open() const;

        // everywhere it was and may go from there, as short as possible
        [[nodiscard]] route_chain get_chain() const;

    private:
        // a draw in an area, or a command that no draw leads to
        struct node {
            int area;
            std::uint32_t place;

            auto operator<=>(const node&) const = default;
        };

        struct outcome {
            std::vector<int> areas; // up to the next choice
            node next;

            bool operator==(const outcome&) const = default;
        };

        struct branch {
            int cases;
            int taken = 0;
            std::optional<outcome> end = {};
            std::vector<int> last = {}; // the areas after it when the walk was over before the next choice

            [[nodiscard]] bool is_known() const { return end || !last.empty(); }
        };

        struct open_branch {
            node from;
            std::size_t number;
            std::vector<int> areas = {};
        };

        void take(const node& at, const std::vector<int>& cases, std::size_t number);
        // tells every known branch that leaves the area with its chance
        void branch_out(const node& at, double chance, const std::function<void(const branch&, double)>& tell) const;
        // tells every step of so many choices with its chance: where it was and the areas it went through, nullptr for a branch nobody has seen the end of
        template <class F>
        void follow(int steps, const F& tell) const;

        std::map<node, std::vector<branch>> nodes;
        std::optional<node> start;
        std::vector<int> first_areas; // before the first choice
        std::optional<open_branch> open;
        int walks = 0;
        int choices = 0; // of the first walk
    };
}

#endif //MHFU_ASS_DB_ROUTE_CHANCES_H
