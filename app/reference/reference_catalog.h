//
// Everything the reference can show, by kind and by name, and the links the game data has only one way.
//

#ifndef MHFU_APP_REFERENCE_CATALOG_H
#define MHFU_APP_REFERENCE_CATALOG_H

#include <array>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

#include "material_use.h"
#include "rank_filter.h"
#include "reference_book.h"
#include "reference_entry.h"
#include "reference_hits.h"
#include "reference_subject.h"
#include "search_session/gear_ref.h"
#include "search_session/loaded_game.h"

namespace user_data {
    enum class reference_order { game, name };

    class reference_catalog {
    private:
        //// these fields cannot be changed
        std::array<std::vector<reference_entry>, REFERENCE_KINDS.size()> lists; // by reference_kind
        std::set<reference_subject> known; // all of the lists
        std::map<int, int> decorations_by_item;
        std::map<int, std::vector<material_use>> uses; // by item id
        std::map<int, std::vector<int>> upgrades; // weapon id -> the weapons it becomes
        std::set<reference_kind> ranked;
        ////

        // in the order of the numbers
        void add_list(reference_kind kind, std::vector<std::pair<long, reference_entry>> numbered);
        void add_named(reference_kind kind, std::vector<reference_entry> named);
        void add_uses(const loaded_game& game, const gear_ref& gear);

    public:
        reference_catalog(const loaded_game& game, const reference_book& book);
        // the hits point into it
        reference_catalog(const reference_catalog&) = delete;
        reference_catalog& operator=(const reference_catalog&) = delete;

        // in the order of the game, the quests by section, stars and number, the monsters and zones by name, without the items the game only fills its table with
        [[nodiscard]] const std::vector<reference_entry>& entries(reference_kind kind) const;

        // what the filter shows, by name without regard to case
        [[nodiscard]] std::vector<const reference_entry*> entries_by(reference_kind kind, reference_order order, rank_filter filter = rank_filter::all) const;

        // whether a rank filter changes the list or anything told of its entries
        [[nodiscard]] bool has_ranks(const reference_kind kind) const {
            return ranked.contains(kind);
        }

        [[nodiscard]] bool knows(const reference_subject& subject) const;

        // the decoration for an item that is one, nothing for an unknown item
        [[nodiscard]] std::optional<reference_subject> of_item(int item_id) const;
        // the item a decoration or a material is, nothing for the other kinds
        [[nodiscard]] std::optional<int> item_of(const reference_subject& subject) const;
        [[nodiscard]] std::optional<reference_subject> of_gear(const gear_ref& gear) const;

        // what the filter shows, anywhere in the name without regard to case, a kind without a hit is left out; everything for a blank text
        [[nodiscard]] std::vector<reference_hits> find(std::string_view text, rank_filter filter = rank_filter::all) const;

        // weapons, pieces, decorations, by name within; armor upgrades are not among them
        [[nodiscard]] const std::vector<material_use>& uses_of(int item_id) const;

        // by name, empty for a weapon at the end of its line
        [[nodiscard]] const std::vector<int>& upgrades_of(int weapon_id) const;
    };
} // user_data

#endif //MHFU_APP_REFERENCE_CATALOG_H
