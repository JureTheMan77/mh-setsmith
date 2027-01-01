//
// What the reference tells of the game, read from the ISO in SETSMITH_ISO.
//

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "game/chance_list.h"
#include "game/event_quests.h"
#include "game/game_data.h"
#include "game/loaded_module.h"
#include "game/quest_content.h"
#include "game/quest_sheet.h"
#include "iso/data_bin.h"
#include "iso/iso_image.h"
#include "model/guide_tables.h"
#include "util/bytes.h"

namespace {
    constexpr int skipped = 77;
    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    template <typename T>
    void check_same(const T& found, const T& expected, const std::string& what) {
        check(found == expected, std::format("{}: {} and not {}", what, found, expected));
    }

    std::string error_of(const std::function<void()>& work) {
        try {
            work();
        }
        catch (const std::runtime_error& error) {
            return error.what();
        }
        return "";
    }

    struct world {
        const iso::iso_image& image;
        game::loaded_module eboot;
        game::data tables;

        [[nodiscard]] std::string subfile(const std::size_t number) const { return iso::data_bin::subfile(image, number); }

        [[nodiscard]] game::quest_words words() const { return {static_cast<int>(tables.item_names.size()), std::vector<std::string>(30, "Asks for something"), areas()}; }

        [[nodiscard]] std::map<int, int> areas() const {
            std::map<int, int> out;
            for (const game::map_sheet& map : tables.maps) {
                out.emplace(map.number, static_cast<int>(map.areas.size()));
            }
            return out;
        }

        [[nodiscard]] int item(const std::string& name) const {
            const auto found = std::ranges::find(tables.item_names, name);
            if (found == tables.item_names.end()) {
                throw std::runtime_error("no item " + name);
            }
            return static_cast<int>(found - tables.item_names.begin());
        }

        // the list of the game repeats some quests
        [[nodiscard]] std::map<int, game::quest> quests() const {
            std::map<int, game::quest> out;
            for (const game::quest& one : tables.quests) {
                out.emplace(one.id, one);
            }
            return out;
        }
    };

    void chances_must_add_up(const world&) {
        check(error_of([] { game::check_chances({{1, 1, 60}, {2, 1, 40}}, 3, "A list"); }).empty(), "a whole list is fine");
        check(error_of([] { game::check_chances({{1, 1, 60}, {2, 1, 39}}, 3, "A list"); }).contains("A list"), "99 percent are told by name");
        check(error_of([] { game::check_chances({{1, 1, 60}, {3, 1, 40}}, 3, "A list"); }).contains("A list"), "an item the game does not have is told");
        check(error_of([] { game::check_chances({{0, 1, 100}}, 3, "A list"); }).contains("A list"), "the empty item is told");
        check(error_of([] { game::check_chances({}, 3, "A list"); }).contains("A list"), "an empty list is told");
    }

    void item_fields(const world& game) {
        const auto of = [&](const std::string& name) { return game.tables.item_records.at(static_cast<std::size_t>(game.item(name))); };
        check(of("Rathalos Plate") == game::item_record{5, 99, 48500, 4850}, "Rathalos Plate");
        check(of("Potion") == game::item_record{1, 10, 66, 7}, "Potion");
        // as many points as the shop pays Zenny, and the game says so in the words on it
        check(of("Popo Tongue") == game::item_record{3, 99, 450, 45, 45}, "Popo Tongue");
        for (std::size_t item = 1; item < game.tables.item_names.size(); item++) {
            check_same(game.tables.item_records[item].pokke_points > 0, game.tables.item_descriptions[item].contains("(Account Item)"), game.tables.item_names[item] + " gives points");
        }
        check_same(game.tables.item_records.size(), game.tables.item_names.size(), "records of items");
    }

    void every_quest_is_read(const world& game) {
        std::map<game::guide_rank, int> ranks;
        std::set<game::chance_list> lists;
        std::size_t rewards = 0;
        std::size_t supplies = 0;
        for (const auto& [id, one] : game.quests()) {
            ranks[one.rank]++;
            rewards += one.rewards.size();
            supplies += one.supplies.size();
            for (const game::quest_reward& reward : one.rewards) {
                lists.insert(reward.list);
            }
        }
        using enum game::guide_rank;
        check(ranks == std::map<game::guide_rank, int>{{first, 21}, {low, 154}, {high, 135}, {g, 86}, {treasure, 7}, {training, 47}}, "quests by rank");
        check_same<std::size_t>(rewards, 747, "rewards");
        check_same<std::size_t>(lists.size(), 576, "different lists");
        check_same<std::size_t>(supplies, 7470, "supplies");
    }

    void every_reward_has_its_condition(const world& game) {
        using enum game::reward_kind;
        const std::map<int, game::quest> quests = game.quests();
        const auto conditions_of = [&](const int id) {
            std::vector<std::pair<game::reward_kind, int>> out;
            for (const game::quest_reward& one : quests.at(id).rewards) {
                out.emplace_back(one.kind, one.condition);
            }
            return out;
        };
        check(conditions_of(10104) == std::vector<std::pair<game::reward_kind, int>>{{main, 0}}, "a quest with one reward");
        check(std::ranges::contains(conditions_of(3230), std::pair(slain, 0)), "Legendary Black Dragon pays for the kill");
        const auto horde = conditions_of(1220);
        for (const int count : {2, 4, 6, 8, 10}) {
            check(std::ranges::contains(horde, std::pair(hunted, count)), std::format("A Horde of Congalalas pays for {}", count));
        }
        check(std::ranges::contains(conditions_of(22001), std::pair(minutes, 5)) && std::ranges::contains(conditions_of(22006), std::pair(minutes, 15)), "exercises pay for speed");
        const auto treasure = conditions_of(4001);
        check(std::ranges::contains(treasure, std::pair(points, 2000)) && std::ranges::contains(treasure, std::pair(points, 30000)), "Treasure in the Mountains! pays for points");
        check(std::ranges::contains(conditions_of(4007), std::pair(points, 50000)), "every treasure hunt has its own points");
    }

    void every_quest_has_its_giver(const world& game) {
        using enum game::quest_giver;
        std::map<game::quest_giver, int> givers;
        std::set<std::tuple<game::quest_giver, int, game::guide_rank>> stars;
        for (const auto& [id, one] : game.quests()) {
            givers[one.giver]++;
            stars.emplace(one.giver, one.stars, one.rank);
        }
        check(givers == std::map<game::quest_giver, int>{{village, 89}, {nekoht, 59}, {guild, 248}, {treasure, 7}, {training, 47}}, "quests by giver");
        for (const auto& [giver, count, rank] : stars) {
            using enum game::guide_rank;
            const auto say = [&] { return std::format("giver {} with {} stars at rank {}", std::to_underlying(giver), count, std::to_underlying(rank)); };
            if (giver == guild) {
                check(rank == (count <= 2 ? first : count <= 5 ? low : count <= 8 ? high : g) && count >= 1 && count <= 11, say());
            }
            if (giver == village) {
                check(count >= 1 && count <= 6, say());
            }
            if (giver == nekoht) {
                check(count >= 7 && count <= 9, say());
            }
        }
        const std::map<int, game::quest> quests = game.quests();
        check(quests.at(108).name == "Eliminate the Rathalos!" && quests.at(108).giver == guild && quests.at(108).stars == 2, "a quest of the guild with a low number");
        check(quests.at(10004).giver == village && quests.at(10511).giver == village && quests.at(11001).giver == nekoht && quests.at(11226).giver == nekoht, "the ends of the village");
    }

    // as 0x09A83630 names them
    void every_quest_has_its_type(const world& game) {
        using enum game::quest_type;
        std::map<game::quest_type, int> types;
        for (const auto& [id, one] : game.quests()) {
            types[one.type]++;
            check((one.type == epic) == one.goal.starts_with("Hunt all of the"), std::format("whether quest {} is an epic hunt", id));
            check((one.type == treasure) == (one.giver == game::quest_giver::treasure), std::format("whether quest {} is a treasure hunt", id));
        }
        check(types == std::map<game::quest_type, int>{{slaying, 132}, {gathering, 53}, {hunting, 223}, {special, 6}, {treasure, 7}, {epic, 29}}, "quests by type");
        const std::map<int, game::quest> quests = game.quests();
        check(quests.at(10104).type == hunting && quests.at(3009).type == hunting && quests.at(4001).type == treasure, "quests with a known type");
    }

    void a_quest_as_the_game_shows_it(const world& game) {
        const game::quest one = game.quests().at(10104);
        check(one.name == "The Carnivorous Leader" && one.stars == 2 && one.map == 11, "The Carnivorous Leader");
        check(one.goal == "Hunt the Giadrome" && one.client == "Pokke Village Chief" && one.failure == "Reward Zero\nTime Over" && one.description.starts_with("It seems that I can trust\nyou"), "its texts");
        check(one.fee == 150 && one.reward == 900 && one.penalty == 300 && one.frames == 90000, "its money and time");
        check(one.requirement.empty(), "it asks for nothing");
        const game::chance_list& list = one.rewards.front().list;
        check(list.size() == 8 && list.front() == game::chance_item{game.item("Giadrome Claw"), 1, 1} && std::ranges::contains(list, game::chance_item{game.item("Screamer"), 2, 28}), "its reward");
        check(one.supplies.size() == 15 && one.supplies.front() == game::supply{game.item("Map"), 1} && std::ranges::contains(one.supplies, game::supply{game.item("Poison Coating"), 15}), "its supplies");
        check(game.quests().at(2001).requirement == "HR 4 Or Above Only", "a quest of high rank asks for the hunter rank");
        check(game.quests().at(4001).requirement == "Quest for two hunters or\nless. No personal items.", "a treasure hunt asks for more");
    }

    void event_quests_are_read(const world& game) {
        std::map<std::pair<game::quest_giver, game::guide_rank>, int> kinds;
        std::size_t rewards = 0;
        std::set<int> in_events;
        const game::quest* rumble = nullptr;
        for (const game::quest& one : game.tables.event_quests) {
            kinds[{one.giver, one.rank}]++;
            rewards += one.rewards.size();
            if (one.id == 60007) {
                rumble = &one;
            }
            for (const game::quest_reward& reward : one.rewards) {
                for (const game::chance_item& item : reward.list) {
                    in_events.insert(item.item_index);
                }
            }
        }
        using enum game::guide_rank;
        const std::map<std::pair<game::quest_giver, game::guide_rank>, int> expected{{{game::quest_giver::event, low}, 3}, {{game::quest_giver::event, high}, 6}, {{game::quest_giver::event, g}, 29}, {{game::quest_giver::challenge, training}, 14}};
        check(kinds == expected, "event quests by rank");
        check_same<std::size_t>(rewards, 116, "rewards of event quests");
        check(rumble != nullptr && rumble->name == "JUMP: Red Rumble Roundup" && rumble->stars == 10 && rumble->client == "Pirate First Mate", "JUMP: Red Rumble Roundup");
        const int ticket = game.item("Pirate J Ticket");
        check(in_events.contains(ticket), "an event quest gives the Pirate J Ticket");
        for (const game::quest& one : game.tables.quests) {
            check(one.id < 60000 && std::ranges::none_of(one.rewards, [&](const game::quest_reward& reward) { return std::ranges::contains(reward.list, ticket, &game::chance_item::item_index); }), std::format("quest {} is no event", one.id));
        }
    }

    void missing_event_quests_are_told(const world& game) {
        const std::string whole = game.subfile(game::event_subfile);
        const auto read = [&](const std::string& file) {
            return error_of([&] { (void)game::read_event_quests(game.eboot, [&](const std::size_t number) { return number == game::event_subfile ? file : game.subfile(number); }, game.words()); });
        };
        check(read(whole).empty(), "the events of the game are read");
        check(read("").contains(std::to_string(game::event_subfile)), "a file without events is told by its number");
        const std::size_t table = whole.find("EventQstTbl");
        check(read(whole.substr(0, table + 9000)).contains(std::to_string(game::event_subfile)), "cut off events are told");
        // another version of the program could have more of them
        std::string longer = whole;
        const std::size_t last = table + 48 + 38 * 8880;
        longer.resize(std::max(longer.size(), last + 8880));
        longer.replace(last, 4, "\x20\x00\x00\x00", 4);
        check(read(longer).contains("more than 38"), "more events are told");
    }

    void a_broken_quest_names_itself(const world& game) {
        const game::quest_words words = game.words();
        const std::string open = game::open_quest(game.eboot, 10104, game.subfile(game::quest_subfile_of(game.eboot, 10104)));
        check(error_of([&] { (void)game::read_quest_sheet(game.eboot, open, 10104, words); }).empty(), "the quest is fine");
        check(error_of([&] { (void)game::read_quest_sheet(game.eboot, open.substr(0, open.size() / 4), 10104, words); }).contains("10104"), "a cut off file is told");
        std::string astray = open;
        astray.replace(0x0C, 4, "\xFF\xFF\xFF\x7F");
        check(error_of([&] { (void)game::read_quest_sheet(game.eboot, astray, 10104, words); }).contains("10104"), "a pointer past the end is told");
        check(error_of([&] { (void)game::read_quest_sheet(game.eboot, open, 10104, {3, words.requirements, words.areas}); }).contains("10104"), "an item the game does not have is told");
    }

    const game::creature& creature_called(const world& game, const std::string& name) {
        const auto found = std::ranges::find(game.tables.creatures, name, &game::creature::name);
        if (found == game.tables.creatures.end()) {
            throw std::runtime_error("no creature " + name);
        }
        return *found;
    }

    // every quest once, the events too
    std::vector<game::quest> all_quests(const world& game) {
        std::vector<game::quest> out;
        for (const auto& [id, one] : game.quests()) {
            out.push_back(one);
        }
        out.append_range(game.tables.event_quests);
        return out;
    }

    void rathalos_tail_as_the_game_has_it(const world& game) {
        const int kind = creature_called(game, "Rathalos").kind;
        const auto chance_of = [&](const game::guide_rank rank, const game::carve_place place, const std::string& item) {
            int out = 0;
            for (const game::carve& one : game.tables.carves) {
                if (one.kind == kind && one.rank == rank && one.place == place) {
                    for (const game::chance_item& given : one.list) {
                        out += given.item_index == game.item(item) ? given.chance : 0;
                    }
                }
            }
            return out;
        };
        using enum game::guide_rank;
        using enum game::carve_place;
        check_same(chance_of(low, tail, "Rathalos Plate"), 3, "Plate from a tail of low rank");
        check_same(chance_of(high, tail, "Rathalos Plate"), 12, "Plate from a tail of high rank");
        check_same(chance_of(high, tail, "Rathalos Ruby"), 2, "Ruby from a tail of high rank");
        check_same(chance_of(g, tail, "HvnlyRathalosScl"), 2, "Scale from a tail of G rank");
        check_same(chance_of(first, tail, "Rathalos Plate"), 0, "Plate from a tail of the first quests");
        check_same(chance_of(low, dropped, "Wyvern Tears"), 74, "Tears dropped in low rank");
        // 156 of the table, one of Yama Tsukami and three of the Congalalas in every rank
        check_same(std::ranges::count(game.tables.carves, dropped, &game::carve::place), std::ptrdiff_t{156 + 1 + 24}, "dropped lists");
        for (const game::carve& one : game.tables.carves) {
            check(one.kind != kind || one.times == (one.place == body ? 3 : 1), std::format("Rathalos is carved {} times at {}", one.times, std::to_underlying(one.place)));
        }
    }

    // the lists the monsters choose in their own code, the table of the game does not name them
    void the_monsters_choose_carves_too(const world& game) {
        using enum game::guide_rank;
        using enum game::carve_place;
        const auto carved = [&](const std::string& name, const game::guide_rank rank, const game::carve_place place, const int number = 0) {
            const int kind = creature_called(game, name).kind;
            const auto found = std::ranges::find_if(game.tables.carves, [&](const game::carve& one) { return one.kind == kind && one.rank == rank && one.place == place && one.number == number; });
            check(found != game.tables.carves.end(), std::format("{} gives nothing at {}", name, std::to_underlying(place)));
            return found == game.tables.carves.end() ? game::carve{} : *found;
        };
        const auto gives = [&](const game::carve& from, const int times, const std::string& item, const int chance) {
            check_same(from.times, times, item + ", how often");
            check(std::ranges::any_of(from.list, [&](const game::chance_item& one) { return one.item_index == game.item(item) && one.chance == chance; }), std::format("{} at {} %", item, chance));
        };
        // three places of three carves
        gives(carved("Fatalis", high, body), 9, "Fatalis Shell", 50);
        gives(carved("Fatalis", g, body), 9, "HardFatalisHorn", 8);
        gives(carved("Crimson Fatalis", high, body), 9, "Fatalis CrmsnScl", 34);
        gives(carved("Crimson Fatalis", g, body), 9, "HvyFatalisCrmShl", 23);
        gives(carved("White Fatalis", high, body), 9, "Wht Fatalis Scl", 31);
        gives(carved("White Fatalis", g, body), 9, "HrdWhtFatlisHorn", 3);
        gives(carved("Lao-Shan Lung", low, body), 9, "Lao-Shan's Scale", 58);
        gives(carved("Lao-Shan Lung", low, back), 3, "Dragon Herb", 25);
        gives(carved("Ash Lao-Shan Lung", high, body), 9, "Azure LaoS Shell", 38);
        gives(carved("Ash Lao-Shan Lung", high, back), 3, "Eldr Dragon Bone", 35);
        gives(carved("Ash Lao-Shan Lung", g, body), 9, "Lao-ShanHvnlyScl", 3);
        gives(carved("Ash Lao-Shan Lung", g, back), 3, "BigEDragonBone", 35);
        gives(carved("Shen Gaoren", low, body), 5, "Gaoren Shell", 52);
        gives(carved("Shen Gaoren", low, back), 3, "Lao-Shan's Scale", 35);
        gives(carved("Shen Gaoren", high, body), 5, "Gaoren Carapace", 52);
        gives(carved("Shen Gaoren", high, back), 3, "Lao-ShanCarapace", 25);
        gives(carved("Shen Gaoren", g, body), 5, "HvnlyGaorenShell", 5);
        gives(carved("Shen Gaoren", g, back), 3, "Lao-Shan'sHvyShl", 20);
        gives(carved("Yama Tsukami", g, body), 5, "YamaTsukamiFluid", 34);
        gives(carved("Yama Tsukami", g, back), 99, "Dragon Treasure", 30);
        gives(carved("Yama Tsukami", g, dropped), 1, "Anc Drgn Treasre", 45);
        // these two are carved while they play dead
        gives(carved("Gypceros", low, feigned), 3, "Rubbery Hide+", 30);
        gives(carved("Gypceros", g, feigned), 3, "Wyvern Sobs", 25);
        gives(carved("Purple Gypceros", high, feigned), 3, "Pur Gypceros Wng", 30);
        gives(carved("Purple Gypceros", g, feigned), 3, "HrdPuGypcerosWng", 30);
        // three kinds of dung
        gives(carved("Congalala", low, dropped, 1), 1, "Brute Bone", 10);
        gives(carved("Congalala", high, dropped, 2), 1, "Nitroshroom", 10);
        gives(carved("Congalala", g, dropped, 3), 1, "Purecrystal", 1);
        gives(carved("Emerald Congalala", g, dropped, 2), 1, "Dragon Toadstool", 10);
    }

    // so that a monster without them does not stay unnoticed
    void every_large_monster_is_carved(const world& game) {
        std::set<std::pair<int, game::guide_rank>> bodies;
        for (const game::carve& one : game.tables.carves) {
            if (one.place == game::carve_place::body) {
                bodies.emplace(one.kind, one.rank);
            }
        }
        for (const game::quest& quest : all_quests(game)) {
            for (const game::quest_creature& one : quest.creatures) {
                const auto creature = std::ranges::find(game.tables.creatures, one.kind, &game::creature::kind);
                check(!creature->large || bodies.contains({one.kind, quest.rank}), std::format("{} of quest {} is not carved", creature->name, quest.id));
            }
        }
    }

    void no_filler_is_a_source(const world& game) {
        std::map<int, std::set<game::guide_rank>> lived;
        for (const game::quest& quest : all_quests(game)) {
            for (const game::quest_creature& one : quest.creatures) {
                lived[one.kind].insert(quest.rank);
            }
        }
        const std::set<int> fillers{game.item("Dung"), game.item("－－－－－－")};
        const auto check_list = [&](const int kind, const game::guide_rank rank, const game::chance_list& list, const std::string& what) {
            check(lived.contains(kind) && lived.at(kind).contains(rank), std::format("{} of monster {} at rank {}, where nobody meets it", what, kind, std::to_underlying(rank)));
            // a Blangonga also drops real Dung, among other things
            check(list.size() > 1 || !fillers.contains(list.front().item_index), std::format("{} of monster {} is a filler", what, kind));
        };
        std::set<std::tuple<int, game::guide_rank, game::carve_place, int>> carves;
        for (const game::carve& one : game.tables.carves) {
            check_list(one.kind, one.rank, one.list, "a carve");
            check(carves.emplace(one.kind, one.rank, one.place, one.number).second, "one list for every place");
        }
        std::set<std::tuple<int, game::guide_rank, std::optional<int>>> rewards;
        for (const game::creature_reward& one : game.tables.creature_rewards) {
            check_list(one.kind, one.rank, one.list, "a reward");
            check(rewards.emplace(one.kind, one.rank, one.broken).second && one.broken.has_value() == one.part.has_value(), "one list for every break");
        }
        const int kirin = creature_called(game, "Kirin").kind;
        check(std::ranges::none_of(game.tables.creature_rewards, [&](const game::creature_reward& one) { return one.kind == kirin && one.broken; }), "nothing of Kirin breaks");
        const auto pays = [&](const std::string& name, const int part, const std::string& item) {
            const int kind = creature_called(game, name).kind;
            return std::ranges::any_of(game.tables.creature_rewards, [&](const game::creature_reward& one) { return one.kind == kind && one.part == part && std::ranges::contains(one.list, game.item(item), &game::chance_item::item_index); });
        };
        check(pays("Rajang", 4, "Rajang Tail") && pays("Rajang", 0, "Rajang Horn"), "the tail and the horns of Rajang");
        check(std::ranges::none_of(game.tables.creature_rewards, [&](const game::creature_reward& one) { return one.kind == 89 && one.broken; }), "the second Rajang breaks nothing");
    }

    void monsters_break(const world& game) {
        using game::attack_kind;
        const auto one_of = [&](const std::string& name, const std::optional<int> number) {
            const std::vector<game::creature_break>& all = creature_called(game, name).breaks;
            const auto found = std::ranges::find(all, number, &game::creature_break::number);
            return found == all.end() ? std::nullopt : std::optional(*found);
        };
        const auto is = [&](const std::string& name, const std::optional<int> number, const game::creature_break& wanted) {
            check(one_of(name, number) == wanted, std::format("break {} of {}", number.value_or(-1), name));
        };
        is("Rathian", 1, {.number = 1, .part = 0, .times = 2});
        is("Azure Rathalos", 2, {.number = 2, .part = 5, .times = 1});
        is("Rathian", std::nullopt, {.number = std::nullopt, .part = 4, .times = 1, .needs = {attack_kind::cut}, .falls_off = true});
        is("Tigrex", std::nullopt, {.number = std::nullopt, .part = 4, .times = 1, .needs = {attack_kind::cut}, .falls_off = true});
        // the shell only by blows, both claws
        is("Daimyo Hermitaur", 1, {.number = 1, .part = 2, .times = 2, .needs = {attack_kind::impact}});
        is("Plum D.Hermitaur", 2, {.number = 2, .part = 4, .times = 2, .all_of_them = true});
        is("Shogun Ceanataur", 4, {.number = 4, .part = 4, .times = 1});
        is("Blangonga", 1, {.number = 1, .part = 0, .times = 1, .needs = {attack_kind::fire}});
        is("Copper Blangonga", 1, {.number = 1, .part = 0, .times = 1, .needs = {attack_kind::ice}});
        is("Blangonga", 2, {.number = 2, .part = 4, .times = 1, .needs = {attack_kind::cut}});
        is("Rajang", 2, {.number = 2, .part = 4, .times = 1, .needs = {attack_kind::cut, attack_kind::ice}, .falls_off = true});
        is("Shen Gaoren", 1, {.number = 1, .part = 3, .times = 2, .all_of_them = true});
        is("Teostra", 0, {.number = 0, .part = 0, .times = 2, .needs = {attack_kind::dragon}, .below = 60});
        is("Kushala Daora", 0, {.number = 0, .part = 0, .times = 2, .below = 60});
        is("Akantor", 2, {.number = 2, .part = 2, .times = 2, .needs = {attack_kind::impact}});
        is("Ukanlos", 1, {.number = 1, .part = 0, .times = 4, .below = 50});
        is("Fatalis", 3, {.number = 3, .part = 5, .times = 5});
        is("Yian Garuga", 3, {.number = 3, .part = 2, .times = 2});
        check(!one_of("Blangonga", std::nullopt) && !one_of("Cephadrome", std::nullopt) && !one_of("Kirin", 0), "what does not break");
        for (const game::creature& one : game.tables.creatures) {
            check(one.large || one.breaks.empty(), "nothing of the small ones breaks");
            check(std::ranges::all_of(one.breaks, [&](const game::creature_break& other) { return std::ranges::contains(one.parts, other.part, &game::creature_part::number); }), std::format("a part of {} breaks that nothing can hit", one.name));
        }
        for (const game::creature_reward& one : game.tables.creature_rewards) {
            const auto creature = std::ranges::find(game.tables.creatures, one.kind, &game::creature::kind);
            check(!one.broken || one_of(creature->name, one.broken).transform([](const game::creature_break& other) { return other.part; }) == one.part, std::format("a reward of {} for a part that does not break", creature->name));
        }
    }

    // 10104, 10302, 10501 and 3233 are proven in the game, without their bit CLEAR!! is gone
    void every_quest_of_the_disc_can_be_cleared(const world& game) {
        const auto bit_of = [&](const int id) { return std::ranges::find(game.tables.quests, id, &game::quest::id)->clear_bit; };
        check(bit_of(10104) == 287 && bit_of(10302) == 321 && bit_of(10501) == 360 && bit_of(3233) == 264, "the bits of the known quests");
        std::map<int, int> owners;
        for (const game::quest& one : game.tables.quests) {
            // some are in two lists of the game
            check(one.clear_bit && owners.emplace(*one.clear_bit, one.id).first->second == one.id, std::format("quest {} has a bit of its own", one.id));
        }
        check(std::ranges::none_of(game.tables.event_quests, [](const game::quest& one) { return one.clear_bit.has_value(); }), "the game does not note the events");
    }

    const game::map_sheet& map_called(const world& game, const std::string& name) {
        return *std::ranges::find(game.tables.maps, name, &game::map_sheet::name);
    }

    void the_card_of_a_quest_is_read(const world& game) {
        const auto monsters_of = [&](const int id) { return std::ranges::find(game.tables.quests, id, &game::quest::id)->monsters; };
        check(monsters_of(10104) == "Giadrome\nGiaprey" && monsters_of(3009) == "2 Hypnocatrices", "the monsters as the card names them");
        std::set<std::string> names;
        for (const game::card_picture& one : game.tables.card_pictures) {
            check(names.insert(one.name).second, one.name + " is there once");
            const auto [width, height] = one.name == "parchment" ? std::pair(132, 128) : one.name.starts_with("zone_") ? std::pair(64, 64) : std::pair(22, 22);
            check(one.image.width == width && one.image.height == height && one.image.pixels.size() == static_cast<std::size_t>(4 * width * height), "the size of " + one.name);
        }
        for (const game::map_sheet& map : game.tables.maps) {
            check(names.contains(std::format("zone_{}", map.sign)), "the sign of " + map.name);
        }
        // 6 types, the hunts have two by turns, and 13 zones
        check(names.size() == 1 + 6 + 13 && names.contains("hunting") && names.contains("hunting_other") && names.contains("treasure"), "the pictures of the cards");
        const auto sign_of = [&](const std::string& name) { return map_called(game, name).sign; };
        check(sign_of("SnwyMntains(Day)") == 423 && sign_of("SnwMntains(Nght)") == 423 && sign_of("Swamp(Day)") != 423, "the same mountains by day and night");
    }

    void every_creature_is_read(const world& game) {
        std::set<int> large;
        std::set<int> small;
        for (const game::creature& one : game.tables.creatures) {
            (one.large ? large : small).insert(one.kind);
            check(!one.parts.empty() && !one.name.empty(), std::format("monster {} can be hit", one.kind));
        }
        check(small == std::set<int>{3, 4, 5, 9, 12, 13, 16, 19, 23, 24, 25, 30, 34, 35, 56, 57, 61, 62, 63, 66, 69, 70, 73}, "the small monsters");
        check_same<std::size_t>(large.size(), 60, "large monsters");
        for (const game::monster& one : game.tables.monsters) {
            const game::creature& same = creature_called(game, one.name);
            check(same.kind == one.kind && same.icon == one.icon && same.large, one.name + " is the same twice");
            for (const auto& [number, part] : same.parts) {
                check(part == one.parts.at(static_cast<std::size_t>(number)), std::format("part {} of {}", number, one.name));
            }
        }
        // the subspecies are not in the list of the game
        const std::map<std::string, std::string> types{{"Yian Kut-Ku", "Bird Wyvern"}, {"Yian Garuga", "Bird Wyvern"}, {"Rathalos", "Flying Wyvern"}, {"Gold Rathian", "Flying Wyvern"}, {"Rajang", "Pelagus"}, {"Green Plesioth", "Piscine Wyvern"},
                                                       {"Plum D.Hermitaur", "Carapaceon"}, {"White Fatalis", "Elder Dragon"}, {"Kirin", "Elder Dragon"}, {"Felyne", "Lynian"}, {"Popo", "Herbivore"}, {"Vespoid", "Neopteron"}};
        for (const auto& [name, type] : types) {
            check(creature_called(game, name).type == type, std::format("{} is a {}", name, creature_called(game, name).type));
        }
        for (const int kind : small) {
            check(std::ranges::contains(game.tables.icons, std::format("monster_{}", std::ranges::find(game.tables.creatures, kind, &game::creature::kind)->icon), &game::icon::name), std::format("the picture of monster {}", kind));
        }
        const auto numbers_of = [&](const std::string& name) {
            std::vector<int> out;
            for (const game::creature_part& one : creature_called(game, name).parts) {
                out.push_back(one.number);
            }
            return out;
        };
        check(numbers_of("Genprey") == std::vector{0} && numbers_of("Popo") == std::vector{0}, "a part that lets everything through is one");
        check(numbers_of("Cephalos") == std::vector{0, 1, 2, 3, 4, 5, 6} && numbers_of("Remobra") == std::vector{0, 1, 2} && numbers_of("Blango") == std::vector{0}, "parts of small monsters");
    }

    void every_quest_places_its_creatures(const world& game) {
        std::map<int, std::set<std::pair<game::guide_rank, int>>> healths;
        std::size_t large = 0;
        for (const game::quest& quest : all_quests(game)) {
            for (const game::quest_creature& one : quest.creatures) {
                const auto known = std::ranges::find(game.tables.creatures, one.kind, &game::creature::kind);
                check(known != game.tables.creatures.end() && one.area >= 0 && one.area < 20 && one.health > 0, std::format("quest {} has monster {}", quest.id, one.kind));
                large += known->large ? 1 : 0;
                healths[one.kind].emplace(quest.rank, one.health);
            }
        }
        check(large > 500, "large monsters in the quests");
        // the median of the fights lies among them
        for (const game::monster& monster : game.tables.monsters) {
            for (const game::monster_rank& rank : monster.ranks) {
                const game::guide_rank same = rank.rank == 1 ? game::guide_rank::low : rank.rank == 2 ? game::guide_rank::high : game::guide_rank::g;
                check(healths.at(monster.kind).contains({same, rank.health}), std::format("{} has the health {} in no quest of rank {}", monster.name, rank.health, rank.rank));
            }
        }
        const game::quest leader = game.quests().at(10104);
        const auto giadrome = std::ranges::find(leader.creatures, creature_called(game, "Giadrome").kind, &game::quest_creature::kind);
        check(giadrome != leader.creatures.end() && giadrome->area > 0, "the Giadrome of The Carnivorous Leader");
    }

    // the goal of the quest names every one of them
    void every_quest_has_its_targets(const world& game) {
        const auto name_of = [&](const int kind) { return std::ranges::find(game.tables.creatures, kind, &game::creature::kind)->name; };
        const auto targets_of = [&](const game::quest& quest) {
            std::map<std::string, int> out;
            for (const game::quest_target& one : quest.targets) {
                out.emplace(name_of(one.kind), one.count);
            }
            return out;
        };
        // some goals leave out what tells a rare one from the usual one
        const auto names = [](const std::string& goal, const std::string& name) {
            std::string rest = name.substr(0, name.find(" ("));
            while (!goal.contains(rest)) {
                const std::size_t space = rest.find(' ');
                if (space == std::string::npos) {
                    return false;
                }
                rest.erase(0, space + 1);
            }
            return true;
        };
        std::map<std::size_t, int> counts;
        for (const game::quest& quest : all_quests(game)) {
            counts[quest.targets.size()]++;
            std::map<int, int> large;
            for (const game::quest_creature& one : quest.creatures) {
                if (std::ranges::find(game.tables.creatures, one.kind, &game::creature::kind)->large) {
                    large[one.kind]++;
                }
            }
            std::map<int, int> asked;
            std::string goal = quest.goal;
            std::ranges::replace(goal, '\n', ' ');
            for (const game::quest_target& one : quest.targets) {
                asked.emplace(one.kind, one.count);
                const std::string name = name_of(one.kind);
                check(quest.type == game::quest_type::epic || names(goal, name), std::format("quest {} asks for {}: {}", quest.id, name, goal));
                check(one.count == 1 || quest.type == game::quest_type::epic || goal.contains(std::to_string(one.count)), std::format("quest {} asks for {} {}: {}", quest.id, one.count, name, goal));
            }
            check(quest.type != game::quest_type::epic || asked == large, std::format("the epic hunt {} asks for all of the large ones", quest.id));
            check(quest.type != game::quest_type::hunting || !quest.targets.empty() || goal.starts_with("Survive"), std::format("the hunt {} has a target", quest.id));
        }
        const std::map<int, game::quest> quests = game.quests();
        check(targets_of(quests.at(10104)) == std::map<std::string, int>{{"Giadrome", 1}}, "the target of The Carnivorous Leader");
        const auto named = [&](const std::string& goal) { return *std::ranges::find_if(quests, [&](const auto& one) { return one.second.goal.starts_with(goal); }); };
        check(targets_of(named("Slay 15 Blangos").second) == std::map<std::string, int>{{"Blango", 15}}, "a Bulldrome that only walks around is no target");
        check(!counts[0] ? false : counts[2] > 20, "quests with none and with two targets");
    }

    const model::table& table_of(const std::vector<model::table>& tables, const std::string& name) {
        return *std::ranges::find(tables, name, &model::table::name);
    }

    // the numbers of the columns, -1 for nothing
    std::vector<std::vector<int>> numbers_of(const model::table& table, const std::vector<std::size_t>& columns) {
        std::vector<std::vector<int>> out;
        for (const auto& row : table.rows) {
            std::vector<int> numbers;
            for (const std::size_t column : columns) {
                const std::string text = row.at(column).literal();
                numbers.push_back(text == "NULL" ? -1 : std::stoi(text));
            }
            out.push_back(std::move(numbers));
        }
        return out;
    }

    // Item and chance of every point by its area, read here once more: the file of the quest against what the tables say of it.
    using gathered = std::multiset<std::pair<int, std::vector<std::pair<int, int>>>>;

    gathered in_file(const std::string& open, const int areas, int& lists) {
        gathered out;
        for (int area = 0; area < areas; area++) {
            // the Tower has a point twice, one above the other
            std::set<std::pair<std::string, std::vector<std::pair<int, int>>>> seen;
            for (std::size_t at = bytes::u32(open, bytes::u32(open, 0x1C) + 4 * static_cast<std::size_t>(area)); at != 0 && bytes::u32(open, at) != 0xBF800000; at += 24) {
                lists++;
                std::vector<std::pair<int, int>> list;
                for (std::size_t pair = bytes::u32(open, bytes::u32(open, 0x24) + 4 * static_cast<std::size_t>(bytes::u16(open, at + 16))); bytes::u16(open, pair) != 0xFFFF; pair += 4) {
                    if (bytes::u16(open, pair + 2) != 0) {
                        list.emplace_back(bytes::u16(open, pair + 2), bytes::u16(open, pair));
                    }
                }
                if (!list.empty() && seen.emplace(open.substr(at, 4) + open.substr(at + 8, 4) + open.substr(at + 20, 2), list).second) {
                    out.emplace(area, std::move(list));
                }
            }
        }
        return out;
    }

    void every_quest_gathers_as_its_file(const world& game) {
        const std::vector<model::table> tables = model::guide_tables(game.tables);
        std::map<int, std::vector<std::pair<int, int>>> lists;
        for (const auto& row : numbers_of(table_of(tables, "CHANCE_LIST_ITEM"), {0, 2, 4})) {
            lists[row[0]].emplace_back(row[1], row[2]);
        }
        std::map<int, std::map<int, int>> points; // by map the area of each
        for (const auto& row : numbers_of(table_of(tables, "GATHER_POINT"), {0, 1, 2})) {
            points[row[1]].emplace(row[0], row[2]);
        }
        const std::vector<std::string> ranks = {"'first'", "'low'", "'high'", "'g'", "'treasure'", "'training'"};
        std::map<std::pair<int, std::string>, int> usual;
        for (const auto& row : table_of(tables, "GATHER_LIST").rows) {
            usual.emplace(std::pair(std::stoi(row.at(0).literal()), row.at(1).literal()), std::stoi(row.at(2).literal()));
        }
        std::map<std::pair<int, int>, int> others;
        for (const auto& row : numbers_of(table_of(tables, "QUEST_GATHER"), {0, 1, 2})) {
            others.emplace(std::pair(row[0], row[1]), row[2]);
        }
        int read = 0;
        for (const auto& [id, quest] : game.quests()) {
            const std::string open = game::open_quest(game.eboot, id, game.subfile(game::quest_subfile_of(game.eboot, id)));
            gathered told;
            for (const auto& [point, area] : points[quest.map]) {
                const auto other = others.find({id, point});
                const auto common = usual.find({point, ranks.at(static_cast<std::size_t>(quest.rank))});
                const int list = other != others.end() ? other->second : common != usual.end() ? common->second : -1;
                if (list >= 0) {
                    told.emplace(area, lists.at(list));
                }
            }
            check(told == in_file(open, game.areas().at(quest.map), read), std::format("what quest {} gives to gather", id));
        }
        check_same(read, 15869, "gathering points in the files");
        check(others.size() < 2000, std::format("{} points differ from the usual", others.size()));
    }

    void every_zone_is_read(const world& game) {
        check_same<std::size_t>(game.tables.maps.size(), 29, "zones");
        std::set<int> visited;
        std::map<std::pair<int, game::guide_rank>, std::set<std::size_t>> counts;
        for (const game::quest& quest : all_quests(game)) {
            visited.insert(quest.map);
            counts[{quest.map, quest.rank}].insert(quest.points.size());
        }
        check_same<std::size_t>(visited.size(), 29, "zones with quests");
        for (const game::map_sheet& map : game.tables.maps) {
            check(visited.contains(map.number) && !map.name.empty(), "zone " + map.name);
            const game::rgba_image& picture = game.tables.map_pictures.at(map.picture);
            // two maps of the Tower have a lower and an upper half beside each other
            const int width = map.number == 14 || map.number == 15 ? 320 : 160;
            check(picture.width == width && picture.height == 160 && picture.pixels.size() == static_cast<std::size_t>(width) * 160 * 4, "the picture of " + map.name);
        }
        using enum game::guide_rank;
        const auto points = [&](const std::string& name, const game::guide_rank rank) { return counts.at({map_called(game, name).number, rank}); };
        for (const game::guide_rank rank : {first, low, high, g, treasure}) {
            check(points("Frst&Hills(Day)", rank) == std::set<std::size_t>{48}, "Frst&Hills(Day) has 48 points");
        }
        check(points("Desert(Day)", low) == std::set<std::size_t>{40} && points("Desert(Day)", high) == std::set<std::size_t>{44}, "Desert(Day) has more points from high rank on");
        check(points("Arena", high) == std::set<std::size_t>{0}, "the Arena has nothing to gather");
        check(map_called(game, "Frst&Hills(Day)").picture == map_called(game, "Frst&Hills(Nght)").picture && map_called(game, "Desert(Day)").picture != map_called(game, "Desert(Night)").picture, "day and night share some pictures");
        const std::vector<game::map_area>& snow = map_called(game, "SnwyMntains(Day)").areas;
        check(snow.at(0).label == 0 && snow.at(1).label == 4 && snow.at(8).label == 6 && snow.at(9).label == std::nullopt, "the areas of SnwyMntains(Day) as they are drawn");
        const std::vector<game::map_area>& tower = std::ranges::find(game.tables.maps, 15, &game::map_sheet::number)->areas;
        check(tower.size() == 11 && tower.at(1).label == 1 && tower.at(3).label == 10 && tower.at(10).label == 9, "the areas of the last Tower as they are drawn");
    }

    void treasure_hunts_have_their_own_lists(const world& game) {
        const int hills = map_called(game, "Frst&Hills(Day)").number;
        const auto first_of = [&](const game::guide_rank rank) {
            for (const game::quest& quest : all_quests(game)) {
                if (quest.map == hills && quest.rank == rank) {
                    return std::ranges::find(quest.points, 1, &game::quest_point::area)->list;
                }
            }
            throw std::runtime_error("no such quest");
        };
        check(first_of(game::guide_rank::low) == game::chance_list{{game.item("Needleberry"), 1, 60}, {game.item("Huskberry"), 1, 40}}, "the first point of Frst&Hills(Day) at low rank");
        std::set<int> items;
        for (const game::chance_item& one : first_of(game::guide_rank::treasure)) {
            items.insert(one.item_index);
        }
        check(items == std::set<int>{game.item("Map"), game.item("Farcaster"), game.item("Psychoserum"), game.item("Boomerang")}, "the same point in a treasure hunt");
    }

    // the picture is drawn there or at most this far away
    bool is_drawn(const game::rgba_image& picture, const game::picture_spot& spot, const int away) {
        const int x = static_cast<int>(std::floor(spot.x));
        const int y = static_cast<int>(std::floor(spot.y));
        for (int row = std::max(0, y - away); row <= std::min(picture.height - 1, y + away); row++) {
            for (int column = std::max(0, x - away); column <= std::min(picture.width - 1, x + away); column++) {
                if (picture.pixels.at(static_cast<std::size_t>(4 * (row * picture.width + column) + 3)) != 0) {
                    return true;
                }
            }
        }
        return false;
    }

    void points_lie_on_the_picture(const world& game) {
        std::map<std::string, std::set<std::tuple<int, int, int>>> astray;
        int placed = 0;
        for (const game::quest& quest : all_quests(game)) {
            const game::map_sheet& map = *std::ranges::find(game.tables.maps, quest.map, &game::map_sheet::number);
            for (const game::quest_point& point : quest.points) {
                placed++;
                if (!map.areas.at(static_cast<std::size_t>(point.area)).label) {
                    // the secret area is not drawn, its points lie where the picture is empty, in Swamp on a number
                    const bool inside = point.spot.x >= 0 && point.spot.x < 160 && point.spot.y >= 0 && point.spot.y < 160;
                    check(inside && (map.name.starts_with("Swamp") || !is_drawn(game.tables.map_pictures.at(map.picture), point.spot, 0)), std::format("a point in the secret area of {} at {}, {}", map.name, point.spot.x, point.spot.y));
                }
                else if (!is_drawn(game.tables.map_pictures.at(map.picture), point.spot, 2)) {
                    astray[map.name].emplace(point.area, static_cast<int>(point.spot.x), static_cast<int>(point.spot.y));
                }
            }
        }
        // one place of the Tower is outside in the game too
        check_same<std::size_t>(astray["Tower"].size(), 1, "points beside the Tower");
        astray.erase("Tower");
        check(placed > 14000, std::format("{} points on a picture", placed));
        for (const auto& [name, points] : astray) {
            for (const auto& [area, x, y] : points) {
                check(false, std::format("{} has a point of area {} beside the picture at {}, {}", name, area, x, y));
            }
        }
    }

    std::vector<game::shop_item> sold_by(const world& game, const game::shop seller) {
        std::vector<game::shop_item> out;
        std::ranges::copy_if(game.tables.sellers.shops, std::back_inserter(out), [seller](const game::shop_item& one) { return one.seller == seller; });
        return out;
    }

    void shops_grow(const world& game) {
        using enum game::shop;
        const auto at_first = [](const std::vector<game::shop_item>& all) { return std::ranges::count_if(all, [](const game::shop_item& one) { return one.after.quests.empty(); }); };
        for (const auto& [seller, first, all] : {std::tuple{village, 53, 83}, std::tuple{guild, 49, 79}, std::tuple{points, 2, 12}}) {
            check_same<std::ptrdiff_t>(at_first(sold_by(game, seller)), first, "items at the start");
            check_same<std::size_t>(sold_by(game, seller).size(), static_cast<std::size_t>(all), "items at the end");
        }
        const auto after = [&](const std::string& name) {
            const std::vector<game::shop_item> all = sold_by(game, game::shop::points);
            return std::ranges::find(all, game.item(name), &game::shop_item::item_index)->after;
        };
        check(after("Armor Sphere") == game::unlock{false, {10104}}, "Armor Sphere for points");
        check(after("Armor Sphere+") == game::unlock{false, {10401}}, "Armor Sphere+ for points");
        check(after("Suiko Jewel") == game::unlock{}, "Suiko Jewel for points");
        // the last stock of the guild asks for the key quests of G3 too
        check(std::ranges::contains(sold_by(game, guild), game::unlock{false, {3228, 3201, 3205, 3206, 3209, 3210, 3229}}, &game::shop_item::after), "the last stock of the guild");
    }

    // one of the first four after every quest, the last one only with the downloaded extras
    void the_granny_has_her_offers(const world& game) {
        std::map<int, std::set<int>> items;
        std::map<int, std::set<bool>> halved;
        for (const game::offered_item& one : game.tables.sellers.offers) {
            items[one.offer].insert(one.item_index);
            const int price = game.tables.item_records.at(static_cast<std::size_t>(one.item_index)).price;
            check(one.price == price || one.price == price / 2, "the price of an item in an offer");
            if (price > 1) {
                halved[one.offer].insert(one.price < price);
            }
        }
        std::map<int, std::size_t> sizes;
        for (const auto& [offer, all] : items) {
            sizes[offer] = all.size();
        }
        check(sizes == std::map<int, std::size_t>{{0, 53}, {1, 31}, {2, 31}, {3, 27}, {4, 27}}, "items by offer");
        check(halved == std::map<int, std::set<bool>>{{0, {false}}, {1, {false}}, {2, {false}}, {3, {true}}, {4, {true}}}, "two offers are at half the price");
        const auto offers_with = [&](const std::string& name) {
            std::set<int> out;
            for (const auto& [offer, all] : items) {
                if (all.contains(game.item(name))) {
                    out.insert(offer);
                }
            }
            return out;
        };
        check(offers_with("Farcaster") == std::set<int>{0, 1, 2, 3, 4} && offers_with("Shock Trap") == std::set<int>{0}, "what is always there and what only with the extras");
    }

    void trenya_chances_add_up(const world& game) {
        const game::vendors& sellers = game.tables.sellers;
        check(sellers.trenya_places == std::vector<std::string>{"Mountains", "Jungle", "Desert", "Swamp", "Forest&Hills", "Volcano", "Great Forest"}, "the places of Trenya");
        std::map<std::pair<int, int>, double> sums;
        std::set<int> items;
        for (const game::trenya_item& one : sellers.trenya) {
            sums[{one.place, one.cost}] += one.chance;
            items.insert(one.item_index);
        }
        check_same<std::size_t>(sums.size(), 35, "places and costs");
        for (const auto& [where, sum] : sums) {
            check(std::abs(sum - 100) < 1e-9, std::format("Trenya at {} for {} brings {} percent", where.first, where.second, sum));
        }
        check_same<std::size_t>(items.size(), 221, "items of Trenya");
        // By hand for 200 points: the luck has weights 7, 2, 2, 3, 1, 1 and the things brought are 5.875 for the first three and 4 for the others.
        // Level 0 comes 30 and 70 of 100 times with the fourth and fifth luck.
        const double things = 11 * 5.875 + 5 * 4;
        const std::map<int, double> shares = {{0, (3 * 4 * 0.3 + 4 * 0.7) / things},
                                              {1, (5.875 * (7 * 0.7 + 2 * 0.45) + 4 * (3 * 0.5 + 0.3 + 0.4)) / things},
                                              {2, (5.875 * (7 * 0.3 + 2 * 0.35 + 2 * 0.4) + 4 * (3 * 0.2 + 0.6)) / things},
                                              {3, 5.875 * (2 * 0.2 + 2 * 0.6) / things}};
        const game::loaded_module sub = game::loaded_module::overlay(game.subfile(55), "game_sub.ovl", 0x09C14280);
        std::map<std::pair<int, int>, double> expected;
        for (const auto& [level, share] : shares) {
            for (std::uint32_t at = sub.u32(0x09CCDF08 + 4 * static_cast<std::uint32_t>(level)); sub.u16(at) != 0; at += 4) {
                expected[{sub.u16(at), sub.u8(at + 2)}] += share * sub.u8(at + 3);
            }
        }
        std::size_t found = 0;
        for (const game::trenya_item& one : sellers.trenya) {
            if (one.place == 0 && one.cost == 200) {
                found++;
                check(std::abs(expected[{one.item_index, one.amount}] - one.chance) < 1e-9, std::format("Trenya brings {} from the mountains", game.tables.item_names.at(static_cast<std::size_t>(one.item_index))));
            }
        }
        check_same(found, expected.size(), "what Trenya brings from the mountains");
    }

    void every_gift_has_a_giver_and_a_reason(const world& game) {
        using enum game::villager;
        using enum game::deed;
        const std::vector<game::gift>& gifts = game.tables.sellers.gifts;
        std::map<game::villager, int> givers;
        for (const game::gift& one : gifts) {
            givers[one.giver]++;
            check(one.amount > 0 && one.after.quests.empty() == one.reason.has_value(), std::format("what {} is given for", game.tables.item_names.at(static_cast<std::size_t>(one.item_index))));
        }
        check(givers == std::map<game::villager, int>{{chief, 6}, {artisan, 14}, {granny, 3}, {trenya, 1}, {nekoht, 3}, {kitchen, 4}, {comrade, 6}, {manager, 18}}, "gifts by giver");
        check(std::ranges::is_sorted(gifts, {}, &game::gift::giver), "the gifts of one giver stand together");
        const auto given = [&](const std::string& name) {
            std::vector<std::tuple<game::villager, int, std::optional<game::feat>>> out;
            for (const game::gift& one : gifts) {
                if (one.item_index == game.item(name)) {
                    out.emplace_back(one.giver, one.amount, one.reason);
                }
            }
            return out;
        };
        using rows = std::vector<std::tuple<game::villager, int, std::optional<game::feat>>>;
        check(given("Alchemy Guide") == rows{{granny, 1, game::feat{alchemy, 18}}}, "Alchemy Guide");
        check(given("Hero of JumboBio") == rows{{granny, 1, game::feat{slain, creature_called(game, "Lunastra").kind}}}, "Hero of JumboBio");
        check(given("Wyverian Harp") == rows{{trenya, 1, game::feat{points_spent, 10000}}}, "Wyverian Harp");
        check(given("FlynMealPassReg") == rows{{kitchen, 2, game::feat{meals, 2}}, {kitchen, 3, game::feat{meals, 3}}, {kitchen, 4, game::feat{meals, 4}}}, "FlynMealPassReg");
        check(given("Comrade Ticket") == rows{{comrade, 1, game::feat{comrade_level, 5}}, {comrade, 2, game::feat{comrade_level, 15}}, {comrade, 2, game::feat{comrade_level, 30}}, {comrade, 3, game::feat{comrade_level, 50}}}, "Comrade Ticket");
        check(given("VeggieElderTcket") == rows{{manager, 2, game::feat{rewards_with_one, 20000}}} && given("VegElderTcktSky") == rows{{manager, 1, game::feat{rewards_by_rank, 50000}}}, "tickets for the Veggie Elder");
        const auto thanks = std::ranges::find(gifts, game.item("Elder Thank You"), &game::gift::item_index);
        check(thanks->giver == chief && thanks->after == game::unlock{false, {10501, 10509}}, "Elder Thank You");
    }

    void farm_chances_add_up(const world& game) {
        std::map<std::pair<game::farm_place, int>, std::pair<double, double>> sums;
        std::map<int, game::unlock> mine;
        for (const game::farm_item& one : game.tables.sellers.farm) {
            auto& [least, most] = sums[{one.place, one.level}];
            least += one.least;
            most += one.most;
            check(one.least <= one.most && one.most > 0, "an item of the farm has a chance");
            if (one.place == game::farm_place::mine) {
                mine[one.level] = one.after;
            }
        }
        check_same<std::size_t>(sums.size(), 6 + 5 + 5 + 1, "lists of the farm");
        for (const auto& [where, sum] : sums) {
            const bool ranged = where.first == game::farm_place::mine || where.first == game::farm_place::bugs || where.first == game::farm_place::cave;
            check(ranged ? sum.first <= 100 && sum.second >= 100 : sum.first == 100 && sum.second == 100, "the chances of a place of the farm");
        }
        check(mine.at(0) == game::unlock{} && mine.at(1) == game::unlock{true, {10509, 1218}} && mine.at(2) == game::unlock{true, {11107, 2120}} && mine.at(5) == game::unlock{false, {3233}}, "the levels of the mine");
        std::vector<std::tuple<int, double, double>> cave;
        for (const game::farm_item& one : game.tables.sellers.farm) {
            if (one.place == game::farm_place::cave) {
                cave.emplace_back(one.item_index, one.least, one.most);
                check(one.after == std::ranges::find(game.tables.sellers.gifts, game::unlock{false, {10401}}, &game::gift::after)->after, "the cave opens with the third gift of the chief");
            }
        }
        check(cave == std::vector<std::tuple<int, double, double>>{{game.item("Dark Piece"), 60, 100}, {game.item("Dark Stone"), 0, 40}}, "the cave");
        // the last list has the weights 4, 6 and 10 for one Tru Armor Sphere, the spots go from 40, 50 and 10 percent of them to 0, 80 and 20
        const auto sphere = std::ranges::find_if(game.tables.sellers.farm, [&](const game::farm_item& one) { return one.level == 5 && one.item_index == game.item("Tru Armor Sphere") && one.amount == 1; });
        check(sphere != game.tables.sellers.farm.end() && std::abs(sphere->least - 5.2) < 1e-9 && std::abs(sphere->most - 7.6) < 1e-9, "Tru Armor Sphere in the mine");
    }

    void veggie_lists_are_read(const world& game) {
        const game::vendors& sellers = game.tables.sellers;
        std::map<int, int> trades;
        for (const game::veggie_trade& one : sellers.veggie_trades) {
            trades[one.map]++;
        }
        check(trades == std::map<int, int>{{2, 109}, {3, 109}, {4, 109}, {6, 109}, {11, 109}, {16, 109}, {17, 109}, {18, 109}, {20, 109}, {21, 109}, {26, 109}, {28, 109}}, "trades by map");
        for (const auto& [map, count] : trades) {
            check(std::ranges::contains(game.tables.maps, map, &game::map_sheet::number), std::format("the zone {} of a Veggie Elder", map));
        }
        check_same<std::size_t>(sellers.veggie_gifts.size(), 17, "gifts of the Veggie Elder");
        // two places in one area of each zone with a list, by day and night the same
        std::map<int, std::vector<int>> areas;
        std::map<int, std::vector<game::picture_spot>> spots;
        for (const game::veggie_spot& one : sellers.veggie_spots) {
            areas[one.map].push_back(one.area);
            spots[one.map].push_back(one.spot);
        }
        check(areas == std::map<int, std::vector<int>>{{2, {7, 7}}, {3, {8, 8}}, {4, {0, 0}}, {6, {0, 0}}, {11, {1, 1}}, {16, {7, 7}}, {17, {8, 8}}, {18, {0, 0}}, {20, {0, 0}}, {21, {1, 1}}, {26, {5, 5}}, {28, {1, 1}}}, "areas of the Veggie Elder");
        check(spots.at(2) == spots.at(16) && spots.at(2).front() != spots.at(2).back() && std::abs(spots.at(2).front().x - 40.1) < 0.1 && std::abs(spots.at(2).front().y - 116.7) < 0.1, "places of the Veggie Elder");
    }

    void kitchen_as_the_code_has_it(const world& game) {
        const game::kitchen& cooks = game.tables.sellers.cooks;
        check_same<std::size_t>(cooks.ingredients.size(), 80, "ingredients");
        check(cooks.ingredients.front().name == "Meat Scraps" && cooks.ingredients.front().cook_level == 1 && cooks.ingredients.back().name == "Goldenfish Brew" && cooks.ingredients.back().cook_level == 9, "the first and the last ingredient");
        check(cooks.prices == std::vector<int>{0, 50, 100, 200, 400}, "prices of the meals");
        std::map<game::meal_effect, int> fruit_and_milk;
        for (const game::meal& one : cooks.meals) {
            if (one.cooks == 5 && one.first == game::food_kind::fruit && one.second == game::food_kind::milk) {
                fruit_and_milk[one.effect] = one.value;
            }
        }
        check(fruit_and_milk == std::map<game::meal_effect, int>{{game::meal_effect::health, 50}, {game::meal_effect::dragon, 5}}, "fruit and milk of five cooks");
        check_same<std::size_t>(cooks.skills.size(), 49, "skills of the Felynes");
        const auto gunpowder = std::ranges::find(cooks.skills, std::string("Felyne Gunpowder"), &game::felyne_skill::name);
        check(gunpowder != cooks.skills.end() && gunpowder->description.contains("Barrel-Bombs"), "what Felyne Gunpowder does");
        for (const game::felyne_skill& one : cooks.skills) {
            check(one.description.empty() == (one.name == "Mega Lucky Cat"), one.name + " has a description if the game has one");
            check(!one.description.starts_with('-'), one.name + " has a description without its title");
        }
    }

    void gifts_are_read(const world& game) {
        const std::vector<game::gift>& gifts = game.tables.sellers.gifts;
        const auto is_given = [&](const std::string& name, const int amount, const game::unlock& after) {
            return std::ranges::any_of(gifts, [&](const game::gift& one) { return one.item_index == game.item(name) && one.amount == amount && one.after == after; });
        };
        check(is_given("Armor Sphere", 5, {false, {10104}}), "Armor Spheres from a villager");
        check(is_given("Commendation G", 3, {false, {3009}}), "Commendation G from the guild");
        check(is_given("Hrd Armor Sphere", 3, {true, {1218, 11005}}) && is_given("Hrd Armor Sphere", 5, {false, {1218, 11005}}), "spheres for either and both quests");
        const auto all = std::ranges::find_if(gifts, [&](const game::gift& one) { return one.item_index == game.item("Tru Armor Sphere") && one.amount == 20; });
        check(all != gifts.end() && all->after.quests.size() == 25 + 27 + 33, "Tru Armor Spheres for every quest of G rank");
        check_same<std::ptrdiff_t>(std::ranges::count_if(gifts, [](const game::gift& one) { return !one.after.quests.empty(); }), 36, "gifts for quests");
        check_same<std::size_t>(gifts.size(), 55, "gifts");
    }
}

int main(const int arguments, const char* const* const values) {
    const char* const path = std::getenv("SETSMITH_ISO");
    if (path == nullptr || !std::filesystem::is_regular_file(path)) {
        std::cout << "SKIPPED, SETSMITH_ISO names no file\n";
        return skipped;
    }
    const iso::iso_image image{std::filesystem::path(path)};
    const world game{image, game::loaded_module::eboot(image.file("/PSP_GAME/SYSDIR/EBOOT.BIN")), game::read_tables(image)};
    const std::vector<std::pair<std::string, std::function<void(const world&)>>> tests = {
        {"chances_must_add_up", chances_must_add_up}, {"item_fields", item_fields}, {"every_quest_is_read", every_quest_is_read}, {"every_reward_has_its_condition", every_reward_has_its_condition},
        {"every_quest_has_its_giver", every_quest_has_its_giver}, {"a_quest_as_the_game_shows_it", a_quest_as_the_game_shows_it}, {"event_quests_are_read", event_quests_are_read},
        {"missing_event_quests_are_told", missing_event_quests_are_told}, {"a_broken_quest_names_itself", a_broken_quest_names_itself},
        {"rathalos_tail_as_the_game_has_it", rathalos_tail_as_the_game_has_it}, {"the_monsters_choose_carves_too", the_monsters_choose_carves_too}, {"every_large_monster_is_carved", every_large_monster_is_carved}, {"no_filler_is_a_source", no_filler_is_a_source}, {"monsters_break", monsters_break}, {"every_gift_has_a_giver_and_a_reason", every_gift_has_a_giver_and_a_reason}, {"every_quest_has_its_type", every_quest_has_its_type}, {"every_quest_has_its_targets", every_quest_has_its_targets}, {"the_granny_has_her_offers", the_granny_has_her_offers}, {"every_quest_of_the_disc_can_be_cleared", every_quest_of_the_disc_can_be_cleared}, {"every_creature_is_read", every_creature_is_read}, {"the_card_of_a_quest_is_read", the_card_of_a_quest_is_read},
        {"every_quest_places_its_creatures", every_quest_places_its_creatures}, {"every_quest_gathers_as_its_file", every_quest_gathers_as_its_file},
        {"every_zone_is_read", every_zone_is_read}, {"treasure_hunts_have_their_own_lists", treasure_hunts_have_their_own_lists}, {"points_lie_on_the_picture", points_lie_on_the_picture},
        {"shops_grow", shops_grow}, {"trenya_chances_add_up", trenya_chances_add_up}, {"farm_chances_add_up", farm_chances_add_up}, {"veggie_lists_are_read", veggie_lists_are_read},
        {"kitchen_as_the_code_has_it", kitchen_as_the_code_has_it}, {"gifts_are_read", gifts_are_read},
    };
    for (const auto& [name, test] : tests) {
        if (arguments > 1 && name != values[1]) {
            continue;
        }
        try {
            test(game);
        }
        catch (const std::exception& error) {
            check(false, name + " threw " + error.what());
        }
    }
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
