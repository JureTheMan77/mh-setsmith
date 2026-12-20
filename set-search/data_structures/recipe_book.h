//
// item names and the recipes of pieces and decorations, what an exclusion by material needs
//

#ifndef MHFU_SET_SEARCH_RECIPE_BOOK_H
#define MHFU_SET_SEARCH_RECIPE_BOOK_H
#include <map>
#include <set>
#include <string>
#include <vector>

namespace data_structures {
    class recipe_book {
    private:
        //// these fields cannot be changed
        std::map<int, std::string> item_names;
        // piece or decoration id to its recipes, a recipe is the list of its item ids
        std::map<int, std::vector<std::vector<int>>> piece_recipes;
        std::map<int, std::vector<std::vector<int>>> decoration_recipes;
        ////

    public:
        recipe_book(std::map<int, std::string> item_names, std::map<int, std::vector<std::vector<int>>> piece_recipes,
                    std::map<int, std::vector<std::vector<int>>> decoration_recipes);

        // the names no item has, in the given order, compared without regard to case
        [[nodiscard]] std::vector<std::string> unknown_item_names(const std::vector<std::string>& names) const;

        // the items some piece or decoration recipe needs, sorted, the only ones whose exclusion leaves anything out
        [[nodiscard]] std::vector<std::string> material_names() const;
        // ids of the items with one of the names, compared without regard to case
        [[nodiscard]] std::set<int> item_ids_of_names(const std::vector<std::string>& names) const;
        // true when the piece has a recipe and every recipe needs one of the items
        [[nodiscard]] bool piece_needs_one_of(int piece_id, const std::set<int>& item_ids) const;
        // true when the decoration has a recipe and every recipe needs one of the items
        [[nodiscard]] bool decoration_needs_one_of(int decoration_id, const std::set<int>& item_ids) const;
    };
} // data_structures

#endif //MHFU_SET_SEARCH_RECIPE_BOOK_H
