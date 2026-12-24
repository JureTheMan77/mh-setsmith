//
// The combinations of extra thresholds searched for one list, and the ones worth searching next
//

#ifndef MHFU_APP_COMBINATION_BOOK_H
#define MHFU_APP_COMBINATION_BOOK_H

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "data_structures/skill_threshold.h"

namespace user_data {
    class loaded_game;
    class search_conditions;

    // sorted without regard to case, then by name; the key of a combination everywhere
    [[nodiscard]] std::vector<std::string> canonical(std::vector<std::string> combination);

    class combination_book {
    private:
        // the candidates of the first round with their skills, in their order
        std::vector<data_structures::skill_threshold> candidates;
        // every searched combination by its canonical key, true when it has a set
        std::map<std::vector<std::string>, bool> known;
        bool first_round_done = false;
        // the size the last round for all extended, it goes on while that size has combinations left
        std::optional<std::size_t> for_all_size;

        [[nodiscard]] bool reachable(const std::vector<std::string>& combination) const;
        [[nodiscard]] bool unreachable(const std::vector<std::string>& combination) const;
        // the skill of a candidate, -1 for a name that is no candidate
        [[nodiscard]] int skill_of(const std::string& name) const;
        // every combination of next_round in the order of the candidates, until visit gives false
        void visit_next_round(const std::vector<std::string>& combination, const std::function<bool(std::vector<std::string>)>& visit) const;
        [[nodiscard]] bool has_round_of_size(std::size_t size) const;
        // next_round of every reachable combination of this size, without repeats
        [[nodiscard]] std::vector<std::vector<std::string>> next_round_of_size(std::size_t size) const;
        // the size next_round_for_all extends
        [[nodiscard]] std::size_t size_for_all() const;

    public:
        explicit combination_book(std::vector<data_structures::skill_threshold> candidates);

        void record(const std::vector<std::string>& combination, bool reachable);

        // only a finished first round knows every reachable single threshold
        void finish_first_round();

        [[nodiscard]] bool can_extend() const;

        // how many levels of its skill each candidate adds to the search: with nothing chosen Dragon Res +5 is 1 and Dragon Res +10 is 2,
        // a level the search asks for already is no candidate and does not count
        [[nodiscard]] std::map<std::string, int> levels() const;

        // the combination with one more reachable single of another skill, not searched and without an unreachable part, canonical
        [[nodiscard]] std::vector<std::vector<std::string>> next_round(const std::vector<std::string>& combination) const;

        // whether next_round has any, without the rest of them; once it has none it never has again, the book only grows
        [[nodiscard]] bool has_next_round(const std::vector<std::string>& combination) const;

        // next_round of every reachable combination of the largest size that has any, or of the size of a stopped round for all while it has combinations left
        [[nodiscard]] std::vector<std::vector<std::string>> next_round_for_all() const;

        // a round for all begins with the combinations next_round_for_all gives
        void remember_round_for_all();
    };

    // a book for the extra thresholds of the conditions
    [[nodiscard]] combination_book book_for(const search_conditions& conditions, const loaded_game& game);
} // user_data

#endif //MHFU_APP_COMBINATION_BOOK_H
