#include "made_up_game.h"

#include <array>
#include <sstream>
#include <string>
#include <utility>

#include "game/game_data.h"
#include "import/importer.h"
#include "sql/database.h"

namespace {
    constexpr int ATTACK = 9;
    constexpr int GUTS = 10;
    constexpr int MIX_SUC_RATE = 11;
    constexpr int TEST_ORE = 1;

    game::piece piece_of(const game::piece_type type, const int index, const std::string& name, const int skill) {
        return {type, index, name, 10, 0, 1, 0, 0, 0, 0, 0, true, true, true, true, {{skill, 2}}, 300, {}};
    }

    game::data made_up_game() {
        game::data game;
        game.item_names = {"", "Test Ore", "Attack Jewel", "Guts Jewel"};
        // looks the game has: Iron Ore, Attack Jewel, Guts Jewel
        game.item_looks = {{0, 0}, {27, 0xA0A0A0}, {43, 0xFF5D5D}, {43, 0xED93A4}};
        game.item_descriptions = {"", "Made up ore.", "Attack.", "Guts."};
        game.item_records = {{}, {1, 99, 100, 10}, {4, 99, 100, 50}, {4, 99, 100, 50}};
        // the first eight are the skills the model and the searcher look up by name
        game.skill_names = {"", "Torso Inc", "Defense", "All Resist", "Fire Res", "Water Res", "ThunderRes", "Ice Res", "Dragon Res", "Attack", "Guts", "MixSucRate"};
        game.threshold_names = {"No Skill", "Attack Up (Small)", "Attack Up (Medium)", "Guts"};
        game.thresholds = {{ATTACK, 10, 1, "Attack Up (Small)"}, {ATTACK, 15, 2, "Attack Up (Medium)"}, {GUTS, 10, 3, "Guts"}};
        using enum game::piece_type;
        const std::array<std::pair<game::piece_type, std::string>, 5> kinds = {{{helmet, "Helm"}, {plate, "Mail"}, {gauntlets, "Vambraces"}, {waist, "Tasset"}, {leggings, "Greaves"}}};
        for (const auto& [type, kind] : kinds) {
            game.pieces.push_back(piece_of(type, 0, "Attack " + kind, ATTACK));
            game.pieces.push_back(piece_of(type, 1, "Guts " + kind, GUTS));
            game.piece_recipes.push_back({type, 0, {{TEST_ORE, 1}}, game::recipe_rule::always});
            game.piece_recipes.push_back({type, 1, {{TEST_ORE, 1, true}}});
        }
        game.decorations = {{2, "Attack Jewel", 1, 0xFF5D5D, {{ATTACK, 1}}, 100}, {3, "Guts Jewel", 1, 0xED93A4, {{GUTS, 1}, {MIX_SUC_RATE, -1}}, 100}};
        game.decoration_recipes = {{2, 0, {{TEST_ORE, 1, true}}}, {3, 0, {{TEST_ORE, 1, true}}}};
        // a great sword and a bow
        game.weapons = {{.ranged = false, .index = 0, .name = "Test Sword", .rarity = 1, .price = 1000, .attack = 100, .slots = 0, .weapon_class = 0, .attack_factor = 480,
                         .attributes = {{game::attribute_kind::fire, 20}}, .sharpness = game::weapon_sharpness{2, {80, 110, 220, 320, 380, 430, 450}}},
                        {.ranged = true, .index = 0, .name = "Test Bow", .rarity = 1, .price = 1000, .attack = 100, .slots = 0, .weapon_class = 10, .attack_factor = 120,
                         .shots = {0, 0, 1, 2}, .charge_levels = 3}};
        game.weapon_recipes = {{false, 0, {{TEST_ORE, 1, true}}}, {true, 0, {{TEST_ORE, 1, true}}}};
        // the quests that open the stages of the Felyne
        game.quests = {{.id = 10104, .name = "First Quest", .stars = 2, .map = 11, .goal = "Hunt the ore", .failure = "Time Over", .description = "Bring ore.", .client = "Tester", .fee = 150, .reward = 900, .penalty = 300, .frames = 90000,
                         .rewards = {{game::reward_kind::main, 0, {{TEST_ORE, 2, 100}}}}, .supplies = {{TEST_ORE, 5}}}, {.id = 10302, .name = "Second Quest", .map = 11}, {.id = 10501, .name = "Third Quest", .map = 11}};
        game.maps = {{11, "Test Zone", 1, {{0, 0}, {1, 1}}, false}};
        game.map_pictures = {{1, {2, 2, std::string(16, 'p')}}};
        for (int value = 0; value < 256; value++) {
            game.save.decode_table.push_back(static_cast<char>(value));
        }
        game.save.seed_default_low = 1;
        game.save.seed_default_high = 2;
        game.save.multiplier_low = 3;
        game.save.modulus_low = 4;
        game.save.multiplier_high = 5;
        game.save.modulus_high = 6;
        game.save.japan = {std::string(16, 'j'), std::string(20, 's')};
        game.save.western = {std::string(16, 'w'), std::string(20, 'z')};
        return game;
    }
}

void test_support::write_made_up_game(const std::filesystem::path& file) {
    const importer::statements built = importer::build_statements(made_up_game());
    std::ostringstream log;
    output::run(file, built.get_structure(), built.get_rows(), log);
}
