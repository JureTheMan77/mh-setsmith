//
// Checks a real save against what fucl read from it: mhfu_save_check <MHP2NDG.BIN> <game data>.
// The directory of the save holds MHP2NDG.plain, the save fucl unlocked, and expected.tsv, the hunters fucl listed.
// Not a ctest entry, the tests use a made up save.
//

#include <algorithm>
#include <array>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "data_structures/bowgun_state.h"
#include "save_game/hunter_block.h"
#include "save_game/owned_from_save.h"
#include "save_game/save_error.h"
#include "save_game/save_unlock.h"
#include "save_game/unlocked_save.h"
#include "search_session/loaded_game.h"
#include "search_session/out_of_reach.h"
#include "user_data/owned_list.h"

namespace {
    int failures = 0;
    int checks = 0;

    void check(const bool condition, const std::string& what, const int line) {
        checks++;
        if (!condition) {
            failures++;
            std::cerr << "FAIL (line " << line << "): " << what << "\n";
        }
    }

#define CHECK(expression) check((expression), #expression, __LINE__)

    std::optional<save_game::save_error::reason> reason_of(const std::function<void()>& action) {
        try {
            action();
        }
        catch (const save_game::save_error& error) {
            return error.get_reason();
        }
        return std::nullopt;
    }

    void unlock_matches_fucl(const std::filesystem::path& save, const std::filesystem::path& database) {
        const user_data::loaded_game game = user_data::loaded_game::load(database);
        const std::string file = save_game::read_file(save);
        const std::optional<save_game::save_error::reason> refused = reason_of([&] { (void) save_game::unlock(file, game.get_save_cipher()); });
        CHECK(refused == std::nullopt);
        if (refused) {
            return;
        }
        const save_game::unlocked_save unlocked = save_game::unlock(file, game.get_save_cipher());
        CHECK(unlocked.get_region() == save_game::region::western);
        CHECK(unlocked.get_data() == save_game::read_file(save.parent_path() / "MHP2NDG.plain"));
    }

    // the different names of the pieces and decorations with a recipe the smithy shows
    std::pair<int, int> shown_names(const user_data::loaded_game& game, const user_data::owned_list& owned) {
        std::set<int> obtained;
        std::map<int, int> counts;
        for (const user_data::material_entry& material : game.get_materials()) {
            if (std::ranges::contains(owned.get_progress()->get_obtained(), material.get_name())) {
                obtained.insert(material.get_item_id());
            }
            for (const user_data::owned_material& have : owned.get_materials()) {
                if (have.get_name() == material.get_name()) {
                    counts.emplace(material.get_item_id(), have.get_count());
                }
            }
        }
        const auto shown = [&](const user_data::gear_ref& gear) {
            return std::ranges::any_of(game.get_smithy().recipes_of(gear), [&](const user_data::smithy_recipe& recipe) {
                return user_data::is_shown(recipe, obtained, counts, owned.get_progress()->get_level());
            });
        };
        std::set<std::string> pieces;
        for (const data_structures::armor_piece_record& record : game.get_data().get_armor_pieces()) {
            if (shown({user_data::gear_kind::piece, record.get_piece()->get_id()})) {
                pieces.insert(record.get_piece()->get_name());
            }
        }
        const auto decorations = std::ranges::count_if(game.get_decoration_lookup(), [&](const auto& entry) { return shown({user_data::gear_kind::decoration, entry.first}); });
        return {static_cast<int>(pieces.size()), static_cast<int>(decorations)};
    }

    // the owned lists of the three hunters against expected.tsv, which fucl wrote from the same save
    void hunters_match_fucl(const std::filesystem::path& save, const std::filesystem::path& database) {
        const user_data::loaded_game game = user_data::loaded_game::load(database);
        std::ifstream expected_file(save.parent_path() / "expected.tsv");
        CHECK(expected_file.good());
        std::set<std::string> material_names;
        for (const user_data::material_entry& material : game.get_materials()) {
            material_names.insert(material.get_name());
        }
        struct expected_hunter {
            std::string name;
            std::vector<std::pair<std::string, int>> materials;
            std::vector<std::tuple<std::string, int, int>> decorations;
            std::vector<std::tuple<int, std::string, int>> armor;
            std::vector<std::tuple<bool, std::string, int>> weapons;
        };
        std::array<expected_hunter, 3> expected;
        std::string line;
        while (std::getline(expected_file, line)) {
            std::vector<std::string> parts;
            std::size_t start = 0;
            for (std::size_t tab; (tab = line.find('\t', start)) != std::string::npos; start = tab + 1) {
                parts.push_back(line.substr(start, tab - start));
            }
            parts.push_back(line.substr(start));
            expected_hunter& hunter = expected.at(std::stoul(parts.at(1)));
            if (parts.at(0) == "hunter") {
                hunter.name = parts.at(2);
            }
            else if (parts.at(0) == "material" && material_names.contains(parts.at(2))) {
                hunter.materials.emplace_back(parts.at(2), std::stoi(parts.at(3)));
            }
            else if (parts.at(0) == "decoration") {
                hunter.decorations.emplace_back(parts.at(2), std::stoi(parts.at(3)), std::stoi(parts.at(4)));
            }
            else if (parts.at(0) == "armor") {
                const int kind = std::stoi(parts.at(2));
                hunter.armor.emplace_back(kind == 0 ? 5 : kind, parts.at(3), std::stoi(parts.at(4)));
            }
            else if (parts.at(0) == "weapon") {
                hunter.weapons.emplace_back(parts.at(2) == "6", parts.at(3), std::stoi(parts.at(4)));
            }
        }
        const std::vector<save_game::hunter_block> hunters = save_game::hunters_of(save_game::unlock(save_game::read_file(save), game.get_save_cipher()));
        CHECK(hunters.size() == 3);
        for (std::size_t slot = 0; slot < hunters.size() && slot < 3; slot++) {
            expected_hunter& want = expected.at(slot);
            CHECK(hunters.at(slot).get_name() == want.name);
            // fucl does not list the sex and the money, the player compares them with the game
            std::cout << "hunter " << slot << " " << hunters.at(slot).get_name() << " " << (hunters.at(slot).get_sex() == search_logic::hunter_sex::male ? "male" : "female")
                      << " " << hunters.at(slot).get_money() << " level " << hunters.at(slot).get_level() << "\n";
            CHECK(hunters.at(slot).get_level() == std::vector<int>({2, 13, 3}).at(slot));
            const user_data::owned_list owned = save_game::owned_from(hunters.at(slot), game);
            // what the smithy shows them, counted by a script of its own from BOOT.BIN and MHP2NDG.plain
            const auto [pieces_shown, decorations_shown] = shown_names(game, owned);
            const user_data::out_of_reach out = user_data::find_out_of_reach(game, owned, hunters.at(slot).get_sex());
            std::cout << "  the smithy shows " << pieces_shown << " pieces and " << decorations_shown << " decorations, out of reach are " << out.get_pieces().size() << " and "
                      << out.get_decorations().size() << "\n";
            CHECK(pieces_shown == std::vector<int>({141, 1995, 224}).at(slot));
            CHECK(decorations_shown == std::vector<int>({32, 164, 32}).at(slot));
            std::vector<std::pair<std::string, int>> materials;
            for (const user_data::owned_material& material : owned.get_materials()) {
                materials.emplace_back(material.get_name(), material.get_count());
            }
            std::ranges::sort(want.materials);
            CHECK(materials == want.materials);
            std::vector<std::tuple<std::string, int, int>> decorations;
            for (const user_data::owned_decoration& decoration : owned.get_decorations()) {
                decorations.emplace_back(decoration.get_name(), decoration.get_in_box(), decoration.get_attached());
            }
            std::ranges::sort(want.decorations);
            CHECK(decorations == want.decorations);
            std::vector<std::tuple<int, std::string, int>> armor;
            for (const user_data::owned_armor& piece : owned.get_armor()) {
                armor.emplace_back(piece.get_type(), piece.get_name(), piece.get_level());
            }
            std::ranges::sort(armor);
            std::ranges::sort(want.armor);
            CHECK(armor == want.armor);
            std::ranges::sort(want.weapons, {}, [](const auto& weapon) { return std::make_pair(std::get<1>(weapon), std::get<0>(weapon)); });
            CHECK(owned.get_weapons().size() == want.weapons.size());
            for (std::size_t i = 0; i < owned.get_weapons().size() && i < want.weapons.size(); i++) {
                const user_data::owned_weapon& weapon = owned.get_weapons().at(i);
                const auto& [ranged, name, field] = want.weapons.at(i);
                CHECK(weapon.is_ranged() == ranged && weapon.get_name() == name);
                if (weapon.get_bowgun()) {
                    using data_structures::bowgun_attachment;
                    const data_structures::bowgun_state& state = *weapon.get_bowgun();
                    CHECK(state.get_stage() == (field & 0xF));
                    CHECK(state.has(bowgun_attachment::silencer) == ((field & 0x10) != 0));
                    CHECK((state.has(bowgun_attachment::long_barrel) || state.has(bowgun_attachment::power_barrel)) == ((field & 0x20) != 0));
                    CHECK(state.has(bowgun_attachment::zoom_scope) == ((field & 0x40) != 0));
                    CHECK(state.has(bowgun_attachment::shield) == ((field & 0x80) != 0));
                }
                else {
                    CHECK(field == 0);
                }
            }
        }
        // the lists are sorted by name
        const user_data::owned_list first = save_game::owned_from(hunters.at(0), game);
        CHECK(std::ranges::is_sorted(first.get_materials(), {}, &user_data::owned_material::get_name));
        CHECK(std::ranges::is_sorted(first.get_armor(), {}, &user_data::owned_armor::get_name));
    }
}

int main(const int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: mhfu_save_check <MHP2NDG.BIN> <game data>\n";
        return 2;
    }
    // game data of another schema or a file that is no save end with a message, not std::terminate
    try {
        unlock_matches_fucl(argv[1], argv[2]);
        hunters_match_fucl(argv[1], argv[2]);
    }
    catch (const std::exception& error) {
        std::cerr << "mhfu_save_check: " << error.what() << "\n";
        return 1;
    }
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures > 0 ? 1 : 0;
}
