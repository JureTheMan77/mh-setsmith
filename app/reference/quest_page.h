//
// Everything the reference tells of a quest.
//

#ifndef MHFU_APP_QUEST_PAGE_H
#define MHFU_APP_QUEST_PAGE_H

#include <optional>
#include <utility>
#include <vector>

#include "gather_change.h"
#include "quest_creature.h"
#include "quest_reward.h"
#include "quest_sign.h"
#include "quest_target.h"
#include "quest_terms.h"
#include "quest_texts.h"
#include "quest_type.h"
#include "supply_row.h"

namespace user_data {
    class quest_page {
    private:
        //// these fields cannot be changed
        int id;
        quest_sign sign;
        quest_type type;
        quest_texts texts;
        quest_terms terms;
        std::vector<quest_reward> rewards;
        std::vector<supply_row> supplies;
        std::vector<quest_creature> creatures;
        std::vector<quest_target> targets;
        int zone_id;
        std::vector<gather_change> changes;
        std::optional<int> clear_bit;
        ////

    public:
        quest_page(const int id, quest_sign sign, const quest_type type, quest_texts texts, quest_terms terms, std::vector<quest_reward> rewards, std::vector<supply_row> supplies, std::vector<quest_creature> creatures, std::vector<quest_target> targets, const int zone_id, std::vector<gather_change> changes, const std::optional<int> clear_bit)
            : id(id), sign(std::move(sign)), type(type), texts(std::move(texts)), terms(std::move(terms)), rewards(std::move(rewards)), supplies(std::move(supplies)), creatures(std::move(creatures)), targets(std::move(targets)), zone_id(zone_id), changes(std::move(changes)), clear_bit(clear_bit) {
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] const quest_sign& get_sign() const {
            return sign;
        }

        [[nodiscard]] quest_type get_type() const {
            return type;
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

        // what the hunter has to slay or capture, empty when only items or the time count
        [[nodiscard]] const std::vector<quest_target>& get_targets() const {
            return targets;
        }

        // MAP.ID
        [[nodiscard]] int get_zone_id() const {
            return zone_id;
        }

        // the points that give something else here than in the other quests of the rank
        [[nodiscard]] const std::vector<gather_change>& get_changes() const {
            return changes;
        }

        // of the save, see user_data::hunter_progress; nothing for an event or a challenge
        [[nodiscard]] std::optional<int> get_clear_bit() const {
            return clear_bit;
        }
    };
} // user_data

#endif //MHFU_APP_QUEST_PAGE_H
