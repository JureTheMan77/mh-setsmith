//
// One recipe of the smithy and what makes the smithy show it.
//

#ifndef MHFU_APP_SMITHY_RECIPE_H
#define MHFU_APP_SMITHY_RECIPE_H

#include <utility>
#include <vector>

#include "data_structures/material_amount.h"
#include "data_structures/step_kind.h"

namespace user_data {
    enum class smithy_rule {
        keys, // once every key material was obtained
        always,
        last_quest // once common::LAST_QUEST is done
    };

    class smithy_recipe {
    private:
        //// these fields cannot be changed
        std::vector<data_structures::material_amount> materials;
        std::vector<int> keys; // the item ids of the key materials, empty but for the rule keys
        smithy_rule rule;
        data_structures::step_kind kind;
        ////

    public:
        smithy_recipe(std::vector<data_structures::material_amount> materials, std::vector<int> keys, const smithy_rule rule, const data_structures::step_kind kind)
            : materials(std::move(materials)), keys(std::move(keys)), rule(rule), kind(kind) {
        }

        [[nodiscard]] const std::vector<data_structures::material_amount>& get_materials() const {
            return materials;
        }

        [[nodiscard]] const std::vector<int>& get_keys() const {
            return keys;
        }

        [[nodiscard]] smithy_rule get_rule() const {
            return rule;
        }

        // forge or ticket
        [[nodiscard]] data_structures::step_kind get_kind() const {
            return kind;
        }
    };
} // user_data

#endif //MHFU_APP_SMITHY_RECIPE_H
