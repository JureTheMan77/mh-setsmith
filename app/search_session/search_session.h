//
// The rules of a search session: what may start, what can be saved, when a round of extra skills is done, when the window may close
//

#ifndef MHFU_APP_SEARCH_SESSION_H
#define MHFU_APP_SEARCH_SESSION_H

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "combination_book.h"
#include "data_structures/armor_set.h"
#include "search_logic/search_result.h"
#include "user_data/search_conditions.h"

namespace user_data {
    class extra_progress;
    class extra_result;

    class search_session {
    private:
        bool importing = false;
        bool searching = false;
        bool extra_searching = false;
        // the running round of extra skills is the first one of its book
        bool extra_first_round = false;
        bool close_when_imported = false;
        // the shown result is a finished search not saved yet
        bool saveable = false;
        std::size_t told_branches = 0;
        // the searched combinations of the extra skills, forgotten with new game data
        std::optional<combination_book> book;
        // the conditions of the first round, every later round runs with them
        std::optional<search_conditions> extra_conditions;
        std::optional<search_conditions> shown_conditions;
        // a finished search, or else the live or opened sets
        std::shared_ptr<const search_logic::search_result> shown_result;
        std::vector<std::optional<data_structures::armor_set>> shown_sets;
        // the form as the last Open filled it
        std::optional<search_conditions> opened_form;

    public:
        void begin_import();

        void finish_import();

        // false while importing, the window then closes once the import is over
        [[nodiscard]] bool request_close();

        [[nodiscard]] bool closes_after_import() const;

        void begin_search(search_conditions conditions);

        // true when the live sets differ from the shown ones and replaced them
        [[nodiscard]] bool take_live(const std::vector<data_structures::armor_set>& best);

        // an empty pointer is a failed search, the live sets stay
        void finish_search(std::shared_ptr<const search_logic::search_result> result);

        void show_opened(search_conditions conditions, std::vector<std::optional<data_structures::armor_set>> sets);

        // the shown sets are gone, so is what saves them
        void forget_shown();

        void saved();

        void begin_extra(search_conditions conditions, combination_book first);

        void begin_next_round();

        // nothing without a book or while busy, else the round for all, remembered in the book
        [[nodiscard]] std::optional<std::vector<std::vector<std::string>>> begin_round_for_all();

        // records what done searched to the end, also when stopped or failed
        void finish_extra(const extra_progress* done, const extra_result* result);

        void forget_extra();

        // the extra skills are of other conditions than these, the number of solutions changes nothing about them
        [[nodiscard]] bool has_extra_of_other(const search_conditions& conditions) const;

        // true once per new count above 0 in a run
        [[nodiscard]] bool tell_branches(std::size_t count);

        void remember_opened(search_conditions form);

        void forget_opened();

        [[nodiscard]] bool is_opened_form(const search_conditions& typed) const;

        [[nodiscard]] bool is_importing() const {
            return importing;
        }

        [[nodiscard]] bool is_searching() const {
            return searching;
        }

        [[nodiscard]] bool is_extra_searching() const {
            return extra_searching;
        }

        [[nodiscard]] bool busy() const {
            return searching || extra_searching;
        }

        [[nodiscard]] bool idle() const {
            return !importing && !busy();
        }

        [[nodiscard]] bool can_start(bool has_game) const;

        [[nodiscard]] bool can_extend(bool has_game) const;

        [[nodiscard]] bool can_save() const;

        [[nodiscard]] const combination_book* get_book() const;

        [[nodiscard]] const std::optional<search_conditions>& get_extra_conditions() const {
            return extra_conditions;
        }

        [[nodiscard]] const std::optional<search_conditions>& get_shown_conditions() const {
            return shown_conditions;
        }

        [[nodiscard]] const std::shared_ptr<const search_logic::search_result>& get_shown_result() const {
            return shown_result;
        }

        [[nodiscard]] const std::vector<std::optional<data_structures::armor_set>>& get_shown_sets() const {
            return shown_sets;
        }
    };
} // user_data

#endif //MHFU_APP_SEARCH_SESSION_H
