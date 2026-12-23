#include "search_session.h"

#include <algorithm>
#include <utility>

#include "extra_progress.h"
#include "extra_result.h"

namespace user_data {
    namespace {
        // the same sets in the same order, so the cards need not be built again
        bool same_sets(const std::vector<data_structures::armor_set>& sets, const std::vector<std::optional<data_structures::armor_set>>& shown) {
            return std::ranges::equal(sets, shown, [](const data_structures::armor_set& set, const std::optional<data_structures::armor_set>& other) {
                return other.has_value() && set.get_final_defence() == other->get_final_defence() && set.get_piece_ids() == other->get_piece_ids() &&
                    set.get_equipped_decorations() == other->get_equipped_decorations() && set.get_plate_decorations() == other->get_plate_decorations();
            });
        }
    }

    void search_session::begin_import() {
        importing = true;
    }

    void search_session::finish_import() {
        importing = false;
    }

    bool search_session::request_close() {
        if (importing) {
            close_when_imported = true;
            return false;
        }
        return true;
    }

    bool search_session::closes_after_import() const {
        return close_when_imported;
    }

    void search_session::begin_search(search_conditions conditions) {
        searching = true;
        shown_conditions = std::move(conditions);
        shown_result.reset();
        shown_sets.clear();
        told_branches = 0;
        saveable = false;
    }

    bool search_session::take_live(const std::vector<data_structures::armor_set>& best) {
        if (same_sets(best, shown_sets)) {
            return false;
        }
        shown_sets.assign(best.begin(), best.end());
        return true;
    }

    void search_session::finish_search(std::shared_ptr<const search_logic::search_result> result) {
        searching = false;
        if (result == nullptr) {
            saveable = false;
            return;
        }
        saveable = result->is_complete();
        // the result is shared, a search of a million sets is not copied
        shown_result = std::move(result);
        shown_sets.clear();
    }

    void search_session::show_opened(search_conditions conditions, std::vector<std::optional<data_structures::armor_set>> sets) {
        shown_conditions = std::move(conditions);
        shown_result.reset();
        shown_sets = std::move(sets);
        saveable = false;
    }

    void search_session::forget_shown() {
        shown_result.reset();
        shown_sets.clear();
        shown_conditions.reset();
        saveable = false;
    }

    void search_session::saved() {
        saveable = false;
    }

    void search_session::begin_extra(search_conditions conditions, combination_book first) {
        extra_searching = true;
        extra_first_round = true;
        book = std::move(first);
        extra_conditions = std::move(conditions);
        told_branches = 0;
    }

    void search_session::begin_next_round() {
        extra_searching = true;
        extra_first_round = false;
        told_branches = 0;
    }

    std::optional<std::vector<std::vector<std::string>>> search_session::begin_round_for_all() {
        if (!book.has_value() || busy()) {
            return std::nullopt;
        }
        book->remember_round_for_all();
        return book->next_round_for_all();
    }

    void search_session::finish_extra(const extra_progress* done, const extra_result* result) {
        extra_searching = false;
        if (!book.has_value() || done == nullptr) {
            return;
        }
        for (const extra_combination& found : done->snapshot()) {
            book->record(found.get_skills(), true);
        }
        for (const std::vector<std::string>& unreachable : done->unreachable_snapshot()) {
            book->record(unreachable, false);
        }
        if (extra_first_round && result != nullptr && result->is_complete() && result->has_base_sets()) {
            book->finish_first_round();
        }
    }

    void search_session::forget_extra() {
        book.reset();
        extra_conditions.reset();
    }

    bool search_session::has_extra_of_other(const search_conditions& conditions) const {
        if (!extra_conditions.has_value()) {
            return false;
        }
        const search_conditions same_number(conditions.get_condition(), conditions.is_blademaster(), conditions.is_male(), conditions.get_weapon_decoration_slots(),
                                            conditions.get_weapon_name(), conditions.get_excluded(), conditions.get_max_negative_thresholds(),
                                            extra_conditions->get_max_solutions());
        return same_number != extra_conditions.value();
    }

    bool search_session::tell_branches(const std::size_t count) {
        if (count == 0 || count == told_branches) {
            return false;
        }
        told_branches = count;
        return true;
    }

    void search_session::remember_opened(search_conditions form) {
        opened_form = std::move(form);
    }

    void search_session::forget_opened() {
        opened_form.reset();
    }

    bool search_session::is_opened_form(const search_conditions& typed) const {
        return opened_form == typed;
    }

    bool search_session::can_start(const bool has_game) const {
        return idle() && has_game;
    }

    bool search_session::can_extend(const bool has_game) const {
        return can_start(has_game) && book.has_value() && book->can_extend() && extra_conditions.has_value();
    }

    bool search_session::can_save() const {
        return saveable && !busy();
    }

    const combination_book* search_session::get_book() const {
        return book.has_value() ? &book.value() : nullptr;
    }
} // user_data
