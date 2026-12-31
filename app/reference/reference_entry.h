//
// One name in a list of the reference.
//

#ifndef MHFU_APP_REFERENCE_ENTRY_H
#define MHFU_APP_REFERENCE_ENTRY_H

#include <optional>
#include <string>
#include <utility>

#include "common/string_tools.h"
#include "guide_rank.h"
#include "reference_subject.h"

namespace user_data {
    class reference_entry {
    private:
        //// these fields cannot be changed
        reference_subject subject;
        std::string name;
        std::string folded_name;
        std::optional<guide_rank> rank;
        ////

    public:
        reference_entry(const reference_subject& subject, std::string name, const std::optional<guide_rank> rank = std::nullopt)
            : subject(subject), name(std::move(name)), folded_name(util::string_tools::fold_case(this->name)), rank(rank) {
        }

        [[nodiscard]] const reference_subject& get_subject() const {
            return subject;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // to find it without regard to case
        [[nodiscard]] const std::string& get_folded_name() const {
            return folded_name;
        }

        // nothing for what is the same in every rank
        [[nodiscard]] std::optional<guide_rank> get_rank() const {
            return rank;
        }
    };
} // user_data

#endif //MHFU_APP_REFERENCE_ENTRY_H
