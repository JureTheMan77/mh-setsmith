//
// A used entry of the equipment box of a hunter: 12 bytes.
//

#ifndef MHFU_APP_BOX_ENTRY_H
#define MHFU_APP_BOX_ENTRY_H

#include <utility>
#include <vector>

namespace save_game {
    class box_entry {
    private:
        //// these fields cannot be changed
        int kind; // 0 leggings, 1 helmet to 4 waist, 5 blade weapon, 6 ranged weapon
        int id; // armor: game index + 1, weapons: WEAPON.GAME_INDEX
        int field4; // armor: upgrade level, bowguns: stage and attachments
        std::vector<int> decorations; // item numbers, empty slots left out
        ////

    public:
        box_entry(const int kind, const int id, const int field4, std::vector<int> decorations)
            : kind(kind), id(id), field4(field4), decorations(std::move(decorations)) {
        }

        [[nodiscard]] int get_kind() const {
            return kind;
        }

        [[nodiscard]] int get_id() const {
            return id;
        }

        [[nodiscard]] int get_field4() const {
            return field4;
        }

        [[nodiscard]] const std::vector<int>& get_decorations() const {
            return decorations;
        }
    };
}

#endif //MHFU_APP_BOX_ENTRY_H
