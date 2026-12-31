//
// One of the three hunters of an unlocked save: name, sex, money, item box, pouch, equipment box and progress.
//

#ifndef MHFU_APP_HUNTER_BLOCK_H
#define MHFU_APP_HUNTER_BLOCK_H

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "box_entry.h"
#include "search_logic/hunter_sex.h"
#include "unlocked_save.h"

namespace save_game {
    // the most zenny the game holds, Money_Add in EBOOT.BIN stops there
    constexpr int HIGHEST_MONEY = 9999999;

    class hunter_block {
    private:
        //// these fields cannot be changed
        int slot; // 0 to 2
        std::string name; // UTF-8, empty for an unused slot
        int money; // zenny, at most HIGHEST_MONEY
        std::vector<std::pair<int, int>> item_box; // item, count of the entries that hold something
        std::vector<std::pair<int, int>> pouch;
        std::vector<box_entry> equipment; // the used entries
        search_logic::hunter_sex sex; // the game gives armor by it
        std::set<int> obtained; // every item the hunter has ever had
        std::set<int> cleared; // the bits of the quests
        int level; // the progress level, grows with the quests of common/felyne_quests.h
        ////

    public:
        hunter_block(const int slot, std::string name, const int money, std::vector<std::pair<int, int>> item_box, std::vector<std::pair<int, int>> pouch,
                     std::vector<box_entry> equipment, const search_logic::hunter_sex sex, std::set<int> obtained, const int level, std::set<int> cleared = {})
            : slot(slot), name(std::move(name)), money(money), item_box(std::move(item_box)), pouch(std::move(pouch)), equipment(std::move(equipment)), sex(sex),
              obtained(std::move(obtained)), cleared(std::move(cleared)), level(level) {
        }

        [[nodiscard]] search_logic::hunter_sex get_sex() const {
            return sex;
        }

        [[nodiscard]] const std::set<int>& get_obtained() const {
            return obtained;
        }

        [[nodiscard]] bool has_obtained(const int item) const {
            return obtained.contains(item);
        }

        // QUESTS.CLEAR_BIT of every quest the hunter cleared
        [[nodiscard]] const std::set<int>& get_cleared() const {
            return cleared;
        }

        [[nodiscard]] int get_level() const {
            return level;
        }

        [[nodiscard]] int get_slot() const {
            return slot;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] int get_money() const {
            return money;
        }

        [[nodiscard]] const std::vector<std::pair<int, int>>& get_item_box() const {
            return item_box;
        }

        [[nodiscard]] const std::vector<std::pair<int, int>>& get_pouch() const {
            return pouch;
        }

        [[nodiscard]] const std::vector<box_entry>& get_equipment() const {
            return equipment;
        }
    };

    // all three blocks, save_error not_a_save when the data is too short for them
    [[nodiscard]] std::vector<hunter_block> hunters_of(const unlocked_save& save);
}

#endif //MHFU_APP_HUNTER_BLOCK_H
