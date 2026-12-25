#include "game_data.h"

#include <format>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    // item, kind, then the three weapons as FUN_09aa13a8 reads them
    constexpr size_t draw_size = 10;
}

std::vector<game::weapon_draw> game::weapon_draws(const std::string& module, const size_t table) {
    std::vector<weapon_draw> out;
    for (size_t at = table;; at += draw_size) {
        if (!bytes::fits(module, at, 2)) {
            throw std::runtime_error("The table of drawn weapons runs past the end of the module");
        }
        const int item = bytes::u16(module, at);
        if (item == 0) {
            return out;
        }
        if (!bytes::fits(module, at, draw_size)) {
            throw std::runtime_error("The table of drawn weapons runs past the end of the module");
        }
        const int kind = bytes::u8(module, at + 2);
        weapon_draw draw{item, kind == 6, {bytes::u16(module, at + 4), bytes::u16(module, at + 6), bytes::u16(module, at + 8)}};
        for (const int weapon : draw.weapons) {
            if ((kind != 5 && kind != 6) || weapon == 0) {
                throw std::runtime_error(std::format("Item {} draws weapon {} of type {}, which is no weapon", item, weapon, kind));
            }
        }
        out.push_back(draw);
    }
}
