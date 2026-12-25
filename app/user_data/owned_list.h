//
// What one hunter of a save has, each list sorted by name.
//

#ifndef MHFU_APP_OWNED_LIST_H
#define MHFU_APP_OWNED_LIST_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "hunter_progress.h"
#include "owned_armor.h"
#include "owned_decoration.h"
#include "owned_material.h"
#include "owned_weapon.h"
#include "search_logic/hunter_sex.h"

namespace user_data {
    class owned_list {
    private:
        //// these fields cannot be changed
        std::vector<owned_material> materials;
        std::vector<owned_decoration> decorations;
        std::vector<owned_armor> armor;
        std::vector<owned_weapon> weapons;
        std::optional<int> money; // zenny, from a save or typed
        std::optional<search_logic::hunter_sex> sex; // known only from a save, with the money
        std::optional<hunter_progress> progress; // as the sex
        ////

    public:
        owned_list(std::vector<owned_material> materials, std::vector<owned_decoration> decorations, std::vector<owned_armor> armor, std::vector<owned_weapon> weapons,
                   const std::optional<int> money = std::nullopt, const std::optional<search_logic::hunter_sex> sex = std::nullopt,
                   std::optional<hunter_progress> progress = std::nullopt)
            : materials(std::move(materials)), decorations(std::move(decorations)), armor(std::move(armor)), weapons(std::move(weapons)), money(money), sex(sex),
              progress(std::move(progress)) {
        }

        [[nodiscard]] std::optional<search_logic::hunter_sex> get_sex() const {
            return sex;
        }

        [[nodiscard]] const std::optional<hunter_progress>& get_progress() const {
            return progress;
        }

        [[nodiscard]] const std::vector<owned_material>& get_materials() const {
            return materials;
        }

        [[nodiscard]] const std::vector<owned_decoration>& get_decorations() const {
            return decorations;
        }

        [[nodiscard]] const std::vector<owned_armor>& get_armor() const {
            return armor;
        }

        [[nodiscard]] const std::vector<owned_weapon>& get_weapons() const {
            return weapons;
        }

        [[nodiscard]] std::optional<int> get_money() const {
            return money;
        }
    };
} // user_data

#endif //MHFU_APP_OWNED_LIST_H
