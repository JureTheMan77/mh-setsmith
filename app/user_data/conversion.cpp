#include "conversion.h"

#include <algorithm>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "common/string_tools.h"
#include "condition_tree.h"
#include "data_structures/skill_names.h"

namespace {
    // names are compared without regard to case, as the searcher compares them
    bool same_name(const std::string& left, const std::string& right) {
        return util::string_tools::fold_case(left) == util::string_tools::fold_case(right);
    }

    std::vector<user_data::saved_set::decoration_count> decoration_names(const std::map<int, int>& counts, const data_structures::game_data& data) {
        std::vector<user_data::saved_set::decoration_count> named;
        for (const auto& [id, count] : counts) {
            const auto found = std::ranges::find_if(data.get_decorations(), [id](const data_structures::decoration& one) { return one.get_id() == id; });
            if (found == data.get_decorations().end()) {
                throw std::runtime_error(std::format("The set holds decoration {}, which the game data does not know", id));
            }
            named.emplace_back(found->get_name(), count);
        }
        std::ranges::sort(named);
        return named;
    }

    class missing_list {
    private:
        std::vector<user_data::missing_name> names;

    public:
        void add(const std::string& kind, const std::vector<std::string>& unknown) {
            for (const std::string& name : unknown) {
                const user_data::missing_name one(kind, name);
                if (std::ranges::find(names, one) == names.end()) {
                    names.push_back(one);
                }
            }
        }

        [[nodiscard]] const std::vector<user_data::missing_name>& get() const {
            return names;
        }
    };

    std::shared_ptr<const data_structures::armor_piece> piece_named(const data_structures::game_data& data, const std::string& name) {
        for (const data_structures::armor_piece_record& record : data.get_armor_pieces()) {
            if (same_name(record.get_piece()->get_name(), name)) {
                return record.get_piece();
            }
        }
        return nullptr;
    }

    // ids and counts of the named decorations, nothing when one of them is missing
    std::optional<std::map<int, int>> decoration_ids(const std::vector<user_data::saved_set::decoration_count>& named, const data_structures::game_data& data) {
        std::map<int, int> counts;
        for (const auto& [name, count] : named) {
            const auto found = std::ranges::find_if(data.get_decorations(), [&](const data_structures::decoration& one) { return same_name(one.get_name(), name); });
            if (found == data.get_decorations().end()) {
                return std::nullopt;
            }
            counts[found->get_id()] += count;
        }
        return counts;
    }

    int torso_inc_id(const data_structures::game_data& data) {
        for (const auto& [id, skill] : data.get_skills()) {
            if (skill.get_name() == data_structures::skill_names::TORSO_INC) {
                return id;
            }
        }
        // no piece can then carry it, so no id matches
        return -1;
    }
}

user_data::saved_set user_data::saved_set_of(const data_structures::armor_set& set, const data_structures::game_data& data) {
    std::vector<std::string> thresholds;
    for (const data_structures::skill_threshold& threshold : set.get_reached_thresholds()) {
        thresholds.push_back(threshold.get_name());
    }
    return {
        {set.get_helmet()->get_name(), set.get_plate()->get_name(), set.get_gauntlets()->get_name(), set.get_waist()->get_name(), set.get_leggings()->get_name()},
        set.get_weapon_decoration_slots(), decoration_names(set.get_equipped_decorations(), data), decoration_names(set.get_plate_decorations(), data), set.get_free_1_slots(),
        set.get_free_2_slots(), set.get_free_3_slots(), set.get_free_plate_slots(), thresholds
    };
}

user_data::resolved_search user_data::resolve(const saved_search& search, const data_structures::game_data& data, const data_structures::recipe_book& recipes,
                                              const data_structures::weapon_tree& weapons) {
    missing_list missing;
    const search_conditions& conditions = search.get_conditions();
    missing.add("skill threshold", data.unknown_threshold_names(leaf_names(conditions.get_condition())));
    missing.add("armor piece", data.unknown_piece_names(conditions.get_excluded().get_piece_names()));
    missing.add("decoration", data.unknown_decoration_names(conditions.get_excluded().get_decoration_names()));
    missing.add("item", recipes.unknown_item_names(conditions.get_excluded().get_material_names()));
    if (!conditions.get_weapon_name().empty() && !weapons.find(conditions.get_weapon_name()).has_value()) {
        missing.add("weapon", {conditions.get_weapon_name()});
    }

    std::map<int, data_structures::decoration> lookup;
    for (const data_structures::decoration& one : data.get_decorations()) {
        lookup.emplace(one.get_id(), one);
    }
    const int torso_inc = torso_inc_id(data);
    std::vector<std::optional<data_structures::armor_set>> sets;
    for (const saved_set& saved : search.get_sets()) {
        for (const missing_name& name : missing_of(saved, data)) {
            missing.add(name.get_kind(), {name.get_name()});
        }
        sets.push_back(set_of(saved, data, lookup, torso_inc));
    }
    return {search, std::move(sets), missing.get()};
}

std::vector<user_data::missing_name> user_data::missing_of(const saved_set& saved, const data_structures::game_data& data) {
    missing_list missing;
    const std::vector<std::string> pieces(saved.get_pieces().begin(), saved.get_pieces().end());
    missing.add("armor piece", data.unknown_piece_names(pieces));
    for (const auto& decorations : {saved.get_equipped_decorations(), saved.get_plate_decorations()}) {
        std::vector<std::string> names;
        for (const auto& [name, count] : decorations) {
            names.push_back(name);
        }
        missing.add("decoration", data.unknown_decoration_names(names));
    }
    // the thresholds are worked out again, a missing one is only reported
    missing.add("skill threshold", data.unknown_threshold_names(saved.get_reached_thresholds()));
    return missing.get();
}

std::optional<data_structures::armor_set> user_data::set_of(const saved_set& saved, const data_structures::game_data& data,
                                                             const std::map<int, data_structures::decoration>& lookup, const int torso_inc) {
    std::vector<std::shared_ptr<const data_structures::armor_piece>> found;
    for (const std::string& name : saved.get_pieces()) {
        found.push_back(piece_named(data, name));
    }
    const std::optional<std::map<int, int>> equipped = decoration_ids(saved.get_equipped_decorations(), data);
    const std::optional<std::map<int, int>> on_plate = decoration_ids(saved.get_plate_decorations(), data);
    if (std::ranges::contains(found, nullptr) || !equipped.has_value() || !on_plate.has_value()) {
        return std::nullopt;
    }
    data_structures::armor_set set(found.at(0), found.at(1), found.at(2), found.at(3), found.at(4), saved.get_weapon_decoration_slots(), torso_inc);
    set.set_equipped_decorations(equipped.value());
    set.set_plate_decorations(on_plate.value());
    set.finalize(data.get_skills(), lookup);
    set.set_free_1_slots(saved.get_free_1_slots());
    set.set_free_2_slots(saved.get_free_2_slots());
    set.set_free_3_slots(saved.get_free_3_slots());
    set.set_free_plate_slots(saved.get_free_plate_slots());
    return set;
}

int user_data::torso_inc_of(const data_structures::game_data& data) {
    return torso_inc_id(data);
}
