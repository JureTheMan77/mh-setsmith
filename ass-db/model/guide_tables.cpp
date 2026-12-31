#include "guide_tables.h"

#include <format>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

#include "common/string_tools.h"

namespace {
    using model::value;

    // every different list of chances once
    class chance_lists {
    private:
        std::map<game::chance_list, int> ids;
        model::table lists = {"CHANCE_LIST", {"ID"}, {}};
        model::table items = {"CHANCE_LIST_ITEM", {"LIST_ID", "POSITION", "ITEM_ID", "AMOUNT", "CHANCE"}, {}};

    public:
        [[nodiscard]] value id_of(const game::chance_list& list) {
            const auto [found, added] = ids.emplace(list, static_cast<int>(ids.size()) + 1);
            const value id = value::number(found->second);
            if (added) {
                lists.rows.push_back({id});
                long long position = 0;
                for (const game::chance_item& one : list) {
                    items.rows.push_back({id, value::number(position++), value::number(one.item_index), value::number(one.amount), value::number(one.chance)});
                }
            }
            return id;
        }

        void hand_over(std::vector<model::table>& out) {
            out.push_back(std::move(lists));
            out.push_back(std::move(items));
        }
    };

    std::string rank_name(const game::guide_rank rank) {
        switch (rank) {
            case game::guide_rank::first: return "first";
            case game::guide_rank::low: return "low";
            case game::guide_rank::high: return "high";
            case game::guide_rank::g: return "g";
            case game::guide_rank::treasure: return "treasure";
            case game::guide_rank::training: return "training";
        }
        throw std::logic_error("A rank without a name");
    }

    std::string giver_name(const game::quest_giver giver) {
        switch (giver) {
            case game::quest_giver::village: return "village";
            case game::quest_giver::nekoht: return "nekoht";
            case game::quest_giver::guild: return "guild";
            case game::quest_giver::event: return "event";
            case game::quest_giver::challenge: return "challenge";
            case game::quest_giver::treasure: return "treasure";
            case game::quest_giver::training: return "training";
        }
        throw std::logic_error("A giver of quests without a name");
    }

    std::string kind_name(const game::reward_kind kind) {
        switch (kind) {
            case game::reward_kind::main: return "main";
            case game::reward_kind::extra: return "extra";
            case game::reward_kind::slain: return "slain";
            case game::reward_kind::hunted: return "hunted";
            case game::reward_kind::minutes: return "minutes";
            case game::reward_kind::points: return "points";
        }
        throw std::logic_error("A kind of reward without a name");
    }

    // the lists of the game repeat some quests
    std::map<int, const game::quest*> quests_by_id(const game::data& from_game) {
        std::map<int, const game::quest*> out;
        for (const std::vector<game::quest>* const list : {&from_game.quests, &from_game.event_quests}) {
            for (const game::quest& quest : *list) {
                const auto [found, added] = out.emplace(quest.id, &quest);
                if (!added && found->second->name != quest.name) {
                    throw std::runtime_error(std::format("The quest {} is called both {} and {}", quest.id, found->second->name, quest.name));
                }
                if (!util::string_tools::is_valid_utf8(quest.name)) {
                    throw std::runtime_error(std::format("The name of quest {} is not valid UTF-8", quest.id));
                }
            }
        }
        return out;
    }

    void add_quests(const game::data& from_game, chance_lists& lists, std::vector<model::table>& out) {
        model::table quests = {"QUESTS", {"ID", "NAME", "GIVER", "RANK", "STARS", "MAP_ID", "GOAL", "FAILURE", "DESCRIPTION", "CLIENT", "FEE", "REWARD", "PENALTY", "FRAMES", "REQUIREMENT"}, {}};
        model::table rewards = {"QUEST_REWARD", {"QUEST_ID", "POSITION", "KIND", "CONDITION", "LIST_ID"}, {}};
        model::table supplies = {"QUEST_SUPPLY", {"QUEST_ID", "POSITION", "ITEM_ID", "AMOUNT"}, {}};
        for (const auto& [number, quest] : quests_by_id(from_game)) {
            const value id = value::number(number);
            quests.rows.push_back({id, value::text(util::string_tools::trim(quest->name)), value::text(giver_name(quest->giver)), value::text(rank_name(quest->rank)), value::number(quest->stars),
                                   value::number(quest->map), value::text(quest->goal), value::text(quest->failure), value::text(quest->description), value::text(quest->client), value::number(quest->fee),
                                   value::number(quest->reward), value::number(quest->penalty), value::number(quest->frames), quest->requirement.empty() ? value::null() : value::text(quest->requirement)});
            long long position = 0;
            for (const game::quest_reward& reward : quest->rewards) {
                rewards.rows.push_back({id, value::number(position++), value::text(kind_name(reward.kind)), reward.condition == 0 ? value::null() : value::number(reward.condition), lists.id_of(reward.list)});
            }
            position = 0;
            for (const game::supply& supply : quest->supplies) {
                supplies.rows.push_back({id, value::number(position++), value::number(supply.item_index), value::number(supply.amount)});
            }
        }
        for (model::table* const one : {&quests, &rewards, &supplies}) {
            out.push_back(std::move(*one));
        }
    }
}

std::vector<model::table> model::guide_tables(const game::data& from_game) {
    chance_lists lists;
    std::vector<table> rest;
    add_quests(from_game, lists, rest);
    std::vector<table> out;
    lists.hand_over(out);
    for (table& one : rest) {
        out.push_back(std::move(one));
    }
    return out;
}
