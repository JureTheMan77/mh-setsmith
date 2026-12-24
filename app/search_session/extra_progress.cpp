#include "extra_progress.h"

namespace user_data {
    void extra_progress::found(const data_structures::armor_set&, const std::string&) {
    }

    void extra_progress::unit_done(std::size_t, std::size_t) {
    }

    void extra_progress::begin(const std::size_t candidate_count) {
        candidates.store(candidate_count);
    }

    void extra_progress::set_branch_names(std::vector<std::string> names) {
        const std::scoped_lock guard(lock);
        branches = std::move(names);
    }

    std::vector<std::string> extra_progress::branch_names() const {
        const std::scoped_lock guard(lock);
        return branches;
    }

    void extra_progress::set_base_defence(const int defence) {
        const std::scoped_lock guard(lock);
        base = defence;
    }

    std::optional<int> extra_progress::base_defence() const {
        const std::scoped_lock guard(lock);
        return base;
    }

    void extra_progress::candidate_done(std::vector<std::string> combination, std::optional<extra_combination> reachable) {
        {
            const std::scoped_lock guard(lock);
            if (reachable.has_value()) {
                found_so_far.push_back(std::move(reachable.value()));
            }
            else {
                unreachable_so_far.push_back(canonical(std::move(combination)));
            }
        }
        done.fetch_add(1);
    }

    std::pair<std::size_t, std::size_t> extra_progress::progress() const {
        return {done.load(), candidates.load()};
    }

    std::vector<extra_combination> extra_progress::snapshot() const {
        const std::scoped_lock guard(lock);
        return found_so_far;
    }

    std::vector<std::vector<std::string>> extra_progress::unreachable_snapshot() const {
        const std::scoped_lock guard(lock);
        return unreachable_so_far;
    }
} // user_data
