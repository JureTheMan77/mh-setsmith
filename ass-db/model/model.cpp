#include "model.h"
#include "guide_tables.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <stdexcept>
#include <utility>

#include "common/felyne_quests.h"
#include "common/string_tools.h"

namespace {
    using model::value;

    const std::vector<std::pair<game::piece_type, std::string>> piece_types = {
        {game::piece_type::helmet, "Helmet"},
        {game::piece_type::plate, "Plate"},
        {game::piece_type::gauntlets, "Gauntlets"},
        {game::piece_type::waist, "Waist"},
        {game::piece_type::leggings, "Leggings"},
    };

    // Torso Inc has no threshold in the game and gets none here, the searcher reads the skill by name
    const std::string torso_inc = "Torso Inc";

    // one place for everything that is needed while the tables are filled
    struct context {
        explicit context(const game::data& from_game) : game(from_game) {}

        const game::data& game;
        model::database out;

        std::map<std::pair<game::piece_type, std::string>, int> piece_ids; // (type, name in the game) -> id
        std::map<std::string, int> decoration_ids;
        std::map<std::pair<bool, int>, int> weapon_ids;
        std::map<std::string, int> skill_numbers; // name in the game -> skill number, which is the id
        std::map<std::pair<int, int>, int> threshold_by_value; // (skill number, value) -> id
        std::map<int, std::pair<std::string, std::vector<game::upgrade_step>>> piece_upgrades; // piece id -> (name, steps)
        int torso_inc_skill = 0;
    };

    // A table is filled as a local and only then handed over. Holding a reference into the vector of
    // tables while another one is added would leave that reference dangling.
    model::table new_table(const std::string& name, std::vector<std::string> columns) {
        return {name, std::move(columns), {}};
    }

    void keep(context& state, model::table table) {
        state.out.tables.push_back(std::move(table));
    }

    void note(context& state, const std::string& line) {
        state.out.notes.push_back(line);
    }

    std::string trimmed(const std::string& name) {
        return util::string_tools::trim(name);
    }

    // the weapon classes of the game: both bowguns and the bow are ranged, the others blade weapons
    constexpr int heavy_bowgun_class = 1;
    constexpr int light_bowgun_class = 5;
    constexpr int bow_class = 10;

    bool is_class_of(const bool ranged, const int weapon_class) {
        const bool ranged_class = weapon_class == heavy_bowgun_class || weapon_class == light_bowgun_class || weapon_class == bow_class;
        return weapon_class >= 0 && weapon_class <= bow_class && ranged_class == ranged;
    }

    // WEAPON_ATTRIBUTES.KIND
    std::string attribute_text(const game::attribute_kind kind) {
        switch (kind) {
            case game::attribute_kind::fire: return "fire";
            case game::attribute_kind::water: return "water";
            case game::attribute_kind::thunder: return "thunder";
            case game::attribute_kind::dragon: return "dragon";
            case game::attribute_kind::ice: return "ice";
            case game::attribute_kind::poison: return "poison";
            case game::attribute_kind::paralysis: return "paralysis";
            case game::attribute_kind::sleep: return "sleep";
        }
        throw std::logic_error("Unknown weapon attribute");
    }

    std::string bowgun_name(const game::data& game, const int index) {
        for (const game::weapon& weapon : game.weapons) {
            if (weapon.ranged && weapon.index == index) {
                return trimmed(weapon.name);
            }
        }
        return std::to_string(index);
    }

    ////
    //// Types, skills and their thresholds
    ////

    void build_types(context& state) {
        model::table table = new_table("ARMOR_PIECE_TYPES", {"ID", "TYPE"});
        for (const auto& [id, name] : piece_types) {
            table.rows.push_back({value::number(std::to_underlying(id)), value::text(name)});
        }
        keep(state, std::move(table));
    }

    void build_skills(context& state) {
        model::table table = new_table("SKILLS", {"ID", "NAME"});
        for (size_t number = 1; number < state.game.skill_names.size(); number++) {
            const std::string name = trimmed(state.game.skill(static_cast<int>(number)));
            if (!state.skill_numbers.emplace(name, static_cast<int>(number)).second) {
                throw std::runtime_error("The game holds two skills called " + name);
            }
            if (name == torso_inc) {
                state.torso_inc_skill = static_cast<int>(number);
            }
            table.rows.push_back({value::number(static_cast<long long>(number)), value::text(name)});
        }
        if (state.torso_inc_skill == 0) {
            throw std::runtime_error("The game holds no skill called " + torso_inc + ", which the searcher needs");
        }
        keep(state, std::move(table));
    }

    void build_thresholds(context& state) {
        model::table table = new_table("SKILL_THRESHOLDS", {"ID", "SKILL_ID", "VALUE", "NAME"});
        for (const game::threshold& threshold : state.game.thresholds) {
            const std::string name = trimmed(threshold.name);
            // the name index of the game is the id, which keeps the ids stable between runs
            const int id = threshold.name_index;
            if (!state.threshold_by_value.emplace(std::make_pair(threshold.skill_number, threshold.value), id).second) {
                throw std::runtime_error(std::format("Skill {} has two thresholds at {}", state.game.skill(threshold.skill_number), threshold.value));
            }
            table.rows.push_back({value::number(id), value::number(threshold.skill_number), value::number(threshold.value), value::text(name)});
        }
        note(state, std::format("thresholds {} from the game", state.game.thresholds.size()));
        keep(state, std::move(table));
    }

    ////
    //// Pieces, decorations and their skills
    ////

    void build_pieces(context& state) {
        model::table pieces = new_table("ARMOR_PIECES",
                                         {"ID", "TYPE", "NAME", "DEFENCE", "FIRE_RESISTANCE", "THUNDER_RESISTANCE", "DRAGON_RESISTANCE", "WATER_RESISTANCE", "ICE_RESISTANCE", "MALE_EQUIP",
                                          "FEMALE_EQUIP", "BLADEMASTER", "GUNNER", "RARITY", "DECORATION_SLOTS", "PRICE", "DESCRIPTION"});
        model::table skills = new_table("ARMOR_PIECE_SKILLS", {"ID", "ARMOR_PIECE_ID", "SKILL_ID", "SKILL_POINTS"});

        // The game holds one record per gender for the Guild Guard pieces, under the same name. The
        // database keys on type and name, so the records are merged and every flag that any of them
        // sets is set. Everything else has to be equal,
        // and where it is not, the run says so instead of quietly picking one.
        std::vector<game::piece> merged;
        std::map<std::pair<game::piece_type, std::string>, size_t> position;
        size_t joined = 0;
        for (const game::piece& piece : state.game.pieces) {
            const std::pair<game::piece_type, std::string> key{piece.type, trimmed(piece.name)};
            const auto found = position.find(key);
            if (found == position.end()) {
                position.emplace(key, merged.size());
                merged.push_back(piece);
                continue;
            }
            joined++;
            game::piece& kept = merged.at(found->second);
            const bool same_class = kept.blademaster == piece.blademaster && kept.gunner == piece.gunner;
            kept.male = kept.male || piece.male;
            kept.female = kept.female || piece.female;
            kept.blademaster = kept.blademaster || piece.blademaster;
            kept.gunner = kept.gunner || piece.gunner;
            if (!same_class) {
                note(state, "the records of " + key.second + " disagree about the class, the merged piece allows both");
            }
            // one price and one row of upgrade steps per piece, so a disagreement cannot be kept quietly
            const auto same_step = [](const game::upgrade_step& a, const game::upgrade_step& b) {
                return a.level == b.level && a.price == b.price && a.item_index == b.item_index && a.amount == b.amount && a.extended == b.extended;
            };
            if (kept.price != piece.price || !std::ranges::equal(kept.upgrades, piece.upgrades, same_step)) {
                throw std::runtime_error("The records of " + key.second + " differ in price or upgrade steps");
            }
            if (kept.defence != piece.defence || kept.slots != piece.slots || kept.rarity != piece.rarity || kept.skills.size() != piece.skills.size()) {
                note(state, "the records of " + key.second + " differ in more than the flags, only the first one is kept");
            }
        }

        int next_id = 0;
        int next_skill_id = 0;
        size_t doubled_skills = 0;
        for (const game::piece& piece : merged) {
            const std::string name = trimmed(piece.name);
            const std::pair<game::piece_type, std::string> key{piece.type, name};
            const int id = ++next_id;
            state.piece_ids.emplace(key, id);
            pieces.rows.push_back({
                value::number(id), value::number(std::to_underlying(piece.type)), value::text(name), value::number(piece.defence), value::number(piece.fire), value::number(piece.thunder), value::number(piece.dragon),
                value::number(piece.water), value::number(piece.ice), value::flag(piece.male), value::flag(piece.female), value::flag(piece.blademaster), value::flag(piece.gunner),
                value::number(piece.rarity), value::number(piece.slots), value::number(piece.price), value::text(piece.description)
            });
            state.piece_upgrades.emplace(id, std::make_pair(name, piece.upgrades));

            std::set<int> seen;
            for (const game::skill_points& skill : piece.skills) {
                if (!seen.insert(skill.skill_number).second) {
                    doubled_skills++;
                    continue;
                }
                skills.rows.push_back({value::number(++next_skill_id), value::number(id), value::number(skill.skill_number), value::number(skill.points)});
            }
        }
        note(state, std::format("pieces {}, {} records merged into a piece of the same name, skill rows {}", pieces.rows.size(), joined, skills.rows.size()));
        if (doubled_skills > 0) {
            note(state, std::format("pieces with the same skill twice in their record: {} rows dropped", doubled_skills));
        }
        // every record of the game keeps its number, the merged ones point at the same piece
        model::table indexes = new_table("ARMOR_GAME_INDEXES", {"TYPE", "GAME_INDEX", "ARMOR_PIECE_ID", "BOX_ORDER"});
        for (const game::piece& piece : state.game.pieces) {
            indexes.rows.push_back({value::number(std::to_underlying(piece.type)), value::number(piece.index), value::number(state.piece_ids.at({piece.type, trimmed(piece.name)})),
                                    value::number(piece.box_order)});
        }
        note(state, std::format("armor game indexes {}", indexes.rows.size()));
        keep(state, std::move(pieces));
        keep(state, std::move(skills));
        keep(state, std::move(indexes));
    }

    void build_combinations(context& state) {
        model::table table = new_table("COMBINATION", {"ID", "FIRST_ID", "SECOND_ID", "RESULT_ID", "CHANCE", "LEAST", "MOST", "ALCHEMY"});
        for (std::size_t index = 0; index < state.game.combinations.size(); index++) {
            const game::combination& one = state.game.combinations.at(index);
            table.rows.push_back({value::number(static_cast<long long>(index)), value::number(one.first), value::number(one.second), value::number(one.result), value::number(one.chance),
                                  value::number(one.least), value::number(one.most), value::flag(one.alchemy)});
        }
        note(state, std::format("combinations {}", table.rows.size()));
        keep(state, std::move(table));
    }

    void build_decorations(context& state) {
        model::table decorations = new_table("DECORATIONS", {"ID", "ITEM_ID", "NAME", "SLOT_SIZE", "COLOR", "PRICE"});
        model::table skills = new_table("DECORATION_SKILLS", {"ID", "DECORATION_ID", "SKILL_ID", "SKILL_POINTS"});
        int next_id = 0;
        int next_skill_id = 0;
        for (const game::decoration& decoration : state.game.decorations) {
            const std::string name = trimmed(decoration.name);
            const int id = ++next_id;
            if (!state.decoration_ids.emplace(name, id).second) {
                throw std::runtime_error("The game holds two decorations called " + name);
            }
            decorations.rows.push_back({value::number(id), value::number(decoration.item_index), value::text(name), value::number(decoration.slot_size), value::number(decoration.colour),
                                       value::number(decoration.price)});
            std::set<int> seen;
            for (const game::skill_points& skill : decoration.skills) {
                if (!seen.insert(skill.skill_number).second) {
                    continue;
                }
                skills.rows.push_back({value::number(++next_skill_id), value::number(id), value::number(skill.skill_number), value::number(skill.points)});
            }
        }
        note(state, std::format("decorations {}, skill rows {}", decorations.rows.size(), skills.rows.size()));
        keep(state, std::move(decorations));
        keep(state, std::move(skills));
    }

    ////
    //// Items, materials and weapons
    ////

    void build_items(context& state) {
        model::table table = new_table("ITEM", {"ID", "NAME", "ICON", "COLOR", "DESCRIPTION", "RARITY", "CARRY", "PRICE", "SELL_PRICE", "POKKE_POINTS"});
        if (state.game.item_looks.size() != state.game.item_names.size()) {
            throw std::runtime_error(std::format("The game has {} item names but {} item icons", state.game.item_names.size(), state.game.item_looks.size()));
        }
        if (state.game.item_descriptions.size() != state.game.item_names.size()) {
            throw std::runtime_error(std::format("The game has {} item names but {} item descriptions", state.game.item_names.size(), state.game.item_descriptions.size()));
        }
        if (state.game.item_records.size() != state.game.item_names.size()) {
            throw std::runtime_error(std::format("The game has {} item names but {} item records", state.game.item_names.size(), state.game.item_records.size()));
        }
        // item 0 is the empty slot of a recipe, not an item, and the item index is the id
        for (size_t index = 1; index < state.game.item_names.size(); index++) {
            const game::item_look& look = state.game.item_looks.at(index);
            const game::item_record& record = state.game.item_records.at(index);
            table.rows.push_back({value::number(static_cast<long long>(index)), value::text(trimmed(state.game.item(static_cast<int>(index)))), value::number(look.icon),
                                  value::number(look.colour), value::text(state.game.item_descriptions.at(index)), value::number(record.rarity), value::number(record.carry), value::number(record.price),
                                  value::number(record.sell_price), value::number(record.pokke_points)});
        }
        note(state, std::format("items {}", table.rows.size()));
        keep(state, std::move(table));
    }

    bool ticket_recipe(const context& state, const game::recipe& materials) {
        for (const game::material& material : materials) {
            if (game::is_ticket(state.game.item(material.item_index))) {
                return true;
            }
        }
        return false;
    }

    std::string rule_name(const game::recipe_rule rule) {
        switch (rule) {
            case game::recipe_rule::keys: return "keys";
            case game::recipe_rule::always: return "always";
            case game::recipe_rule::last_quest: return "last_quest";
        }
        throw std::logic_error("a recipe without a rule");
    }

    void build_piece_materials(context& state) {
        model::table table = new_table("ARMOR_PIECE_MATERIALS", {"ID", "ARMOR_PIECE_ID", "ITEM_ID", "AMOUNT", "UPGRADE", "VARIANT", "KEY_MATERIAL", "RULE"});
        // the pieces of the game in the order the reader found them, so a recipe can be looked up by position
        std::map<std::pair<game::piece_type, int>, std::string> name_of;
        for (const game::piece& piece : state.game.pieces) {
            name_of.emplace(std::make_pair(piece.type, piece.index), trimmed(piece.name));
        }
        int next_id = 0;
        // the different recipes of each piece so far, the position is the variant
        std::map<int, std::vector<const game::piece_recipe*>> variants;
        const auto same = [](const game::recipe& one, const game::recipe& other) {
            return std::ranges::equal(one, other, [](const game::material& a, const game::material& b) {
                return a.item_index == b.item_index && a.amount == b.amount;
            });
        };
        for (const game::piece_recipe& recipe : state.game.piece_recipes) {
            // a recipe that matched nothing would vanish without a trace, so the import stops
            const auto named = name_of.find({recipe.type, recipe.index});
            if (named == name_of.end()) {
                throw std::runtime_error(std::format("The recipe of piece {} of type {} matches no piece of the game", recipe.index, std::to_underlying(recipe.type)));
            }
            const auto piece = state.piece_ids.at({recipe.type, named->second});
            // the two records of a merged Guild Guard piece carry the same recipe, which is one variant
            std::vector<const game::piece_recipe*>& known = variants[piece];
            const auto twin = std::ranges::find_if(known, [&](const game::piece_recipe* other) { return same(other->materials, recipe.materials); });
            if (twin != known.end()) {
                if ((*twin)->rule != recipe.rule || !std::ranges::equal((*twin)->materials, recipe.materials, {}, &game::material::key, &game::material::key)) {
                    throw std::runtime_error("The merged recipes of " + named->second + " are shown by different rules");
                }
                continue;
            }
            const long long variant = static_cast<long long>(known.size());
            known.push_back(&recipe);
            const bool upgrade = ticket_recipe(state, recipe.materials);
            for (const game::material& material : recipe.materials) {
                table.rows.push_back({
                    value::number(++next_id), value::number(piece), value::number(material.item_index), value::number(material.amount), value::flag(upgrade),
                    value::number(variant), value::flag(material.key), value::text(rule_name(recipe.rule))
                });
            }
        }
        note(state, std::format("armor piece materials {} rows from {} recipes", table.rows.size(), state.game.piece_recipes.size()));
        keep(state, std::move(table));
    }

    void build_decoration_materials(context& state) {
        model::table table = new_table("DECORATION_MATERIALS", {"ID", "DECORATION_ID", "ITEM_ID", "AMOUNT", "VARIANT", "KEY_MATERIAL", "RULE"});
        int next_id = 0;
        std::set<std::tuple<int, int, int>> seen;
        for (const game::decoration_recipe& recipe : state.game.decoration_recipes) {
            const auto decoration = state.decoration_ids.find(trimmed(state.game.item(recipe.item_index)));
            if (decoration == state.decoration_ids.end()) {
                throw std::runtime_error("A decoration recipe points at " + state.game.item(recipe.item_index) + ", which is no decoration of the model");
            }
            for (const game::material& material : recipe.materials) {
                if (!seen.insert({decoration->second, material.item_index, recipe.variant}).second) {
                    continue;
                }
                table.rows.push_back({
                    value::number(++next_id), value::number(decoration->second), value::number(material.item_index), value::number(material.amount), value::number(recipe.variant),
                    value::flag(material.key), value::text(rule_name(recipe.rule))
                });
            }
        }
        note(state, std::format("decoration materials {} rows from {} recipes", table.rows.size(), state.game.decoration_recipes.size()));
        keep(state, std::move(table));
    }

    void build_weapons(context& state) {
        model::table weapons = new_table("WEAPON", {"ID", "GAME_INDEX", "RANGED", "NAME", "RARITY", "PRICE", "ATTACK", "DECORATION_SLOTS", "CLASS", "DEFENCE", "AFFINITY", "ATTACK_FACTOR", "DESCRIPTION", "BOX_ORDER"});
        model::table attributes = new_table("WEAPON_ATTRIBUTES", {"WEAPON_ID", "POSITION", "KIND", "VALUE"});
        model::table sharpness = new_table("WEAPON_SHARPNESS", {"WEAPON_ID", "LEVEL", "RED", "ORANGE", "YELLOW", "GREEN", "BLUE", "WHITE", "PURPLE"});
        model::table bowgun_rows = new_table("WEAPON_BOWGUNS", {"WEAPON_ID", "RELOAD", "RECOIL", "STAGE_1", "STAGE_2", "STAGE_3", "STAGE_4", "STAGE_5", "SHOT_SPEED", "SHOT_REACH", "SHOT_SPREAD", "SHOT_FALL", "SHOT_SWAY"});
        model::table shots = new_table("WEAPON_SHOTS", {"WEAPON_ID", "LEVEL", "KIND", "EXTRA"});
        int next_id = 0;
        std::set<std::pair<bool, int>> bowguns;
        for (const game::weapon& weapon : state.game.weapons) {
            if (!is_class_of(weapon.ranged, weapon.weapon_class)) {
                throw std::runtime_error(std::format("The {} weapon {} has the class {}, which is no class of its kind", std::string(weapon.ranged ? "ranged" : "blade"), trimmed(weapon.name), weapon.weapon_class));
            }
            if (weapon.ranged && weapon.weapon_class != bow_class) {
                bowguns.insert({weapon.ranged, weapon.index});
            }
            const int id = ++next_id;
            state.weapon_ids.emplace(std::make_pair(weapon.ranged, weapon.index), id);
            weapons.rows.push_back({
                value::number(id), value::number(weapon.index), value::flag(weapon.ranged), value::text(trimmed(weapon.name)), value::number(weapon.rarity), value::number(weapon.price),
                value::number(weapon.attack), value::number(weapon.slots), value::number(weapon.weapon_class), value::number(weapon.defence), value::number(weapon.affinity),
                value::number(weapon.attack_factor), value::text(weapon.description), value::number(weapon.box_order)
            });
            for (size_t position = 0; position < weapon.attributes.size(); position++) {
                const game::weapon_attribute& one = weapon.attributes.at(position);
                attributes.rows.push_back({value::number(id), value::number(static_cast<long long>(position)), value::text(attribute_text(one.kind)), value::number(one.value)});
            }
            if (weapon.sharpness) {
                std::vector<value> row = {value::number(id), value::number(weapon.sharpness->level)};
                std::ranges::transform(weapon.sharpness->bounds, std::back_inserter(row), [](const int bound) { return value::number(bound); });
                sharpness.rows.push_back(std::move(row));
            }
            if (weapon.bowgun) {
                std::vector<value> row = {value::number(id), value::number(weapon.bowgun->reload), value::number(weapon.bowgun->recoil)};
                std::ranges::transform(weapon.bowgun->stage_attack, std::back_inserter(row), [](const int attack) { return value::number(attack); });
                row.push_back(value::real(weapon.bowgun->shot_speed));
                row.push_back(value::real(weapon.bowgun->shot_reach));
                row.push_back(value::real(weapon.bowgun->shot_spread));
                row.push_back(value::real(weapon.bowgun->shot_fall));
                row.push_back(value::real(weapon.bowgun->shot_sway));
                bowgun_rows.rows.push_back(std::move(row));
            }
            for (size_t level = 0; level < weapon.shots.size(); level++) {
                shots.rows.push_back({value::number(id), value::number(static_cast<long long>(level) + 1), value::number(weapon.shots.at(level)),
                                      value::flag(level >= static_cast<size_t>(weapon.charge_levels))});
            }
        }

        model::table upgrades = new_table("WEAPON_UPGRADE", {"ID", "FROM_ID", "TO_ID"});
        int next_upgrade_id = 0;
        std::set<std::pair<int, int>> edges;
        for (const game::weapon_upgrade& upgrade : state.game.weapon_upgrades) {
            const int from = state.weapon_ids.at({upgrade.ranged, upgrade.index});
            for (const int child : upgrade.children) {
                // bowguns are refitted outside the tree, an upgrade with one means the tree was misread
                for (const int end : {upgrade.index, child}) {
                    if (bowguns.contains({upgrade.ranged, end})) {
                        throw std::runtime_error("The weapon upgrade tree holds the bowgun " + bowgun_name(state.game, end));
                    }
                }
                const int to = state.weapon_ids.at({upgrade.ranged, child});
                if (!edges.insert({from, to}).second) {
                    continue;
                }
                upgrades.rows.push_back({value::number(++next_upgrade_id), value::number(from), value::number(to)});
            }
        }

        std::map<int, std::string> weapon_names;
        for (const game::weapon& weapon : state.game.weapons) {
            weapon_names.emplace(state.weapon_ids.at({weapon.ranged, weapon.index}), trimmed(weapon.name));
        }
        model::table materials = new_table("WEAPON_MATERIALS", {"ID", "WEAPON_ID", "ITEM_ID", "AMOUNT", "KIND", "KEY_MATERIAL", "RULE"});
        int next_material_id = 0;
        std::set<std::tuple<int, int, std::string>> seen;
        const auto append = [&](const int weapon, const game::recipe& recipe, const std::string& kind, const value& rule) {
            for (const game::material& material : recipe) {
                // one recipe per weapon and kind fits the table, a second one would merge into the first
                if (!seen.insert({weapon, material.item_index, kind}).second) {
                    throw std::runtime_error("Weapon " + weapon_names.at(weapon) + " has " + state.game.item(material.item_index) + " twice in its " + kind + " materials");
                }
                materials.rows.push_back({
                    value::number(++next_material_id), value::number(weapon), value::number(material.item_index), value::number(material.amount), value::text(kind),
                    value::flag(material.key), rule
                });
            }
        };
        for (const game::weapon_recipe& recipe : state.game.weapon_recipes) {
            // as with armor, the second recipe of a weapon swaps materials for a ticket
            append(state.weapon_ids.at({recipe.ranged, recipe.index}), recipe.materials, ticket_recipe(state, recipe.materials) ? "ticket" : "forge", value::text(rule_name(recipe.rule)));
        }
        for (const game::weapon_upgrade& upgrade : state.game.weapon_upgrades) {
            append(state.weapon_ids.at({upgrade.ranged, upgrade.index}), upgrade.materials, "upgrade", value::null());
        }
        note(state, std::format("weapons {}, upgrades {}, material rows {}", weapons.rows.size(), upgrades.rows.size(), materials.rows.size()));
        keep(state, std::move(weapons));
        keep(state, std::move(attributes));
        keep(state, std::move(sharpness));
        keep(state, std::move(bowgun_rows));
        keep(state, std::move(shots));
        keep(state, std::move(upgrades));
        keep(state, std::move(materials));
    }

    // every recipe listed as ?????? has its draw and every draw its recipe
    void build_weapon_draws(context& state) {
        model::table table = new_table("WEAPON_DRAWS", {"ID", "WEAPON_ID", "ITEM_ID", "AMOUNT", "CHANCE"});
        std::map<std::pair<bool, int>, int> amounts;
        for (const game::stone_recipe& recipe : state.game.stone_recipes) {
            if (recipe.materials.size() != 1 || recipe.rule != game::recipe_rule::keys) {
                throw std::runtime_error("A ?????? recipe takes other materials than one stone");
            }
            const game::material& stone = recipe.materials.front();
            if (!amounts.emplace(std::pair(recipe.ranged, stone.item_index), stone.amount).second) {
                throw std::runtime_error("Two ?????? recipes take " + state.game.item(stone.item_index));
            }
        }
        std::set<int> drawn;
        for (const game::weapon_draw& draw : state.game.weapon_draws) {
            const auto amount = amounts.extract({draw.ranged, draw.item_index});
            if (amount.empty()) {
                throw std::runtime_error(std::format("Item {} draws weapons without a recipe", draw.item_index));
            }
            for (const auto& [index, chance] : std::views::zip(draw.weapons, game::draw_chances)) {
                const auto weapon = state.weapon_ids.find({draw.ranged, index});
                if (weapon == state.weapon_ids.end()) {
                    throw std::runtime_error(std::format("{} draws weapon {}, which matches no weapon of the game", state.game.item(draw.item_index), index));
                }
                if (!drawn.insert(weapon->second).second) {
                    throw std::runtime_error(std::format("Weapon {} is drawn twice", weapon->second));
                }
                table.rows.push_back({value::number(static_cast<long long>(table.rows.size()) + 1), value::number(weapon->second), value::number(draw.item_index),
                                      value::number(amount.mapped()), value::number(chance)});
            }
        }
        if (!amounts.empty()) {
            throw std::runtime_error("The ?????? recipe of " + state.game.item(amounts.begin()->first.second) + " draws nothing");
        }
        note(state, std::format("drawn weapons {}", table.rows.size()));
        keep(state, std::move(table));
    }

    void build_piece_upgrades(context& state) {
        model::table table = new_table("ARMOR_UPGRADES", {"ID", "ARMOR_PIECE_ID", "LEVEL", "PRICE", "ITEM_ID", "AMOUNT", "EXTENDED"});
        int next_id = 0;
        for (const auto& [piece, named_steps] : state.piece_upgrades) {
            const auto& [name, steps] = named_steps;
            for (const game::upgrade_step& step : steps) {
                if (step.item_index < 1 || static_cast<size_t>(step.item_index) >= state.game.item_names.size()) {
                    throw std::runtime_error(std::format("Upgrade level {} of {} needs item {}, which the game does not hold", step.level, name, step.item_index));
                }
                table.rows.push_back({
                    value::number(++next_id), value::number(piece), value::number(step.level), value::number(step.price), value::number(step.item_index), value::number(step.amount),
                    value::flag(step.extended)
                });
            }
        }
        note(state, std::format("armor upgrade steps {}", table.rows.size()));
        keep(state, std::move(table));
    }

    void build_felyne(context& state) {
        std::map<std::pair<game::piece_type, int>, const game::piece*> record_of;
        for (const game::piece& piece : state.game.pieces) {
            record_of.emplace(std::make_pair(piece.type, piece.index), &piece);
        }
        model::table armor = new_table("FELYNE_ARMOR", {"ID", "ARMOR_PIECE_ID", "STAGE", "FEMALE"});
        std::set<std::tuple<int, int, bool>> seen_pieces;
        for (const game::felyne_piece& offer : state.game.felyne_pieces) {
            const auto record = record_of.find({offer.type, offer.index});
            if (record == record_of.end()) {
                throw std::runtime_error(std::format("The Felyne sells piece {} of type {}, which matches no piece of the game", offer.index, std::to_underlying(offer.type)));
            }
            const std::string name = trimmed(record->second->name);
            const int piece = state.piece_ids.at({offer.type, name});
            // the list of one sex holding a record the other sex wears would mean the lists are not split by sex
            if (offer.female ? !record->second->female : !record->second->male) {
                throw std::runtime_error("The Felyne list for " + std::string(offer.female ? "women" : "men") + " holds " + name + ", which they cannot wear");
            }
            if (!seen_pieces.insert({piece, offer.stage, offer.female}).second) {
                continue;
            }
            armor.rows.push_back({value::number(static_cast<long long>(armor.rows.size()) + 1), value::number(piece), value::number(offer.stage), value::flag(offer.female)});
        }
        model::table weapons = new_table("FELYNE_WEAPONS", {"ID", "WEAPON_ID", "STAGE"});
        std::set<std::pair<int, int>> seen_weapons;
        for (const game::felyne_weapon& offer : state.game.felyne_weapons) {
            const auto weapon = state.weapon_ids.find({offer.ranged, offer.index});
            if (weapon == state.weapon_ids.end()) {
                throw std::runtime_error(std::format("The Felyne sells weapon {}, which matches no weapon of the game", offer.index));
            }
            if (!seen_weapons.insert({weapon->second, offer.stage}).second) {
                continue;
            }
            weapons.rows.push_back({value::number(static_cast<long long>(weapons.rows.size()) + 1), value::number(weapon->second), value::number(offer.stage)});
        }
        note(state, std::format("Felyne offers: armor {} rows, weapons {} rows", armor.rows.size(), weapons.rows.size()));
        keep(state, std::move(armor));
        keep(state, std::move(weapons));
    }

    // a quest repeats across subfiles of DATA.BIN, always under the same name
    void build_guide(context& state) {
        std::vector<model::table> tables = model::guide_tables(state.game);
        const model::table& quests = *std::ranges::find(tables, std::string("QUESTS"), &model::table::name);
        for (const int id : common::FELYNE_STAGE_QUESTS) {
            if (std::ranges::none_of(state.game.quests, [id](const game::quest& quest) { return quest.id == id; })) {
                throw std::runtime_error(std::format("The quest {}, which opens a stage of the Felyne, is not in the game", id));
            }
        }
        note(state, std::format("quests {}", quests.rows.size()));
        for (model::table& one : tables) {
            keep(state, std::move(one));
        }
    }

    void build_monsters(context& state) {
        model::table monsters = new_table("MONSTER", {"ID", "NAME", "ICON"});
        model::table parts = new_table("MONSTER_PART", {"MONSTER_ID", "POSITION", "CUT", "IMPACT", "SHOT", "FIRE", "WATER", "ICE", "THUNDER", "DRAGON", "STUN"});
        model::table poison = new_table("MONSTER_POISON", {"MONSTER_ID", "THRESHOLD", "DRAIN_FRAMES", "DRAIN", "TICK_DAMAGE", "LENGTH", "TICK_FRAMES", "GROWTH"});
        for (const game::monster& monster : state.game.monsters) {
            const value id = value::number(monster.kind);
            monsters.rows.push_back({id, value::text(trimmed(monster.name)), value::number(monster.icon)});
            for (size_t position = 0; position < monster.parts.size(); position++) {
                const game::monster_part& part = monster.parts.at(position);
                parts.rows.push_back({id, value::number(static_cast<long long>(position)), value::number(part.cut), value::number(part.impact), value::number(part.shot),
                                      value::number(part.fire), value::number(part.water), value::number(part.ice), value::number(part.thunder), value::number(part.dragon), value::number(part.stun)});
            }
            const game::monster_poison& one = monster.poison;
            poison.rows.push_back({id, value::number(one.threshold), value::number(one.drain_frames), value::number(one.drain), value::number(one.tick_damage),
                                   value::number(one.length), value::number(one.tick_frames), value::number(one.growth)});
        }
        note(state, std::format("monsters {}", monsters.rows.size()));
        keep(state, std::move(monsters));
        keep(state, std::move(parts));
        keep(state, std::move(poison));
    }

    std::string status_name(const game::status kind) {
        switch (kind) {
            case game::status::paralysis: return "paralysis";
            case game::status::stun: return "stun";
            case game::status::sleep: return "sleep";
        }
        throw std::runtime_error("A monster stops in no way of the game");
    }

    void build_rages(context& state) {
        model::table rages = new_table("MONSTER_RAGE", {"MONSTER_ID", "THRESHOLD", "LENGTH", "DEFENCE", "FACTOR_0", "FACTOR_1", "FACTOR_2", "FACTOR_3", "FACTOR_4", "FACTOR_5", "FACTOR_6", "FACTOR_7", "FACTOR_8",
                                                        "FACTOR_9", "FACTOR_10", "ATTACK"});
        for (const game::monster& monster : state.game.monsters) {
            if (monster.rage) {
                std::vector<value> row = {value::number(monster.kind), value::number(monster.rage->threshold), value::number(monster.rage->length), value::real(monster.rage->defence)};
                std::ranges::transform(monster.rage->factors, std::back_inserter(row), value::real);
                row.push_back(value::real(monster.rage->attack));
                rages.rows.push_back(std::move(row));
            }
        }
        keep(state, std::move(rages));
    }

    // MONSTER_STANCE.PHASE
    enum class phase { calm, rage, reaction, paralysed, stunned, asleep };

    phase phase_of(const game::status kind) {
        switch (kind) {
            case game::status::paralysis: return phase::paralysed;
            case game::status::stun: return phase::stunned;
            case game::status::sleep: return phase::asleep;
        }
        throw std::runtime_error("A monster stops in no way of the game");
    }

    constexpr int nothing_broken = -1;

    void add_stances(model::table& out, const int monster, const bool hard, const phase when, const int broken, const std::vector<game::body_stance>& stances) {
        for (size_t position = 0; position < stances.size(); position++) {
            const game::body_stance& one = stances.at(position);
            std::vector<value> row = {value::number(monster), value::flag(hard), value::number(std::to_underlying(when)), value::number(broken), value::number(static_cast<long long>(position)), value::number(one.frames), value::flag(one.near)};
            std::ranges::transform(one.low, std::back_inserter(row), [](const int low) { return low == game::out_of_reach ? value::null() : value::number(low); });
            out.rows.push_back(std::move(row));
        }
    }

    void add_attacks(model::table& out, const int monster, const game::fight_contacts& fight) {
        std::map<int, long long> positions;
        for (const game::attack_contact& one : fight.contacts) {
            out.rows.push_back({value::number(monster), value::flag(fight.hard), value::flag(fight.enraged), value::flag(fight.far), value::number(one.part), value::number(positions[one.part]++), value::number(one.kind), value::number(one.push), value::flag(one.needs_guard_inc), value::number(one.frames), one.away ? value::number(*one.away) : value::null(), value::real(one.count), value::real(one.might)});
        }
    }

    void build_ranks(context& state) {
        model::table ranks = new_table("MONSTER_RANK", {"MONSTER_ID", "RANK", "DAMAGE", "PART_HEALTH", "HEALTH", "QUEST_FRAMES", "HARD", "ATTACK"});
        for (const game::monster& monster : state.game.monsters) {
            for (const game::monster_rank& one : monster.ranks) {
                ranks.rows.push_back({value::number(monster.kind), value::number(one.rank), value::real(one.damage), value::real(one.part_health), value::number(one.health), value::number(one.quest_frames), value::flag(one.hard), value::real(one.attack)});
            }
        }
        keep(state, std::move(ranks));
    }

    void build_fights(context& state) {
        for (model::table& one : model::fight_tables(state.game.monsters)) {
            if (!one.rows.empty() && one.name == "MONSTER_STANCE") {
                note(state, std::format("stances {}", one.rows.size()));
            }
            else if (!one.rows.empty() && one.name == "MONSTER_ATTACK") {
                note(state, std::format("attacks {}", one.rows.size()));
            }
            keep(state, std::move(one));
        }
    }

    void build_songs(context& state) {
        model::table colours = new_table("NOTE", {"ID", "COLOUR"});
        for (size_t index = 0; index < state.game.note_colours.size(); index++) {
            colours.rows.push_back({value::number(static_cast<long long>(index) + 1), value::number(state.game.note_colours.at(index))});
        }
        model::table horns = new_table("WEAPON_NOTES", {"WEAPON_ID", "POSITION", "NOTE_ID"});
        for (const game::weapon& weapon : state.game.weapons) {
            for (size_t position = 0; position < weapon.notes.size(); position++) {
                horns.rows.push_back({value::number(state.weapon_ids.at({weapon.ranged, weapon.index})), value::number(static_cast<long long>(position)), value::number(weapon.notes.at(position))});
            }
        }
        model::table songs = new_table("SONG", {"ID", "EFFECT", "NAME"});
        model::table song_notes = new_table("SONG_NOTES", {"SONG_ID", "POSITION", "NOTE_ID"});
        for (size_t index = 0; index < state.game.songs.size(); index++) {
            const game::song& song = state.game.songs.at(index);
            const value id = value::number(static_cast<long long>(index));
            songs.rows.push_back({id, value::number(song.effect), value::text(trimmed(song.name))});
            for (size_t position = 0; position < song.notes.size(); position++) {
                song_notes.rows.push_back({id, value::number(static_cast<long long>(position)), value::number(song.notes.at(position))});
            }
        }
        note(state, std::format("songs {}", songs.rows.size()));
        keep(state, std::move(colours));
        keep(state, std::move(horns));
        keep(state, std::move(songs));
        keep(state, std::move(song_notes));
    }

    std::string_view kind_name(const game::hit_kind kind) {
        switch (kind) {
            case game::hit_kind::shell: return "shell";
            case game::hit_kind::wyvern: return "wyvern";
            case game::hit_kind::reload: return "reload";
            default: return "blade";
        }
    }

    void build_moves(context& state) {
        model::table animations = new_table("ANIMATION", {"CLASS", "NUMBER", "LENGTH"});
        for (const auto& [weapon_class, lengths] : state.game.animations) {
            for (const auto& [number, length] : lengths) {
                animations.rows.push_back({value::number(weapon_class), value::number(number), value::number(length.units)});
            }
        }
        std::map<std::pair<int, std::string>, long long> ids;
        for (const game::move& move : state.game.moves) {
            ids.emplace(std::pair(move.weapon_class, move.name), static_cast<long long>(ids.size()) + 1);
        }
        model::table moves = new_table("MOVE", {"ID", "CLASS", "NAME", "LABEL", "LENGTH", "SPIRIT", "BOUNCES"});
        model::table hits = new_table("MOVE_HIT", {"MOVE_ID", "POSITION", "KIND", "AT", "POWER", "FREEZE", "SPIRIT", "FACTOR", "WELL_TIMED", "STUN", "TOP"});
        model::table next = new_table("MOVE_NEXT", {"MOVE_ID", "NEXT_ID", "AT", "CHARGE", "SPIRIT_FROM", "SPIRIT_TO"});
        for (const game::move& move : state.game.moves) {
            const value id = value::number(ids.at({move.weapon_class, move.name}));
            moves.rows.push_back({id, value::number(move.weapon_class), value::text(move.name), value::text(move.label), value::number(move.length), value::number(move.spirit), value::flag(move.bounces)});
            for (size_t position = 0; position < move.hits.size(); position++) {
                const game::move_hit& hit = move.hits.at(position);
                hits.rows.push_back({id, value::number(static_cast<long long>(position)), value::text(std::string(kind_name(hit.kind))), value::number(hit.at), value::number(hit.power), value::number(hit.freeze),
                                     value::number(hit.spirit), value::number(hit.factor), value::flag(hit.well_timed), value::number(hit.stun), hit.top ? value::number(*hit.top) : value::null()});
            }
            for (const game::move_next& one : move.next) {
                next.rows.push_back({id, value::number(ids.at({move.weapon_class, one.name})), value::number(one.at), value::number(one.charge), value::number(one.spirit_from), value::number(one.spirit_to)});
            }
        }
        model::table values = new_table("CODE_VALUE", {"NAME", "VALUE"});
        for (const game::code_value& one : state.game.code_values) {
            values.rows.push_back({value::text(one.name), value::real(one.value)});
        }
        note(state, std::format("moves {}", moves.rows.size()));
        keep(state, std::move(animations));
        keep(state, std::move(moves));
        keep(state, std::move(hits));
        keep(state, std::move(next));
        keep(state, std::move(values));
    }

    std::string_view coating_name(const game::coating_kind kind) {
        switch (kind) {
            case game::coating_kind::power: return "power";
            case game::coating_kind::poison: return "poison";
            case game::coating_kind::paralysis: return "paralysis";
            case game::coating_kind::sleep: return "sleep";
            case game::coating_kind::close_range: return "close_range";
            default: return "paint";
        }
    }

    std::string flight_name(const game::flight_kind kind) {
        switch (kind) {
            case game::flight_kind::ends: return "ends";
            case game::flight_kind::goes_through: return "goes_through";
            case game::flight_kind::bounces: return "bounces";
            case game::flight_kind::bursts: return "bursts";
        }
        throw std::runtime_error("A shot flies in no way of the game");
    }

    // MOST_HITS to SWAY
    void add_flight(std::vector<value>& row, const game::flight& way) {
        constexpr size_t most_ranges = 5;
        row.insert(row.end(), {value::number(way.most_hits), value::text(flight_name(way.kind)), value::real(way.speed), value::real(way.speed_spread), value::real(way.slowed)});
        for (size_t range = 0; range < most_ranges; range++) {
            row.push_back(range < way.ranges.size() ? value::number(way.ranges.at(range)) : value::null());
        }
        row.insert(row.end(), {value::real(way.fall), value::real(way.fall_spread), value::number(way.fall_after), value::real(way.lift), value::real(way.sway)});
    }

    void build_shots(context& state) {
        model::table factors = new_table("CLASS_FACTOR", {"CLASS", "CUT", "IMPACT"});
        for (const game::class_factor& one : state.game.class_factors) {
            factors.rows.push_back({value::number(one.weapon_class), value::number(one.cut), value::number(one.impact)});
        }
        const auto shells_in = [](const std::string& name, const std::vector<game::shell>& shells) {
            model::table out = new_table(name, {"ROW_ID", "POWER", "FIRE"});
            for (const game::shell& one : shells) {
                out.rows.push_back({value::number(one.row), value::number(one.power), value::number(one.fire)});
            }
            return out;
        };
        model::table ammo = new_table("AMMO", {"ID", "NAME", "POWER", "KIND", "VALUE", "BY_ATTACK", "CARRIED", "RECOIL", "RELOAD", "BLAST_POWER", "BLAST_FIRE", "BLASTS", "BLAST_RADIUS", "BLAST_STUN",
                                                "MOST_HITS", "FLIGHT", "SPEED", "SPEED_SPREAD", "SLOWED", "RANGE_1", "RANGE_2", "RANGE_3", "RANGE_4", "RANGE_5", "FALL", "FALL_SPREAD", "FALL_AFTER", "LIFT", "SWAY"});
        for (const game::ammo& one : state.game.ammo_kinds) {
            std::vector<value> row = {value::number(one.id), value::text(trimmed(one.name)), value::number(one.power), one.kind ? value::text(attribute_text(*one.kind)) : value::null(), value::number(one.value),
                                      value::flag(one.by_attack), one.carried ? value::number(*one.carried) : value::null(), value::number(one.recoil), value::number(one.reload),
                                      value::number(one.blast_power), value::number(one.blast_fire), value::number(one.blasts), value::real(one.blast_radius), value::number(one.blast_stun)};
            add_flight(row, one.way);
            ammo.rows.push_back(std::move(row));
        }
        model::table arrows = new_table("ARROW", {"SHOT_KIND", "POSITION", "POWER", "ANGLE", "MOST_HITS", "FLIGHT", "SPEED", "SPEED_SPREAD", "SLOWED", "RANGE_1", "RANGE_2", "RANGE_3", "RANGE_4", "RANGE_5",
                                                  "FALL", "FALL_SPREAD", "FALL_AFTER", "LIFT", "SWAY"});
        for (const game::arrow& one : state.game.arrows) {
            std::vector<value> row = {value::number(one.shot_kind), value::number(one.position), value::number(one.power), value::real(one.angle)};
            add_flight(row, one.way);
            arrows.rows.push_back(std::move(row));
        }
        model::table poison = new_table("ARROW_POISON", {"SHOT_KIND", "VALUE"});
        for (size_t kind = 0; kind < state.game.arrow_poison.size(); kind++) {
            poison.rows.push_back({value::number(static_cast<long long>(kind)), value::number(state.game.arrow_poison.at(kind))});
        }
        model::table weapon_shells = new_table("WEAPON_SHELLS", {"WEAPON_ID", "ROW_ID"});
        model::table weapon_ammo = new_table("WEAPON_AMMO", {"WEAPON_ID", "AMMO_ID", "CLIP", "FROM_SKILL"});
        model::table rapid = new_table("WEAPON_RAPID", {"WEAPON_ID", "AMMO_ID", "SHOTS", "FACTOR", "PACE"});
        model::table coatings = new_table("WEAPON_COATING", {"WEAPON_ID", "KIND", "IMPROVED"});
        for (const game::weapon& weapon : state.game.weapons) {
            const value id = value::number(state.weapon_ids.at({weapon.ranged, weapon.index}));
            if (weapon.shell) {
                weapon_shells.rows.push_back({id, value::number(*weapon.shell)});
            }
            for (const game::loaded_ammo& one : weapon.ammo) {
                weapon_ammo.rows.push_back({id, value::number(one.ammo), value::number(one.clip), value::flag(one.from_skill)});
            }
            for (const game::rapid_fire& one : weapon.rapid) {
                rapid.rows.push_back({id, value::number(one.ammo), value::number(one.shots), value::real(one.factor), value::number(one.pace)});
            }
            for (const game::coating& one : weapon.coatings) {
                coatings.rows.push_back({id, value::text(std::string(coating_name(one.kind))), value::flag(one.improved)});
            }
        }
        note(state, std::format("ammo {}", ammo.rows.size()));
        keep(state, std::move(factors));
        keep(state, shells_in("SHELL", state.game.shells));
        keep(state, shells_in("WYVERN_FIRE", state.game.wyvern_fires));
        keep(state, std::move(weapon_shells));
        keep(state, std::move(ammo));
        keep(state, std::move(weapon_ammo));
        keep(state, std::move(rapid));
        keep(state, std::move(arrows));
        keep(state, std::move(poison));
        keep(state, std::move(coatings));
    }

    void build_icons(context& state) {
        model::table icons = new_table("ICONS", {"NAME", "SIZE", "WIDTH", "HEIGHT", "PIXELS"});
        for (const game::icon& icon : state.game.icons) {
            icons.rows.push_back({value::text(icon.name), value::number(icon.size), value::number(icon.image.width), value::number(icon.image.height),
                                  value::blob(icon.image.pixels)});
        }
        note(state, std::format("icons {}", icons.rows.size()));
        keep(state, std::move(icons));
    }

    void build_save(context& state) {
        const game::save_cipher& cipher = state.game.save;
        model::table keys = new_table("SAVE_KEYS", {"REGION", "PSP_KEY", "SALT"});
        keys.rows.push_back({value::text("japan"), value::blob(cipher.japan.psp_key), value::blob(cipher.japan.salt)});
        keys.rows.push_back({value::text("western"), value::blob(cipher.western.psp_key), value::blob(cipher.western.salt)});
        model::table inner = new_table("SAVE_CIPHER", {"DECODE_TABLE", "SEED_DEFAULT_LOW", "SEED_DEFAULT_HIGH", "MULTIPLIER_LOW", "MODULUS_LOW", "MULTIPLIER_HIGH", "MODULUS_HIGH"});
        inner.rows.push_back({value::blob(cipher.decode_table), value::number(cipher.seed_default_low), value::number(cipher.seed_default_high), value::number(cipher.multiplier_low),
                              value::number(cipher.modulus_low), value::number(cipher.multiplier_high), value::number(cipher.modulus_high)});
        keep(state, std::move(keys));
        keep(state, std::move(inner));
    }
}

model::value model::value::number(const long long content) {
    value out;
    out.which = kind::number;
    out.numeric = content;
    return out;
}

model::value model::value::real(const double content) {
    value out;
    out.which = kind::real;
    out.decimal = content;
    return out;
}

model::value model::value::text(std::string content) {
    value out;
    out.which = kind::text;
    out.content = std::move(content);
    return out;
}

model::value model::value::flag(const bool content) {
    value out;
    out.which = kind::flag;
    out.numeric = content ? 1 : 0;
    return out;
}

model::value model::value::blob(std::string content) {
    value out;
    out.which = kind::blob;
    out.content = std::move(content);
    return out;
}

model::value model::value::null() {
    value out;
    out.which = kind::null;
    return out;
}

std::string model::value::literal() const {
    switch (which) {
        case kind::null: return "NULL";
        case kind::number: return std::to_string(numeric);
        case kind::real: return std::format("{}", decimal);
        case kind::flag: return numeric != 0 ? "true" : "false";
        case kind::blob: {
            static constexpr char digits[] = "0123456789abcdef";
            std::string out = "X'";
            for (const char byte : content) {
                out.push_back(digits[static_cast<unsigned char>(byte) >> 4]);
                out.push_back(digits[static_cast<unsigned char>(byte) & 0x0F]);
            }
            return out + "'";
        }
        default: return util::string_tools::sql_literal(content);
    }
}

bool model::value::is_valid_utf8() const {
    return which != kind::text || util::string_tools::is_valid_utf8(content);
}

const model::table& model::database::find(const std::string& name) const {
    for (const table& one : tables) {
        if (one.name == name) {
            return one;
        }
    }
    throw std::runtime_error("The model holds no table called " + name);
}

const std::vector<std::string>& model::table_names() {
    static const std::vector<std::string> names = {
        "ARMOR_PIECE_TYPES", "SKILLS", "SKILL_THRESHOLDS", "ARMOR_PIECES", "ARMOR_PIECE_SKILLS", "ARMOR_GAME_INDEXES", "ITEM", "COMBINATION", "DECORATIONS", "DECORATION_SKILLS",
        "ARMOR_PIECE_MATERIALS", "DECORATION_MATERIALS", "WEAPON", "WEAPON_ATTRIBUTES", "WEAPON_SHARPNESS", "WEAPON_BOWGUNS", "WEAPON_SHOTS", "WEAPON_UPGRADE", "WEAPON_MATERIALS", "WEAPON_DRAWS", "ARMOR_UPGRADES", "FELYNE_ARMOR", "FELYNE_WEAPONS", "CHANCE_LIST", "CHANCE_LIST_ITEM", "MAP_PICTURE", "MAP", "MAP_AREA", "CARD_PICTURE", "QUESTS", "QUEST_REWARD", "QUEST_SUPPLY", "CREATURE", "CREATURE_PART", "CREATURE_BREAK", "CREATURE_BREAK_NEED", "CREATURE_STATUS", "ROUTE", "ROUTE_WALK", "ROUTE_STEP", "ROUTE_AREA", "ROUTE_WAY", "ROUTE_STOP", "ROUTE_TURN", "QUEST_MONSTER", "QUEST_TARGET", "CARVE", "CREATURE_REWARD", "GATHER_POINT", "GATHER_LIST", "QUEST_GATHER", "UNLOCK", "UNLOCK_QUEST", "SHOP_ITEM", "TRAVELLER_ITEM", "GIFT", "FARM_ITEM", "TRENYA_PLACE", "TRENYA_ITEM", "VEGGIE_TRADE", "VEGGIE_SPOT", "VEGGIE_GIFT", "INGREDIENT", "MEAL_PRICE", "MEAL", "FELYNE_SKILL", "MONSTER", "MONSTER_PART", "MONSTER_POISON", "MONSTER_RAGE", "MONSTER_RANK", "MONSTER_BODY", "MONSTER_STATUS", "MONSTER_STANCE", "MONSTER_ATTACK", "MONSTER_BREAK", "MONSTER_FIGHT", "NOTE", "WEAPON_NOTES", "SONG", "SONG_NOTES", "ANIMATION", "MOVE", "MOVE_HIT", "MOVE_NEXT", "CODE_VALUE", "CLASS_FACTOR", "SHELL", "WYVERN_FIRE", "WEAPON_SHELLS", "AMMO", "WEAPON_AMMO", "WEAPON_RAPID", "ARROW", "ARROW_POISON", "WEAPON_COATING", "ICONS",
        "SAVE_KEYS", "SAVE_CIPHER",
    };
    return names;
}

std::vector<model::table> model::fight_tables(const std::vector<game::monster>& monsters) {
    table body = new_table("MONSTER_BODY", {"MONSTER_ID", "POSITION", "PART", "COUNTED", "RADIUS", "FROM_X", "FROM_Y", "FROM_Z", "TO_X", "TO_Y", "TO_Z"});
    table statuses = new_table("MONSTER_STATUS", {"MONSTER_ID", "STATUS", "THRESHOLD", "DRAIN_FRAMES", "DRAIN", "GROWTH", "LENGTH", "RAISED"});
    table stances = new_table("MONSTER_STANCE", {"MONSTER_ID", "HARD", "PHASE", "BROKEN", "POSITION", "FRAMES", "NEAR", "LOW_0", "LOW_1", "LOW_2", "LOW_3", "LOW_4", "LOW_5", "LOW_6"});
    table attacks = new_table("MONSTER_ATTACK", {"MONSTER_ID", "HARD", "ENRAGED", "FAR", "PART", "POSITION", "KIND", "PUSH", "NEEDS_GUARD_INC", "FRAMES", "AWAY", "COUNT", "MIGHT"});
    table breaks = new_table("MONSTER_BREAK", {"MONSTER_ID", "PART", "HEALTH", "FRAMES"});
    table fought = new_table("MONSTER_FIGHT", {"MONSTER_ID"});
    for (const game::monster& monster : monsters | std::views::filter(&game::monster::fought)) {
        const value id = value::number(monster.kind);
        for (size_t position = 0; position < monster.body.size(); position++) {
            const game::body_sphere& sphere = monster.body.at(position);
            std::vector<value> row = {id, value::number(static_cast<long long>(position)), value::number(sphere.part), value::number(sphere.counted), value::real(sphere.radius)};
            for (const game::point& end : {sphere.from, sphere.to}) {
                std::ranges::transform(end, std::back_inserter(row), value::real);
            }
            body.rows.push_back(std::move(row));
        }
        for (const game::monster_status& one : monster.statuses) {
            statuses.rows.push_back({id, value::text(status_name(one.kind)), value::number(one.threshold), value::number(one.drain_frames), value::number(one.drain), value::number(one.growth),
                                     value::number(one.length), value::real(one.raised)});
        }
        add_stances(stances, monster.kind, false, phase::calm, nothing_broken, monster.stances);
        add_stances(stances, monster.kind, true, phase::calm, nothing_broken, monster.hard_stances);
        add_stances(stances, monster.kind, false, phase::rage, nothing_broken, monster.angry_stances);
        add_stances(stances, monster.kind, true, phase::rage, nothing_broken, monster.hard_angry_stances);
        for (const game::fight_contacts& one : monster.contacts) {
            add_attacks(attacks, monster.kind, one);
        }
        for (const game::monster_status& one : monster.statuses) {
            add_stances(stances, monster.kind, false, phase_of(one.kind), nothing_broken, one.stances);
        }
        for (const game::part_break& one : monster.breaks) {
            breaks.rows.push_back({value::number(monster.kind), value::number(one.part), value::number(one.health), value::number(one.frames)});
            add_stances(stances, monster.kind, false, phase::reaction, one.part, one.stances);
        }
        fought.rows.push_back({id});
    }
    std::vector<table> out;
    for (table* one : {&body, &statuses, &stances, &attacks, &breaks, &fought}) {
        out.push_back(std::move(*one));
    }
    return out;
}

model::database model::build(const game::data& from_game) {
    context state(from_game);

    build_types(state);
    build_skills(state);
    build_thresholds(state);
    build_pieces(state);
    build_items(state);
    build_combinations(state);
    build_decorations(state);
    build_piece_materials(state);
    build_decoration_materials(state);
    build_weapons(state);
    build_weapon_draws(state);
    build_piece_upgrades(state);
    build_felyne(state);
    build_guide(state);
    build_monsters(state);
    build_rages(state);
    build_ranks(state);
    build_fights(state);
    build_songs(state);
    build_moves(state);
    build_shots(state);
    build_icons(state);
    build_save(state);

    // the tables have to come out in the order they are filled, and every one of them has to be there
    if (state.out.tables.size() != table_names().size()) {
        throw std::runtime_error(std::format("The model built {} tables, but {} are expected", state.out.tables.size(), table_names().size()));
    }
    for (const auto& [table, expected] : std::views::zip(state.out.tables, table_names())) {
        if (table.name != expected) {
            throw std::runtime_error("Table " + table.name + " was built where " + expected + " is expected");
        }
    }
    // the searcher compares skill and threshold names with fold_case, which needs UTF-8
    for (const table& one : state.out.tables) {
        if (one.name != "SKILLS" && one.name != "SKILL_THRESHOLDS") {
            continue;
        }
        for (size_t column = 0; column < one.columns.size(); column++) {
            if (one.columns.at(column) != "NAME") {
                continue;
            }
            for (const std::vector<value>& row : one.rows) {
                if (!row.at(column).is_valid_utf8()) {
                    throw std::runtime_error("The name " + row.at(column).literal() + " in " + one.name + " is not valid UTF-8");
                }
            }
        }
    }
    return std::move(state.out);
}
