//
// What went wrong, without the words, which the window has.
//

#ifndef MHFU_APP_PROBLEM_H
#define MHFU_APP_PROBLEM_H

#include <string>
#include <utility>

namespace notices {
    enum class problem_kind {
        game_data_damaged, game_data_cannot_open, game_data_in_use, game_data_cannot_write, game_data_cannot_read,
        saved_data_damaged, saved_data_cannot_open, saved_data_in_use, saved_data_cannot_write, saved_data_cannot_read,
        disk_full, iso_cannot_open, not_iso, not_fucomplete, import_failed, save_cannot_read, search_failed
    };

    class problem {
    private:
        problem_kind kind;
        // importing the game data again helps
        bool import_helps;
        // the technical text
        std::string details;

    public:
        problem(const problem_kind kind, const bool import_helps, std::string details) : kind(kind), import_helps(import_helps), details(std::move(details)) {
        }

        [[nodiscard]] problem_kind get_kind() const {
            return kind;
        }

        [[nodiscard]] bool does_import_help() const {
            return import_helps;
        }

        [[nodiscard]] const std::string& get_details() const {
            return details;
        }

        bool operator==(const problem&) const = default;
    };
}

#endif //MHFU_APP_PROBLEM_H
