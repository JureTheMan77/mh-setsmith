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
        for (const game::carve& one : game.tables.carves) {
            check(one.kind != kind || one.times == (one.place == body ? 3 : 1), std::format("Rathalos is carved {} times at {}", one.times, std::to_underlying(one.place)));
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
        std::set<std::tuple<int, game::guide_rank, game::carve_place>> carves;
        for (const game::carve& one : game.tables.carves) {
            check_list(one.kind, one.rank, one.list, "a carve");
            check(carves.emplace(one.kind, one.rank, one.place).second, "one list for every place");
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

    const game::map_sheet& map_called(const world& game, const std::string& name) {
        return *std::ranges::find(game.tables.maps, name, &game::map_sheet::name);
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
            check(picture.width == 160 && picture.height == 160 && picture.pixels.size() == 160 * 160 * 4, "the picture of " + map.name);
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

    // the picture is drawn there or at most two dots away
    bool is_drawn(const game::rgba_image& picture, const game::picture_spot& spot) {
        const int x = static_cast<int>(std::floor(spot.x));
        const int y = static_cast<int>(std::floor(spot.y));
        for (int row = std::max(0, y - 2); row <= std::min(picture.height - 1, y + 2); row++) {
            for (int column = std::max(0, x - 2); column <= std::min(picture.width - 1, x + 2); column++) {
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
                check(point.spot.has_value() == (map.charted && map.areas.at(static_cast<std::size_t>(point.area)).label.has_value()), std::format("a point in area {} of {}", point.area, map.name));
                if (point.spot) {
                    placed++;
                    if (!is_drawn(game.tables.map_pictures.at(map.picture), *point.spot)) {
                        astray[map.name].emplace(point.area, static_cast<int>(point.spot->x), static_cast<int>(point.spot->y));
                    }
                }
            }
        }
        check(placed > 14000, std::format("{} points on a picture", placed));
        for (const auto& [name, points] : astray) {
            for (const auto& [area, x, y] : points) {
                check(false, std::format("{} has a point of area {} beside the picture at {}, {}", name, area, x, y));
            }
        }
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
        {"rathalos_tail_as_the_game_has_it", rathalos_tail_as_the_game_has_it}, {"no_filler_is_a_source", no_filler_is_a_source}, {"every_creature_is_read", every_creature_is_read},
        {"every_quest_places_its_creatures", every_quest_places_its_creatures}, {"every_quest_gathers_as_its_file", every_quest_gathers_as_its_file},
        {"every_zone_is_read", every_zone_is_read}, {"treasure_hunts_have_their_own_lists", treasure_hunts_have_their_own_lists}, {"points_lie_on_the_picture", points_lie_on_the_picture},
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
