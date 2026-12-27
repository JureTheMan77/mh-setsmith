//
// The monster the damage is counted against.
//

#ifndef MHFU_APP_TARGET_H
#define MHFU_APP_TARGET_H

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "aim_book.h"
#include "body_sphere.h"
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
        std::shared_ptr<const aim_book> aims; // the copies share it
        ////

    public:
        // at least one part, no poison when nothing poisons it, without a body every shot hits as often as it can
        target(std::string name, std::vector<target_part> its_parts, const std::optional<monster_poison>& poison, const int icon = 0, std::vector<body_sphere> body = {})
            : name(std::move(name)), parts(std::move(its_parts)), poison(poison), icon(icon), aims(std::make_shared<const aim_book>(std::move(body), parts)) {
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

        // where shots hit it
        [[nodiscard]] const aim_book& get_aims() const {
            return *aims;
        }
    };
} // user_data

#endif //MHFU_APP_TARGET_H
