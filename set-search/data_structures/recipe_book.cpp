#include "recipe_book.h"

#include <algorithm>
#include <utility>

#include "common/string_tools.h"

namespace data_structures {
    namespace {
        // a thing without a recipe cannot be made of an excluded material, so it stays
        bool needs_one_of(const std::map<int, std::vector<std::vector<int>>>& recipes, const int id, const std::set<int>& item_ids) {
            const auto found = recipes.find(id);
            if (found == recipes.end() || found->second.empty() || item_ids.empty()) {
                return false;
            }
            return std::ranges::all_of(found->second, [&item_ids](const std::vector<int>& recipe) {
                return std::ranges::any_of(recipe, [&item_ids](const int item_id) {
                    return item_ids.contains(item_id);
                });
            });
        }
    }

    recipe_book::recipe_book(std::map<int, std::string> item_names, std::map<int, std::vector<std::vector<int>>> piece_recipes,
                             std::map<int, std::vector<std::vector<int>>> decoration_recipes)
        : item_names(std::move(item_names)), piece_recipes(std::move(piece_recipes)), decoration_recipes(std::move(decoration_recipes)) {
    }

    std::vector<std::string> recipe_book::material_names() const {
        std::set<int> used;
        for (const auto* recipes : {&piece_recipes, &decoration_recipes}) {
            for (const auto& [id, alternatives] : *recipes) {
                for (const std::vector<int>& recipe : alternatives) {
                    used.insert(recipe.begin(), recipe.end());
                }
            }
        }
        std::vector<std::string> names;
        for (const int item_id : used) {
            const auto found = item_names.find(item_id);
            if (found != item_names.end()) {
                names.push_back(found->second);
            }
        }
        std::ranges::sort(names);
        names.erase(std::unique(names.begin(), names.end()), names.end());
        return names;
    }

    std::vector<std::string> recipe_book::unknown_item_names(const std::vector<std::string>& names) const {
        std::set<std::string> known;
        for (const auto& [id, name] : item_names) {
            known.insert(util::string_tools::fold_case(name));
        }
        std::vector<std::string> unknown;
        for (const std::string& name : names) {
            if (!known.contains(util::string_tools::fold_case(name))) {
                unknown.push_back(name);
            }
        }
        return unknown;
    }

    std::set<int> recipe_book::item_ids_of_names(const std::vector<std::string>& names) const {
        std::set<std::string> wanted;
        for (const std::string& name : names) {
            wanted.insert(util::string_tools::fold_case(name));
        }
        std::set<int> ids;
        for (const auto& [id, name] : item_names) {
            if (wanted.contains(util::string_tools::fold_case(name))) {
                ids.insert(id);
            }
        }
        return ids;
    }

    bool recipe_book::piece_needs_one_of(const int piece_id, const std::set<int>& item_ids) const {
        return needs_one_of(piece_recipes, piece_id, item_ids);
    }

    bool recipe_book::decoration_needs_one_of(const int decoration_id, const std::set<int>& item_ids) const {
        return needs_one_of(decoration_recipes, decoration_id, item_ids);
    }
} // data_structures
