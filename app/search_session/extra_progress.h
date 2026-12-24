//
// What the window shows while combinations of extra thresholds are searched: the candidates done, the ones found, and the stop
//

#ifndef MHFU_APP_EXTRA_PROGRESS_H
#define MHFU_APP_EXTRA_PROGRESS_H

#include <atomic>
#include <cstddef>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "extra_combination.h"
#include "stoppable_listener.h"

namespace user_data {
    // the searches of the candidates report to it too, only the stop matters there
    class extra_progress : public stoppable_listener {
    private:
        mutable std::mutex lock;
        std::vector<extra_combination> found_so_far;
        std::vector<std::vector<std::string>> unreachable_so_far;
        std::vector<std::string> branches;
        std::optional<int> base;
        std::atomic<std::size_t> done = 0;
        std::atomic<std::size_t> candidates = 0;

    public:
        void found(const data_structures::armor_set& set, const std::string& note) override;

        void unit_done(std::size_t done_units, std::size_t units) override;

        void begin(std::size_t candidate_count);

        // the names of the branches of the condition, empty for one branch, known before the first candidate
        void set_branch_names(std::vector<std::string> names);

        [[nodiscard]] std::vector<std::string> branch_names() const;

        // the final defence of the best set without extra thresholds, known before the first candidate of the first round
        void set_base_defence(int defence);

        [[nodiscard]] std::optional<int> base_defence() const;

        // virtual so that a test can stop at a chosen candidate; an override calls this one, the result is built from it
        virtual void candidate_done(std::vector<std::string> combination, std::optional<extra_combination> reachable);

        // done, candidates, (0, 0) before the candidates are known
        [[nodiscard]] std::pair<std::size_t, std::size_t> progress() const;

        // the reachable ones in the order of the candidates
        [[nodiscard]] std::vector<extra_combination> snapshot() const;

        // the unreachable ones in the order of the candidates
        [[nodiscard]] std::vector<std::vector<std::string>> unreachable_snapshot() const;
    };
} // user_data

#endif //MHFU_APP_EXTRA_PROGRESS_H
