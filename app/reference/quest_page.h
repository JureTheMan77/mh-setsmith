//
// Everything the reference tells of a quest.
//

#ifndef MHFU_APP_QUEST_PAGE_H
#define MHFU_APP_QUEST_PAGE_H

#include <utility>
#include <vector>

#include "quest_creature.h"
#include "quest_reward.h"
#include "quest_sign.h"
#include "quest_terms.h"
#include "quest_texts.h"
#include "supply_row.h"

namespace user_data {
    class quest_page {
    private:
        //// these fields cannot be changed
        int id;
        quest_sign sign;
        quest_texts texts;
        quest_terms terms;
        std::vector<quest_reward> rewards;
        std::vector<supply_row> supplies;
        std::vector<quest_creature> creatures;
        ////

    public:
        quest_page(const int id, quest_sign sign, quest_texts texts, quest_terms terms, std::vector<quest_reward> rewards, std::vector<supply_row> supplies, std::vector<quest_creature> creatures)
            : id(id), sign(std::move(sign)), texts(std::move(texts)), terms(std::move(terms)), rewards(std::move(rewards)), supplies(std::move(supplies)), creatures(std::move(creatures)) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const quest_sign& get_sign() const {
            return sign;
        }

        [[nodiscard]] const quest_texts& get_texts() const {
            return texts;
        }

        [[nodiscard]] const quest_terms& get_terms() const {
            return terms;
        }

        [[nodiscard]] const std::vector<quest_reward>& get_rewards() const {
            return rewards;
        }

        // in the box at the camp
        [[nodiscard]] const std::vector<supply_row>& get_supplies() const {
            return supplies;
        }

        // in the order of the quest, the large ones first
        [[nodiscard]] const std::vector<quest_creature>& get_creatures() const {
            return creatures;
        }
    };
} // user_data

#endif //MHFU_APP_QUEST_PAGE_H
