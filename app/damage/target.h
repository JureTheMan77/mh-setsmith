//
// The monster the damage is counted against.
//

#ifndef MHFU_APP_TARGET_H
#define MHFU_APP_TARGET_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "monster_poison.h"
#include "target_part.h"

namespace user_data {
    class target {
    private:
        //// these fields cannot be changed
        std::string name;
        std::vector<target_part> parts;
        std::optional<monster_poison> poison;
        int icon;
        ////

    public:
        // at least one part, no poison when nothing poisons it
        target(std::string name, std::vector<target_part> parts, const std::optional<monster_poison>& poison, const int icon = 0)
            : name(std::move(name)), parts(std::move(parts)), poison(poison), icon(icon) {
        }

        // lets every attack through, no element does anything to it
        [[nodiscard]] static target none() {
            return {"", {target_part(100, 100, 100, 0, 0, 0, 0, 0)}, std::nullopt};
        }

        // empty without a monster
        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        [[nodiscard]] const std::vector<target_part>& get_parts() const {
            return parts;
        }

        [[nodiscard]] const std::optional<monster_poison>& get_poison() const {
            return poison;
        }

        // MONSTER.ICON
        [[nodiscard]] int get_icon() const {
            return icon;
        }
    };
} // user_data

#endif //MHFU_APP_TARGET_H
