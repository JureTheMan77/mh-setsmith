//
// What the reference tells of the game, read from the ISO in SETSMITH_ISO.
//

#include <algorithm>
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

        [[nodiscard]] game::quest_words words() const { return {static_cast<int>(tables.item_names.size()), std::vector<std::string>(30, "Asks for something")}; }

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
        check(error_of([&] { (void)game::read_quest_sheet(game.eboot, open, 10104, {3, words.requirements}); }).contains("10104"), "an item the game does not have is told");
    }
}

// the name of a test runs only that one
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
