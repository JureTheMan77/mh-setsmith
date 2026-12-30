#include "move_list.h"

#include <format>
#include <iterator>
#include <ranges>

namespace {
    using game::hit_kind;
    using game::move_source;
    using game::next_source;
    using game::place;
    using game::place_kind;

    using names = std::vector<std::string>;
    using follow_ups = std::vector<next_source>;

    // the moves the same window opens
    follow_ups from(const place window, const names& moves, const std::size_t piece = game::last_piece) {
        follow_ups out;
        for (const std::string& name : moves) {
            out.push_back({.name = name, .from = window, .piece = piece});
        }
        return out;
    }

    follow_ups operator+(follow_ups first, const follow_ups& second) {
        first.append_range(second);
        return first;
    }

    // the same begun by a call of 0x09A62A78
    follow_ups at_once(const std::uint32_t call, follow_ups moves) {
        for (next_source& one : moves) {
            one.at_once = call;
        }
        return moves;
    }

    // charged slashes: the window counts from, charge is how many frames a level takes
    constexpr place level_1 = 0x088D4584;
    constexpr place level_2 = 0x088D458C;
    constexpr place level_3 = 0x088D459C;

    constexpr std::uint32_t dodge_call = 0x09A98EEC;
    constexpr std::uint32_t hop_call = 0x09A9F520; // backwards, the shortest
    constexpr place hop_window = 0x09A9F894;

    // standing with the weapon drawn, takes no time
    move_source idle(const int weapon_class, const names& moves) {
        return {.weapon_class = weapon_class, .name = "idle", .next = from({}, moves), .bounces = false, .held = true};
    }

    move_source dodge(const int weapon_class, follow_ups next = {}) {
        return {.weapon_class = weapon_class, .name = "dodge", .label = "Dodge", .pieces = {{.call = dodge_call}}, .next = std::move(next), .bounces = false};
    }

    move_source hop(const int weapon_class, const names& moves) {
        follow_ups next = from(hop_window, moves);
        for (next_source& one : next) {
            one.before_end = true;
        }
        return {.weapon_class = weapon_class, .name = "hop", .label = "Hop", .pieces = {{.call = hop_call}}, .next = std::move(next), .bounces = false};
    }

    move_source bounce(const int weapon_class, const std::uint32_t call, const place window, const std::string& move, const std::uint32_t begun_at_once = 0) {
        return {.weapon_class = weapon_class, .name = "bounce", .label = "Bounce", .pieces = {{.call = call}}, .next = at_once(begun_at_once, from(window, {move})), .bounces = false};
    }

    move_source sheathe(const int weapon_class, const names& next) {
        const place blend = {0x09BB2998 + 2 * static_cast<std::uint32_t>(weapon_class), place_kind::byte};
        return {.weapon_class = weapon_class, .name = "sheathe", .label = "Sheathe", .pieces = {{.call = 0x09A97460, .blend = blend}}, .next = from({}, next), .bounces = false, .held = true};
    }

    // the weapon is on the back after it
    move_source sharpen(const int weapon_class, const names& next = {"draw"}) {
        return {.weapon_class = weapon_class, .name = "sharpen", .label = "Whetstone", .pieces = {{.call = 0x09A9ECE0}}, .next = from({}, next), .bounces = false, .held = true};
    }

    // the attack of a hunter who runs with the weapon on the back
    move_source draw(const int weapon_class, const std::vector<game::piece_source>& pieces, const std::vector<game::hit_source>& hits, const follow_ups& next) {
        return {.weapon_class = weapon_class, .name = "draw", .label = "Draw Attack", .pieces = pieces, .hits = hits, .next = next};
    }

    std::vector<move_source> great_sword() {
        constexpr int own = 0;
        const follow_ups after_side = from(0x09B9C118, {"up_after_side", "charge_after_side", "dodge"});
        const follow_ups after_up = from(0x09B9C594, {"side_after_up", "charge_after_up", "dodge"});
        const follow_ups after_slash = from(0x09B9DA9C, {"side_after_charge", "up_after_charge", "dodge"});
        const auto charge = [](const std::string& name, const std::vector<game::piece_source>& pieces, const place count, const place release, const std::string& way) {
            return move_source{.weapon_class = own, .name = name, .pieces = pieces,
                               .next = at_once(0x09B9D798, {{.name = "slash_0" + way, .from = release}, {.name = "slash_1" + way, .from = count, .charge = level_1},
                                                            {.name = "slash_2" + way, .from = count, .charge = level_2}, {.name = "slash_3" + way, .from = count, .charge = level_3}}),
                               .bounces = false, .held = true};
        };
        std::vector<move_source> out = {
            idle(own, {"side", "up", "charge", "sheathe"}),
            // Art of Unsheathing works on the slash after a draw
            sheathe(own, {"draw", "sharpen"}),
            sharpen(own),
            {.weapon_class = own, .name = "side", .label = "Side Slash", .pieces = {{.call = 0x09B9BF20}}, .hits = {{.record = 0x09B9BF44}}, .next = after_side},
            {.weapon_class = own, .name = "side_after_charge", .label = "Side Slash", .pieces = {{.call = 0x09B9BFD4, .blend = 0x09B9BF98}, {.call = 0x09B9C0BC, .blend = 0x09B9C074}},
             .hits = {{.record = 0x09B9C0E0, .piece = 1}}, .next = after_side},
            {.weapon_class = own, .name = "side_after_up", .label = "Side Slash", .pieces = {{.call = 0x09B9BFE8, .blend = 0x09B9BF98}, {.call = 0x09B9C08C, .blend = 0x09B9C074}},
             .hits = {{.record = 0x09B9C0E0, .piece = 1}}, .next = after_side},
            {.weapon_class = own, .name = "up", .label = "Upswing", .pieces = {{.call = 0x09B9C350}}, .hits = {{.record = 0x09B9C36C}}, .next = after_up},
            {.weapon_class = own, .name = "up_after_charge", .label = "Upswing", .pieces = {{.call = 0x09B9C3FC, .blend = 0x09B9C3C0}, {.call = 0x09B9C4A8}}, .hits = {{.record = 0x09B9C4E8, .piece = 1}}, .next = after_up},
            {.weapon_class = own, .name = "up_after_side", .label = "Upswing", .pieces = {{.call = 0x09B9C410, .blend = 0x09B9C3C0}, {.call = 0x09B9C4C4}}, .hits = {{.record = 0x09B9C4E8, .piece = 1}}, .next = after_up},
            charge("charge", {{.call = 0x09B9D360}}, 0x09B9D5BC, 0x09B9D5D8, ""),
            charge("charge_after_side", {{.call = 0x09B9D3CC}}, 0x09B9D3D0, 0x09B9D5A8, "_after_side"),
            charge("charge_after_up", {{.call = 0x09B9D3A4}, {.call = 0x09B9D560, .blend = 0x09B9D224}}, 0x09B9D5BC, 0x09B9D5D8, ""),
            charge("draw", {{.call = 0x09B9D388}, {.call = 0x09B9D480}}, 0x09B9D5BC, 0x09B9D5D8, "_drawn"),
            {.weapon_class = own, .name = "slash_after_bounce", .label = "Overhead Slash",
             .pieces = {{.call = 0x09B9C8A8}, {.call = 0x09B9CB18, .blend = {0x09C06D18, place_kind::byte}, .start = {0x09C06D19, place_kind::byte}}}, .hits = {{.record = 0x09B9CB3C, .piece = 1}}, .next = after_slash},
            bounce(own, 0x09B9D03C, 0x09B9D058, "slash_after_bounce"),
            dodge(own),
        };
        struct level {
            std::string number;
            std::string label;
            place record;
            place factor;
        };
        const std::vector<level> levels = {{"0", "Overhead Slash", 0x09B9E3FC, 0x09B9E3E4}, {"1", "Charged Slash I", 0x09B9E420, 0x09B9E3E0}, {"2", "Charged Slash II", 0x09B9E444, 0x09B9E3D4},
                                           {"3", "Charged Slash III", 0x09B9E46C, 0x09B9E454}};
        for (const level& one : levels) {
            out.push_back({.weapon_class = own, .name = "slash_" + one.number, .label = one.label, .pieces = {{.call = 0x09B9D858}}, .hits = {{.record = one.record, .factor = one.factor}}, .next = after_slash});
            out.push_back({.weapon_class = own, .name = "slash_" + one.number + "_drawn", .label = one.label, .pieces = {{.call = 0x09B9D858}}, .hits = {{.record = one.record, .factor = one.factor}}, .next = after_slash});
            out.push_back({.weapon_class = own, .name = "slash_" + one.number + "_after_side", .label = one.label, .pieces = {{.call = 0x09B9D884}, {.call = 0x09B9D9A0}},
                           .hits = {{.record = one.record, .piece = 1, .factor = one.factor}}, .next = after_slash});
        }
        return out;
    }

    std::vector<move_source> hammer() {
        constexpr int own = 2;
        const follow_ups after_second = from(0x09B9FD68, {"third_swing"}) + from(0x09B9FD14, {"dodge"});
        // the charge counts from the last piece, a level takes the same 30 frames as in the EBOOT, 0x09BA1B38 divides by it
        const auto charge = [](const std::string& name, std::vector<game::piece_source> pieces, const std::string& drawn = "") {
            const std::size_t loop = pieces.size();
            pieces.push_back({.call = 0x09BA02F0});
            return move_source{.weapon_class = own, .name = name, .pieces = std::move(pieces),
                               .next = at_once(0x09BA1AC0, {{.name = "release_0" + drawn, .piece = loop - 1}, {.name = "release_1" + drawn, .piece = loop - 1, .charge = level_1}, {.name = "release_2" + drawn, .piece = loop - 1, .charge = level_2}}),
                               .bounces = false, .held = true};
        };
        std::vector<move_source> out = {
            idle(own, {"first_swing", "second_swing", "charge", "sheathe"}),
            sheathe(own, {"draw", "charge_drawn", "sharpen"}),
            sharpen(own, {"draw", "charge_drawn"}),
            draw(own, {{.call = 0x09BA0E94}, {.call = 0x09BA0EDC, .blend = 0x09BA0E44}}, {{.record = 0x09BA0F34, .at = 0x09BA0E4C, .piece = 1}}, from(0x09BA0FA4, {"charge_after_release"}) + from(0x09BA0FBC, {"dodge"})),
            {.weapon_class = own, .name = "first_swing", .label = "Side Swing", .pieces = {{.call = 0x09B9F904}}, .hits = {{.record = 0x09B9F91C}},
             .next = from(0x09B9F9A8, {"second_swing_after_first", "dodge"}) + from(0x09B9F9FC, {"charge_after_swing"})},
            {.weapon_class = own, .name = "second_swing", .label = "Pound", .pieces = {{.call = 0x09B9FAF4}}, .hits = {{.record = 0x09B9FB2C}}, .next = after_second},
            {.weapon_class = own, .name = "second_swing_after_first", .label = "Pound", .pieces = {{.call = 0x09B9FB78}, {.call = 0x09B9FBCC}}, .hits = {{.record = 0x09B9FBF0, .piece = 1}}, .next = after_second},
            {.weapon_class = own, .name = "third_swing", .label = "Second Pound", .pieces = {{.call = 0x09B9FE1C, .blend = 0x09B9FDE8}, {.call = 0x09B9FEE8}}, .hits = {{.record = 0x09B9FE4C}},
             .next = from({}, {"golf_swing"}, 0) + from(0x09BA0008, {"dodge"})},
            {.weapon_class = own, .name = "golf_swing", .label = "Golf Swing", .pieces = {{.call = 0x09BA111C}, {.call = 0x09BA1194}}, .hits = {{.record = 0x09BA11AC, .piece = 1}}, .next = from(0x09BA1204, {"dodge"}), .bounces = false},
            charge("charge", {{.call = 0x09BA01E8}}),
            charge("charge_drawn", {{.call = 0x09BA01E8}}, "_drawn"),
            charge("charge_after_swing", {{.call = 0x09BA0260}, {.call = 0x09BA0298}}),
            charge("charge_after_release", {{.call = 0x09BA01D0}}),
            {.weapon_class = own, .name = "release_0", .label = "Side Smash", .pieces = {{.call = 0x09BA0810, .blend = 0x09BA07E8, .until = 0x09BA07D0}, {.call = 0x09BA0B18}}, .hits = {{.record = 0x09BA083C}},
             .next = from(0x09BA0B8C, {"charge_after_release"}) + from(0x09BA0BAC, {"dodge"})},
            {.weapon_class = own, .name = "release_1", .label = "Charged Uppercut", .pieces = {{.call = 0x09BA0810, .blend = 0x09BA07E8}}, .hits = {{.record = 0x09BA083C}, {.record = 0x09BA09B8, .at = 0x09BA097C}},
             .next = from(0x09BA0A1C, {"charge_after_release"}) + from(0x09BA0A34, {"dodge"})},
            {.weapon_class = own, .name = "release_2", .label = "Superpound", .pieces = {{.call = 0x09BA0CC8}}, .hits = {{.record = 0x09BA0CF4}, {.record = 0x09BA0D3C, .at = 0x09BA0CB8}}, .next = from(0x09BA0D98, {"dodge"}), .bounces = false},
            {.weapon_class = own, .name = "smash_after_bounce", .label = "Side Smash", .pieces = {{.call = 0x09BA07F8, .blend = 0x09BA07B8, .until = 0x09BA07D0}, {.call = 0x09BA0B18}}, .hits = {{.record = 0x09BA083C}},
             .next = from(0x09BA0B8C, {"charge_after_release"}) + from(0x09BA0BAC, {"dodge"})},
            bounce(own, 0x09BA12E0, 0x09BA12FC, "smash_after_bounce"),
            dodge(own, from(0x09A990E4, {"charge"})),
        };
        // charged with the weapon on the back
        for (const std::string release : {"release_0", "release_1", "release_2"}) {
            move_source drawn = *std::ranges::find(out, release, &move_source::name);
            drawn.name += "_drawn";
            out.push_back(std::move(drawn));
        }
        return out;
    }

    std::vector<move_source> lance() {
        constexpr int own = 3;
        constexpr place thrust = 0x09BA1FC4;
        constexpr place up = 0x09BA2260;
        const names second = {"second_thrust", "second_up", "hop"};
        const names third = {"third_thrust", "third_up", "hop"};
        return {
            idle(own, {"thrust", "up", "sheathe"}),
            sheathe(own, {"draw", "sharpen"}),
            sharpen(own),
            draw(own, {{.call = 0x09BA1E54, .blend = 0x09BA1DF0}, {.call = 0x09BA1F50}}, {{.record = 0x09BA1E78}}, from(thrust, second)),
            {.weapon_class = own, .name = "thrust", .label = "Thrust", .pieces = {{.call = 0x09BA1E1C}}, .hits = {{.record = 0x09BA1E34}}, .next = from(thrust, second)},
            {.weapon_class = own, .name = "second_thrust", .label = "Thrust", .pieces = {{.call = 0x09BA1EA8}}, .hits = {{.record = 0x09BA1EE8}}, .next = from(thrust, third)},
            {.weapon_class = own, .name = "third_thrust", .label = "Last Thrust", .pieces = {{.call = 0x09BA1EA8}}, .hits = {{.record = 0x09BA1ECC}}, .next = from(thrust, {"hop"})},
            {.weapon_class = own, .name = "up", .label = "Upward Thrust", .pieces = {{.call = 0x09BA2178}}, .hits = {{.record = 0x09BA2190}}, .next = from(up, second)},
            {.weapon_class = own, .name = "second_up", .label = "Upward Thrust", .pieces = {{.call = 0x09BA21AC}}, .hits = {{.record = 0x09BA21EC}}, .next = from(up, third)},
            {.weapon_class = own, .name = "third_up", .label = "Last Upward Thrust", .pieces = {{.call = 0x09BA21AC}}, .hits = {{.record = 0x09BA21D0}}, .next = from(up, {"hop"})},
            {.weapon_class = own, .name = "thrust_after_bounce", .label = "Thrust", .pieces = {{.call = 0x09BA1F04, .blend = 0x09BA1DD8}}, .hits = {{.record = 0x09BA1F1C}}, .next = from(thrust, second)},
            bounce(own, 0x09BA2CD8, 0x09BA2D1C, "thrust_after_bounce"),
            hop(own, {"thrust", "up"}),
        };
    }

    std::vector<move_source> sword_and_shield() {
        constexpr int own = 4;
        const follow_ups after_first = from(0x09BA33F4, {"side", "round", "dodge"});
        const follow_ups after_rising = from(0x09BA3CC4, {"first_after_rising", "round", "dodge"});
        return {
            idle(own, {"first", "lunge", "round", "sheathe", "sharpen"}), // items are used from behind the shield
            sheathe(own, {"draw"}),
            sharpen(own),
            draw(own, {{.call = 0x09BA36BC, .blend = 0x09BA364C}, {.call = 0x09BA372C}}, {{.record = 0x09BA3744, .piece = 1}}, from(0x09BA3820, {"rising", "dodge"})),
            {.weapon_class = own, .name = "first", .label = "Vertical Slash", .pieces = {{.call = 0x09BA3224}}, .hits = {{.record = 0x09BA323C}}, .next = after_first},
            {.weapon_class = own, .name = "first_after_rising", .label = "Vertical Slash", .pieces = {{.call = 0x09BA32AC}}, .hits = {{.record = 0x09BA32C4}}, .next = after_first},
            {.weapon_class = own, .name = "side", .label = "Side Slash", .pieces = {{.call = 0x09BA3250, .blend = 0x09BA3200}}, .hits = {{.record = 0x09BA3268}}, .next = from(0x09BA33E8, {"return", "round", "dodge"})},
            {.weapon_class = own, .name = "return", .label = "Return Slash", .pieces = {{.call = 0x09BA327C, .blend = 0x09BA3200}}, .hits = {{.record = 0x09BA3294}, {.record = 0x09BA35E0, .at = 0x09BA3414}},
             .next = from(0x09BA33E0, {"round", "dodge"})},
            {.weapon_class = own, .name = "round", .label = "Round Slash", .pieces = {{.call = 0x09BA38EC}}, .hits = {{.record = 0x09BA3918}}, .next = from(0x09BA398C, {"dodge"})},
            {.weapon_class = own, .name = "lunge", .label = "Lunging Slash", .pieces = {{.call = 0x09BA3674}}, .hits = {{.record = 0x09BA368C}}, .next = from(0x09BA3820, {"rising", "dodge"})},
            {.weapon_class = own, .name = "lunge_after_bounce", .label = "Lunging Slash", .pieces = {{.call = 0x09BA36E0}}, .hits = {{.record = 0x09BA36F8}}, .next = from(0x09BA3820, {"rising", "dodge"})},
            {.weapon_class = own, .name = "rising", .label = "Rising Slash", .pieces = {{.call = 0x09BA3B04}}, .hits = {{.record = 0x09BA3B1C}}, .next = after_rising},
            {.weapon_class = own, .name = "rising_after_dodge", .label = "Rising Slash", .pieces = {{.call = 0x09BA3B34, .blend = 0x09BA3ADC}}, .hits = {{.record = 0x09BA3B4C}}, .next = after_rising},
            bounce(own, 0x09BA3DA8, 0x09BA3DEC, "lunge_after_bounce", 0x09BA3E18),
            dodge(own, from(0x09A99110, {"rising_after_dodge"})),
        };
    }

    // in demon mode, without it the dance does not exist
    std::vector<move_source> dual_blades() {
        constexpr int own = 6;
        constexpr std::uint32_t dance_times = 0x09C06D50;
        constexpr std::uint32_t dance_records = 0x09C06D78;
        const follow_ups after_first = from(0x09BA45DC, {"second", "spin", "demon_dance", "dodge"});
        const follow_ups after_rush = from(0x09BA4D30, {"reverse", "dodge"});
        const follow_ups after_reverse = from(0x09BA4F9C, {"first_after_reverse", "spin", "dodge"});
        const auto rush = [&](const std::string& name, const game::piece_source& piece, const place first, const place second) {
            return move_source{.weapon_class = own, .name = name, .label = "Rush Slash", .pieces = {piece},
                               .hits = {{.record = first}, {.record = second}, {.record = 0x09BA4D58, .at = 0x09BA4D00}, {.record = 0x09BA4D70, .at = 0x09BA4D00}}, .next = after_rush};
        };
        std::vector<game::hit_source> dance = {{.record = 0x09BA590C}};
        for (std::uint32_t index = 0; index < 8; index++) {
            dance.push_back({.record = {dance_records + index, place_kind::byte}, .at = {dance_times + 4 * index, place_kind::real}});
        }
        // the last step is two hits at once
        dance.push_back({.record = 0x09BA5A1C, .at = {dance_times + 32, place_kind::real}});
        dance.push_back({.record = 0x09BA5A34, .at = {dance_times + 32, place_kind::real}});
        return {
            idle(own, {"first", "spin", "demon_dance", "sheathe"}),
            sheathe(own, {"draw", "sharpen"}),
            sharpen(own),
            draw(own, {{.call = 0x09BA4B7C}, {.call = 0x09BA4C04, .blend = 0x09BA4AB8}},
                 {{.record = 0x09BA4C1C, .piece = 1}, {.record = 0x09BA4C34, .piece = 1}, {.record = 0x09BA4D58, .at = 0x09BA4D00, .piece = 1}, {.record = 0x09BA4D70, .at = 0x09BA4D00, .piece = 1}}, after_rush),
            {.weapon_class = own, .name = "first", .label = "First Slash", .pieces = {{.call = 0x09BA43D4}}, .hits = {{.record = 0x09BA43EC}}, .next = after_first},
            {.weapon_class = own, .name = "first_after_reverse", .label = "First Slash", .pieces = {{.call = 0x09BA445C}}, .hits = {{.record = 0x09BA4474}}, .next = after_first},
            {.weapon_class = own, .name = "second", .label = "Second Slash", .pieces = {{.call = 0x09BA4400, .blend = 0x09BA43B0}}, .hits = {{.record = 0x09BA4418}, {.record = 0x09BA47C4, .at = 0x09BA46D8}},
             .next = from(0x09BA45D0, {"third", "spin", "demon_dance", "dodge"})},
            {.weapon_class = own, .name = "third", .label = "Third Slash", .pieces = {{.call = 0x09BA442C, .blend = 0x09BA43B0}},
             .hits = {{.record = 0x09BA4444}, {.record = 0x09BA48B4, .at = 0x09BA47EC}, {.record = 0x09BA48EC, .at = 0x09BA48A0}}, .next = from(0x09BA45C8, {"spin", "demon_dance", "dodge"})},
            {.weapon_class = own, .name = "spin", .label = "Spinning Slash", .pieces = {{.call = 0x09BA539C, .until = 0x09BA5354}, {.call = 0x09BA5414}},
             .hits = {{.record = 0x09BA53CC}, {.record = 0x09BA54A0, .at = 0x09BA5470}, {.record = 0x09BA54D8, .at = 0x09BA548C}, {.record = 0x09BA5448, .piece = 1}, {.record = 0x09BA555C, .at = 0x09BA552C, .piece = 1},
                      {.record = 0x09BA5594, .at = 0x09BA5548, .piece = 1}},
             .next = from(0x09BA55CC, {"rush", "demon_dance", "dodge"})},
            rush("rush", {.call = 0x09BA4B18}, 0x09BA4B30, 0x09BA4B48),
            rush("rush_after_bounce", {.call = 0x09BA4BA0}, 0x09BA4BB8, 0x09BA4BD0),
            {.weapon_class = own, .name = "reverse", .label = "Reverse Slash", .pieces = {{.call = 0x09BA4E80}}, .hits = {{.record = 0x09BA4E98}}, .next = after_reverse},
            {.weapon_class = own, .name = "reverse_after_dodge", .label = "Reverse Slash", .pieces = {{.call = 0x09BA4E80, .start = 0x09BA4E70}}, .hits = {{.record = 0x09BA4E98}}, .next = after_reverse},
            {.weapon_class = own, .name = "demon_dance", .label = "Demon Dance", .pieces = {{.call = 0x09BA58D8}}, .hits = dance, .next = from(0x09BA5A80, {"dodge"}), .bounces = false},
            {.weapon_class = own, .name = "demon_mode", .label = "Demon Mode", .pieces = {{.call = 0x09BA511C, .until = 0x09BA5180}}, .bounces = false},
            bounce(own, 0x09BA5B90, 0x09BA5BD4, "rush_after_bounce", 0x09BA5C00),
            dodge(own, from(0x09A99110, {"reverse_after_dodge"})),
        };
    }

    std::vector<move_source> long_sword() {
        constexpr int own = 7;
        // a spirit slash the gauge is too low for becomes the weak one, the later ones do not start
        const auto spirit = [](const place window, const place needed, const std::string& full, const std::string& empty) {
            follow_ups out = {{.name = full, .from = window, .spirit = needed}};
            if (!empty.empty()) {
                out.push_back({.name = empty, .from = window, .spirit = needed, .spirit_missing = true});
            }
            return out;
        };
        constexpr place slash_window = 0x09BA6788;
        constexpr place second_window = 0x09BA6AB4;
        constexpr place fade_window = 0x09BA72B0;
        constexpr place spirit_window = 0x09BA77F0;
        constexpr place rise_window = 0x09BA7AFC;
        constexpr place spirit_2_window = 0x09BA7E60;
        constexpr place fade_2_window = 0x09BA80B8;
        constexpr place fade_3_window = 0x09BA83DC;
        const follow_ups after_slash = from(slash_window, {"second_slash", "stab_after_slash", "fade"}) + spirit(slash_window, 0x09BA8F44, "spirit_slash", "spirit_slash_empty") + from(0x09BA6808, {"dodge"});
        const follow_ups after_second = from(second_window, {"stab_after_slash", "fade"}) + spirit(second_window, 0x09BA8F44, "spirit_slash", "spirit_slash_empty") + from(0x09BA6B50, {"dodge"});
        const follow_ups after_spirit = from(spirit_window, {"rise", "stab_after_spirit"}) + spirit(spirit_window, 0x09BA901C, "spirit_slash_2", "") + from(0x09BA78C0, {"dodge"});
        const follow_ups after_empty = from(spirit_window, {"rise", "stab_after_spirit"}) + from(0x09BA78C0, {"dodge"});
        const follow_ups after_spirit_2 = from(spirit_2_window, {"rise_2", "stab_after_spirit_2"}) + spirit(spirit_2_window, 0x09BA90BC, "spirit_combo", "") + from(0x09BA7EFC, {"dodge"});
        const follow_ups after_combo = from(0x09BA884C, {"stab_after_slash"}) + from(0x09BA88E8, {"dodge"});
        const auto stab = [](const std::string& name, const std::vector<game::piece_source>& pieces, const place record) {
            return move_source{.weapon_class = own, .name = name, .label = "Stab", .pieces = pieces, .hits = {{.record = record, .piece = pieces.size() - 1}}, .next = from(0x09BA6F88, {"dodge"})};
        };
        const auto combo_hits = [](const std::size_t piece, const place first) {
            return std::vector<game::hit_source>{{.record = first, .piece = piece}, {.record = 0x09BA87EC, .at = 0x09BA8790, .piece = piece}, {.record = 0x09BA8838, .at = 0x09BA87C4, .piece = piece}};
        };
        return {
            {.weapon_class = own, .name = "idle", .next = from({}, {"slash", "stab", "fade", "sheathe"}) + spirit({}, 0x09BA8A5C, "spirit_slash", "spirit_slash_empty"), .bounces = false, .held = true},
            sheathe(own, {"draw", "sharpen"}),
            sharpen(own),
            draw(own, {{.call = 0x09BA6594}, {.call = 0x09BA65CC}}, {{.record = 0x09BA65F0, .piece = 1}}, after_slash),
            {.weapon_class = own, .name = "slash", .label = "Vertical Slash", .pieces = {{.call = 0x09BA6498}}, .hits = {{.record = 0x09BA64B0}}, .next = after_slash},
            {.weapon_class = own, .name = "slash_after_bounce", .label = "Vertical Slash", .pieces = {{.call = 0x09BA64E8, .blend = 0x09BA6468}, {.call = 0x09BA6520}}, .hits = {{.record = 0x09BA6544, .piece = 1}}, .next = after_slash},
            {.weapon_class = own, .name = "second_slash", .label = "Second Vertical Slash", .pieces = {{.call = 0x09BA6914}}, .hits = {{.record = 0x09BA6938}}, .next = after_second},
            {.weapon_class = own, .name = "second_slash_after_fade", .label = "Second Vertical Slash", .pieces = {{.call = 0x09BA69B0}, {.call = 0x09BA69F8}}, .hits = {{.record = 0x09BA6A1C, .piece = 1}}, .next = after_second},
            {.weapon_class = own, .name = "fade", .label = "Fade Slash", .pieces = {{.call = 0x09BA71F8}}, .hits = {{.record = 0x09BA721C}},
             .next = from(fade_window, {"rise_after_fade", "stab_after_rise"}) + spirit(fade_window, 0x09BA8F44, "spirit_slash", "spirit_slash_empty") + from(0x09BA734C, {"dodge"})},
            {.weapon_class = own, .name = "spirit_slash", .label = "Spirit Slash I", .pieces = {{.call = 0x09BA74A0}}, .hits = {{.record = 0x09BA74CC}}, .next = after_spirit, .bounces = false, .spirit = 0x09BA74DC},
            {.weapon_class = own, .name = "spirit_slash_after_fade", .label = "Spirit Slash I", .pieces = {{.call = 0x09BA758C}, {.call = 0x09BA765C}}, .hits = {{.record = 0x09BA76B4, .piece = 1}}, .next = after_spirit, .bounces = false,
             .spirit = 0x09BA75D8},
            {.weapon_class = own, .name = "spirit_slash_empty", .label = "Weak Spirit Slash", .pieces = {{.call = 0x09BA74A0}}, .hits = {{.record = 0x09BA7508}}, .next = after_empty},
            {.weapon_class = own, .name = "spirit_slash_empty_after_fade", .label = "Weak Spirit Slash", .pieces = {{.call = 0x09BA758C}, {.call = 0x09BA765C}}, .hits = {{.record = 0x09BA76D0, .piece = 1}}, .next = after_empty},
            {.weapon_class = own, .name = "rise", .label = "Rising Slash", .pieces = {{.call = 0x09BA7A08}, {.call = 0x09BA7A44}}, .hits = {{.record = 0x09BA7A68, .piece = 1}},
             .next = from(rise_window, {"stab_after_rise"}) + spirit(rise_window, 0x09BA8FB0, "spirit_slash_2_after_rise", "") + from(0x09BA7B98, {"dodge"})},
            {.weapon_class = own, .name = "spirit_slash_2", .label = "Spirit Slash II", .pieces = {{.call = 0x09BA7CB0}}, .hits = {{.record = 0x09BA7CD4}}, .next = after_spirit_2, .bounces = false, .spirit = 0x09BA7CE4},
            {.weapon_class = own, .name = "spirit_slash_2_after_rise", .label = "Spirit Slash II", .pieces = {{.call = 0x09BA7D54}, {.call = 0x09BA7DBC}}, .hits = {{.record = 0x09BA7DE0, .piece = 1}}, .next = after_spirit_2, .bounces = false,
             .spirit = 0x09BA7D70},
            {.weapon_class = own, .name = "rise_2", .label = "Second Rising Slash", .pieces = {{.call = 0x09BA7FFC}}, .hits = {{.record = 0x09BA8020}},
             .next = from(fade_2_window, {"stab_after_rise_2"}) + spirit(fade_2_window, 0x09BA910C, "spirit_combo_after_rise", "") + from(0x09BA8154, {"dodge"})},
            {.weapon_class = own, .name = "rise_after_fade", .label = "Second Rising Slash", .pieces = {{.call = 0x09BA82D4}, {.call = 0x09BA831C}}, .hits = {{.record = 0x09BA8340, .piece = 1}},
             .next = from(fade_3_window, {"second_slash_after_fade", "stab_after_rise_2"}) + spirit(fade_3_window, 0x09BA8A5C, "spirit_slash_after_fade", "spirit_slash_empty_after_fade") + from(0x09BA8478, {"dodge"})},
            {.weapon_class = own, .name = "spirit_combo", .label = "Spirit Slash III", .pieces = {{.call = 0x09BA8594}}, .hits = combo_hits(0, 0x09BA85B8), .next = after_combo, .bounces = false, .spirit = 0x09BA85C8},
            {.weapon_class = own, .name = "spirit_combo_after_rise", .label = "Spirit Slash III", .pieces = {{.call = 0x09BA8638}, {.call = 0x09BA86A8}}, .hits = combo_hits(1, 0x09BA86CC), .next = after_combo, .bounces = false,
             .spirit = 0x09BA865C},
            stab("stab", {{.call = 0x09BA6C84}}, 0x09BA6CA8),
            stab("stab_after_slash", {{.call = 0x09BA6D14}, {.call = 0x09BA6DF0}}, 0x09BA6E5C),
            stab("stab_after_rise", {{.call = 0x09BA6D2C}, {.call = 0x09BA6E08}}, 0x09BA6E5C),
            stab("stab_after_rise_2", {{.call = 0x09BA6D44}, {.call = 0x09BA6E08}}, 0x09BA6E5C),
            stab("stab_after_spirit", {{.call = 0x09BA6D5C}, {.call = 0x09BA6E20}}, 0x09BA6E5C),
            stab("stab_after_spirit_2", {{.call = 0x09BA6D74}, {.call = 0x09BA6E38}}, 0x09BA6E5C),
            bounce(own, 0x09BA707C, 0x09BA7098, "slash_after_bounce"),
            dodge(own),
        };
    }

    std::vector<move_source> hunting_horn() {
        constexpr int own = 8;
        constexpr std::uint32_t swings = 0x09BAB600;
        constexpr std::uint32_t pokes = 0x09BAA674;
        constexpr std::uint32_t more_pokes = 0x09BAA8EC;
        constexpr std::uint32_t notes = 0x09BAB8AC; // of a recital
        constexpr std::uint32_t out_of_idle = 0x09BAB4B8;
        const follow_ups after_right = at_once(swings, from(0x09BAA12C, {"left", "pound"})) + from(0x09BAA0A4, {"dodge"}) + at_once(0x09BAA0C8, from(0x09BAA088, {"quick_recital"}));
        // in a recital a swing takes from the stance of one note to that of another, the notes count from the left
        const auto swing = [](const std::string& name, const std::uint32_t row, const names& next) {
            constexpr std::uint32_t table = 0x09C06DD8;
            constexpr std::uint32_t entry = 12;
            const std::uint32_t at = table + entry * row;
            const place record = {at + 10, place_kind::byte};
            const game::piece_source first = {.call = 0x09BAAB70, .animation = {at + 4, place_kind::half}};
            const game::piece_source second = {.call = 0x09BAABDC, .animation = {at + 6, place_kind::half}, .start = {at + 8, place_kind::half}};
            const bool turns = row > 3; // out of the stance first
            return move_source{.weapon_class = own, .name = name, .label = "Recital Swing", .pieces = turns ? std::vector{first, second} : std::vector{first}, .hits = {{.record = record, .piece = turns ? 1U : 0U}},
                               .next = at_once(notes, from({}, next)), .held = true};
        };
        const auto leave = [](const std::string& name, const std::vector<game::piece_source>& pieces, const place record) {
            return move_source{.weapon_class = own, .name = name, .label = "End Recital", .pieces = pieces, .hits = {{.record = record, .piece = pieces.size() - 1}}, .next = at_once(swings, from(0x09BAB0BC, {"right", "left", "pound"})), .bounces = false};
        };
        constexpr place leave_blend = 0x09BAAF74;
        // the swing to the first note, a recital goes on from it
        move_source drawn = swing("draw", 6, {"leave_1"});
        drawn.label = "Draw Attack";
        drawn.next.append_range(from(0x09BAAD4C, {"dodge"}));
        move_source out_of_stance = idle(own, {"right", "left", "poke", "pound", "sheathe"});
        out_of_stance.next = at_once(out_of_idle, out_of_stance.next);
        return {
            out_of_stance,
            sheathe(own, {"draw", "sharpen"}),
            sharpen(own),
            drawn,
            {.weapon_class = own, .name = "right", .label = "Right Swing", .pieces = {{.call = 0x09BA9E5C}}, .hits = {{.record = 0x09BA9E74}}, .next = after_right},
            {.weapon_class = own, .name = "right_after_bounce", .label = "Right Swing", .pieces = {{.call = 0x09BA9EBC, .blend = 0x09BA9E30}, {.call = 0x09BA9F44, .animation = 0x09BA9EF4}}, .hits = {{.record = 0x09BA9F68, .piece = 1}},
             .next = after_right},
            {.weapon_class = own, .name = "left", .label = "Left Swing", .pieces = {{.call = 0x09BAA1F8}}, .hits = {{.record = 0x09BAA21C}}, .next = at_once(swings, from(0x09BAA3E8, {"right", "pound"})) + from(0x09BAA368, {"dodge"}) + at_once(0x09BAA384, from(0x09BAA34C, {"quick_recital"}))},
            {.weapon_class = own, .name = "poke", .label = "Hilt Stab", .pieces = {{.call = 0x09BAA4B0}}, .hits = {{.record = 0x09BAA4D4}}, .next = at_once(pokes, from(0x09BAA560, {"right", "left", "pound", "second_poke"})) + from(0x09BAA5B4, {"dodge"})},
            {.weapon_class = own, .name = "second_poke", .label = "Hilt Stab", .pieces = {{.call = 0x09BAA6F4}, {.call = 0x09BAA738}}, .hits = {{.record = 0x09BAA75C, .piece = 1}},
             .next = at_once(more_pokes, from(0x09BAA7D8, {"right", "left", "pound", "third_poke"})) + from(0x09BAA82C, {"dodge"})},
            {.weapon_class = own, .name = "third_poke", .label = "Hilt Stab", .pieces = {{.call = 0x09BAA6F4}, {.call = 0x09BAA738}}, .hits = {{.record = 0x09BAA75C, .piece = 1}}, .next = from(0x09BAA7D4, {"dodge"})},
            {.weapon_class = own, .name = "recital", .label = "Recital", .pieces = {{.call = 0x09BAA9FC}}, .hits = {{.record = 0x09BAAAA4}},
             .next = at_once(notes, from({}, {"swing_1_to_2", "swing_1_to_3", "leave_1"})), .bounces = false, .held = true},
            // out of a swing, after the hilt it takes a move more
            {.weapon_class = own, .name = "quick_recital", .label = "Recital", .pieces = {{.call = 0x09BA99CC}}, .next = at_once(notes, from({}, {"swing_3_to_1", "swing_3_to_2", "leave_3"})), .bounces = false, .held = true},
            swing("swing_1_to_2", 0, {"swing_2_to_1", "swing_2_to_3", "leave_2"}),
            swing("swing_1_to_3", 3, {"swing_3_to_1", "swing_3_to_2", "leave_3"}),
            swing("swing_2_to_1", 6, {"swing_1_to_2", "swing_1_to_3", "leave_1"}),
            swing("swing_2_to_3", 7, {"swing_3_to_1", "swing_3_to_2", "leave_3"}),
            swing("swing_3_to_1", 10, {"swing_1_to_2", "swing_1_to_3", "leave_1"}),
            swing("swing_3_to_2", 8, {"swing_2_to_1", "swing_2_to_3", "leave_2"}),
            leave("leave_1", {{.call = 0x09BAAFA4, .blend = leave_blend}}, 0x09BAAFC8),
            leave("leave_2", {{.call = 0x09BAAFE8, .blend = leave_blend}, {.call = 0x09BAB03C}}, 0x09BAB060),
            leave("leave_3", {{.call = 0x09BAB008, .blend = leave_blend}, {.call = 0x09BAB03C}}, 0x09BAB060),
            {.weapon_class = own, .name = "pound", .label = "Pound", .pieces = {{.call = 0x09BAB148}}, .hits = {{.record = 0x09BAB16C}, {.record = 0x09BAB1D4, .at = 0x09BAB18C}}, .next = from(0x09BAB230, {"dodge"}), .bounces = false},
            bounce(own, 0x09BAB304, 0x09BAB348, "right_after_bounce"),
            dodge(own),
        };
    }

    std::vector<move_source> gunlance() {
        constexpr int own = 9;
        constexpr std::uint32_t shot_call = 0x09BAE47C;
        constexpr std::uint32_t more_shots = 0x09BAE778;
        constexpr place shot_at = 0x09BAE5A0;
        constexpr place thrust_window = 0x09BAE2CC;
        constexpr place slam_window = 0x09BAF144;
        constexpr place swing_window = 0x09BAEABC;
        const follow_ups after_thrust = from(thrust_window, {"second_thrust", "slam_after_thrust", "shot", "hop"});
        const follow_ups after_slam = from(slam_window, {"shot_after_slam", "hop"});
        const follow_ups swing_hop = from(0x09BAEB2C, {"hop"});
        const auto shot = [](const std::string& name, const std::uint32_t way, const std::vector<game::piece_source>& second, follow_ups next) {
            std::vector<game::piece_source> pieces = {{.call = shot_call, .animation = {0x09C06F98 + 2 * way, place_kind::half}, .blend = {0x09C06FA8 + way, place_kind::byte}}};
            pieces.append_range(second);
            return move_source{.weapon_class = own, .name = name, .label = "Shell", .pieces = pieces, .hits = {{.at = shot_at, .piece = pieces.size() - 1, .kind = hit_kind::shell}}, .next = std::move(next), .bounces = false};
        };
        const follow_ups after_shot = at_once(more_shots, from(0x09BAE688, {"next_shot"})) + from(0x09BAE738, {"thrust_after_shot", "slam"});
        const follow_ups after_swing_shot = at_once(more_shots, from(0x09BAE6A0, {"next_shot_after_swing"})) + from(0x09BAE81C, {"swing"});
        const follow_ups after_slam_shot = at_once(more_shots, from(0x09BAE6B8, {"next_shot_after_slam"})) + from(0x09BAE81C, {"swing"});
        const auto swing = [&](const std::string& name, const std::vector<game::piece_source>& pieces, const place record, const names& next) {
            return move_source{.weapon_class = own, .name = name, .label = "Guard Thrust", .pieces = pieces, .hits = {{.record = record, .piece = pieces.size() - 1}}, .next = from(swing_window, next) + swing_hop};
        };
        return {
            idle(own, {"thrust", "slam", "drawn_shot", "guard", "sheathe"}),
            sheathe(own, {"draw", "sharpen"}),
            sharpen(own),
            draw(own, {{.call = 0x09BAF414}, {.call = 0x09BAF47C}}, {{.record = 0x09BAF494, .piece = 1}}, from(0x09BAF5B4, {"second_thrust", "shot"}) + from(0x09BAF638, {"hop"})),
            {.weapon_class = own, .name = "guard", .label = "Guard", .next = from(0x09A89148, {"reload", "swing", "wyvern_fire"}), .bounces = false, .held = true},
            {.weapon_class = own, .name = "thrust", .label = "Thrust", .pieces = {{.call = 0x09BAE050}}, .hits = {{.record = 0x09BAE068}}, .next = after_thrust},
            {.weapon_class = own, .name = "thrust_after_shot", .label = "Thrust", .pieces = {{.call = 0x09BAE180}}, .hits = {{.record = 0x09BAE198}}, .next = after_thrust},
            {.weapon_class = own, .name = "thrust_after_bounce", .label = "Thrust", .pieces = {{.call = 0x09BAE13C}}, .hits = {{.record = 0x09BAE154}}, .next = after_thrust},
            {.weapon_class = own, .name = "second_thrust", .label = "Thrust", .pieces = {{.call = 0x09BAE0D8}}, .hits = {{.record = 0x09BAE118}}, .next = from(thrust_window, {"third_thrust", "slam_after_second", "shot", "hop"})},
            {.weapon_class = own, .name = "third_thrust", .label = "Last Thrust", .pieces = {{.call = 0x09BAE0D8}}, .hits = {{.record = 0x09BAE0FC}}, .next = from(thrust_window, {"shot", "hop"})},
            {.weapon_class = own, .name = "slam", .label = "Upswing", .pieces = {{.call = 0x09BAEFFC}}, .hits = {{.record = 0x09BAF03C}}, .next = from(slam_window, {"swing_after_slam"}) + after_slam},
            {.weapon_class = own, .name = "slam_after_thrust", .label = "Upswing", .pieces = {{.call = 0x09BAF01C}}, .hits = {{.record = 0x09BAF03C}}, .next = from(slam_window, {"last_swing_after_slam"}) + after_slam},
            {.weapon_class = own, .name = "slam_after_second", .label = "Upswing", .pieces = {{.call = 0x09BAF01C}}, .hits = {{.record = 0x09BAF03C}}, .next = after_slam},
            swing("swing", {{.call = 0x09BAE98C}}, 0x09BAE9A4, {"second_swing", "slam_after_thrust", "shot_after_swing"}),
            swing("second_swing", {{.call = 0x09BAE98C}}, 0x09BAE9A4, {"third_swing", "slam_after_second", "shot_after_swing"}),
            swing("third_swing", {{.call = 0x09BAE98C}}, 0x09BAE9A4, {"shot_after_swing"}),
            swing("swing_after_slam", {{.call = 0x09BAE9CC}, {.call = 0x09BAE9F8}}, 0x09BAEA10, {"third_swing", "slam_after_second", "shot_after_swing"}),
            swing("last_swing_after_slam", {{.call = 0x09BAE9CC}, {.call = 0x09BAE9F8}}, 0x09BAEA10, {"shot_after_swing"}),
            shot("shot", 0, {}, after_shot),
            shot("shot_after_swing", 1, {}, after_swing_shot),
            shot("shot_after_slam", 2, {}, after_slam_shot),
            shot("drawn_shot", 3, {{.call = 0x09BAE504}}, after_shot),
            shot("next_shot", 4, {}, after_shot),
            shot("next_shot_after_swing", 5, {{.call = 0x09BAE518, .animation = 0x09BAE4E4}}, after_swing_shot),
            shot("next_shot_after_slam", 6, {{.call = 0x09BAE52C, .animation = 0x09BAE4D8}}, after_slam_shot),
            {.weapon_class = own, .name = "reload", .label = "Reload", .pieces = {{.call = 0x09BAF2B0}}, .hits = {{.at = 0x09BAF2E8, .kind = hit_kind::reload}}, .bounces = false},
            {.weapon_class = own, .name = "quick_reload", .label = "Reload", .pieces = {{.call = 0x09BAF2C8}}, .hits = {{.at = 0x09BAF2E8, .kind = hit_kind::reload}}, .bounces = false},
            {.weapon_class = own, .name = "wyvern_fire", .label = "Wyvern's Fire", .pieces = {{.call = 0x09BAEC4C}, {.call = 0x09BAEC98, .frames = 0x09BAECF4}, {.call = 0x09BAED78}},
             .hits = {{.at = 0x09BAEE20, .piece = 2, .kind = hit_kind::wyvern}}, .bounces = false},
            bounce(own, 0x09BAF788, 0x09BAF7CC, "thrust_after_bounce"),
            hop(own, {"thrust", "slam", "quick_reload"}),
        };
    }

    // a bowgun loads and shoots in whole animations, which one is up to the recoil
    std::vector<move_source> bowgun(const int own) {
        constexpr place shot_at = 0x09B9E694;
        constexpr place rapid_window = 0x09B9EA2C;
        constexpr place slow_rapid_window = 0x09B9EA30;
        const auto shot = [&](const std::string& name, const std::uint32_t call, const place until = {}) {
            return move_source{.weapon_class = own, .name = name, .label = "Shot", .pieces = {{.call = call, .until = until}}, .hits = {{.at = shot_at, .kind = hit_kind::shell}}, .bounces = false};
        };
        std::vector<move_source> out = {
            {.weapon_class = own, .name = "idle", .next = from({}, {"shot_weak", "shot_medium", "shot_strong"}) + at_once(0x09B9F20C, from({}, {"reload"})), .bounces = false, .held = true},
            shot("shot_weak", 0x09B9E760),
            shot("shot_medium", 0x09B9E738),
            shot("shot_strong", 0x09B9E784),
            {.weapon_class = own, .name = "reload", .label = "Reload", .pieces = {{.call = 0x09B9EC80}}, .bounces = false},
        };
        constexpr int light_bowgun = 5;
        if (own == light_bowgun) {
            // rapid fire: the first shot, the ones between, the last one by its pace
            out.append_range(std::vector{
                shot("rapid_first", 0x09B9E760, rapid_window), shot("rapid_first_slow", 0x09B9E760, slow_rapid_window),
                shot("rapid_next", 0x09B9EBF4, rapid_window), shot("rapid_next_slow", 0x09B9EBDC, slow_rapid_window),
                shot("rapid_last_0", 0x09B9EB78), shot("rapid_last_1", 0x09B9EB3C), shot("rapid_last_2", 0x09B9EAFC), shot("rapid_last_3", 0x09B9EB9C),
            });
        }
        return out;
    }

    std::vector<move_source> bow() {
        constexpr int own = 10;
        constexpr place shot_at = 0x09BB0424;
        return {
            {.weapon_class = own, .name = "idle", .next = at_once(0x09BB1908, from({}, {"draw"})), .bounces = false, .held = true},
            {.weapon_class = own, .name = "draw", .label = "Draw", .pieces = {{.call = 0x09BB0724}, {.call = 0x09BB0890}}, .next = at_once(0x09BB0974, from(0x09BB08C4, {"shot", "shot_uncharged"})), .bounces = false, .held = true},
            {.weapon_class = own, .name = "shot", .label = "Shot", .pieces = {{.call = 0x09BB02C4}}, .hits = {{.at = shot_at, .kind = hit_kind::shell}}, .next = at_once(0x09BB0474, from(0x09BB048C, {"draw"})), .bounces = false},
            {.weapon_class = own, .name = "shot_uncharged", .label = "Shot", .pieces = {{.call = 0x09BB02EC}}, .hits = {{.at = shot_at, .kind = hit_kind::shell}}, .next = at_once(0x09BB0474, from(0x09BB0488, {"draw"})), .bounces = false},
            {.weapon_class = own, .name = "coat", .label = "Coating", .pieces = {{.call = 0x09BB1640}}, .bounces = false},
        };
    }
}

std::vector<game::move_source> game::move_sources() {
    std::vector<move_source> out;
    for (const std::vector<move_source>& own : {great_sword(), hammer(), lance(), sword_and_shield(), dual_blades(), long_sword(), hunting_horn(), gunlance(), bowgun(1), bowgun(5), bow()}) {
        out.append_range(own);
    }
    // a move nothing follows ends in the idle stance
    for (move_source& one : out) {
        if (!one.held) {
            one.next.push_back({.name = "idle"});
        }
    }
    return out;
}

std::vector<game::code_value_source> game::code_value_sources() {
    return {
        {"sharpen.effect", 0x09A9ED40}, // the unit the sharpness comes back
        {"sharpen.skip_from", 0x09A9ED0C}, // Sharpening Skl Inc jumps from here
        {"sharpen.skip_to", 0x09A9ED3C},
        {"sharpen.restored", 0x09A9EDA8}, // by a whetstone, 50 to a colour
        {"focus.charge", 0x088D4528}, // Focus counts a frame of charging as this many
        {"distracted.charge", 0x088D4564},
        {"wyvern_fire.cooldown", 0x09BAEEC4}, // frames
        {"wyvern_fire.cooldown_short", 0x09BAEEC8},
        {"spirit.boost_frames", 0x09BA95C4}, // how long a full gauge raises the attack
        {"spirit.boost", 0x09A6346C}, // in percent
        {"spirit.drain_frames", 0x09A646E0}, // the gauge falls by one this often
        {"spirit.focus", 0x09BA94EC},
        {"spirit.distracted", 0x09BA952C},
        {"song.first_note", 0x09BA990C}, // frames in a stance
        {"song.next_note", 0x09BA9A9C},
        {"song.length.0", 0x09BAC55C}, // frames of a song by its effect, what playing it again adds, both with Flute Expert
        {"song.more.0", 0x09BAC564},
        {"song.length_expert.0", 0x09BAC544},
        {"song.more_expert.0", 0x09BAC54C},
        {"song.length.1", 0x09BAC62C},
        {"song.more.1", 0x09BAC634},
        {"song.length_expert.1", 0x09BAC604},
        {"song.more_expert.1", 0x09BAC60C},
        {"song.length.2", 0x09BAC64C},
        {"song.more.2", 0x09BAC654},
        {"song.length_expert.2", 0x09BAC610},
        {"song.more_expert.2", 0x09BAC614},
        {"song.length.30", 0x09BAD7E4},
        {"song.more.30", 0x09BAD7EC},
        {"song.length_expert.30", 0x09BAD7CC},
        {"song.more_expert.30", 0x09BAD7D4},
        {"song.power.1", 0x088DBA54}, // of the attack after the second time, 30 is of the element
        {"song.power.2", 0x088DBA74},
        {"song.power.30", 0x088DD1F0},
        {"spirit.attack", {0x088DB8F4, place_kind::step}}, // a full gauge adds it to the raw attack
        {"demon_mode.power", 0x09B63C38},
        {"stamina.full", 0x09A60FA4}, // without food
        {"stamina.back", 0x09A647F0}, // every frame
        {"stamina.dodge", 0x09A98E50},
        {"stamina.demon_mode", 0x09A64A28}, // every frame
        {"stamina.draw", 0x09BB1EDC}, // every frame a bow is drawn
        {"stamina.runner_mask", {0x09A655DC, place_kind::mask}}, // of the frame number, Runner spares the frames it leaves something of
        {"stamina.flat_footed_every", 0x09A65644}, // so many frames one is taken twice
        {"stamina.constitution_1", 0x09A658C8}, // of a dodge with Constitution -1 and -2, +1 and +2 save a quarter and a half
        {"stamina.constitution_2", 0x09A658F8},
        {"hit.bounce", 0x09C3E504}, // a hide this hard throws the weapon back
        {"hit.good", 0x09C3EC5C}, // from here the animation stands still for a moment
        {"sharpness.badly_timed.0", {0x09CF4638, place_kind::real}},
        {"sharpness.badly_timed.1", {0x09CF4648, place_kind::real}},
        {"sharpness.badly_timed.2", {0x09CF4658, place_kind::real}},
        {"sharpness.badly_timed.3", {0x09CF4668, place_kind::real}},
        {"sharpness.badly_timed.4", {0x09CF4678, place_kind::real}},
        {"sharpness.badly_timed.5", {0x09CF4688, place_kind::real}},
        {"sharpness.badly_timed.6", {0x09CF4698, place_kind::real}},
        {"sharpness.attack.0", {0x09CF46B8, place_kind::real}},
        {"sharpness.attack.1", {0x09CF46BC, place_kind::real}},
        {"sharpness.attack.2", {0x09CF46C0, place_kind::real}},
        {"sharpness.attack.3", {0x09CF46C4, place_kind::real}},
        {"sharpness.attack.4", {0x09CF46C8, place_kind::real}},
        {"sharpness.attack.5", {0x09CF46CC, place_kind::real}},
        {"sharpness.attack.6", {0x09CF46D0, place_kind::real}},
        {"sharpness.element.0", {0x09CF46D4, place_kind::real}},
        {"sharpness.element.1", {0x09CF46D8, place_kind::real}},
        {"sharpness.element.2", {0x09CF46DC, place_kind::real}},
        {"sharpness.element.3", {0x09CF46E0, place_kind::real}},
        {"sharpness.element.4", {0x09CF46E4, place_kind::real}},
        {"sharpness.element.5", {0x09CF46E8, place_kind::real}},
        {"sharpness.element.6", {0x09CF46EC, place_kind::real}},
        {"sharpness.hit", {0x09CF46F0, place_kind::half}},
        {"sharpness.bounce", {0x09CF46F2, place_kind::half}},
        {"critical.better", 0x09B63B84},
        {"critical.worse", 0x09B63B18},
        {"dual_blades.element", 0x09B63DAC},
        {"dual_blades.dance_element", 0x09B63E50}, // on top of the other one
        {"spirit.gain_weak", {0x09CF46AC, place_kind::real}}, // of the gauge a hit fills, by how well it hits
        {"spirit.gain", {0x09CF46B0, place_kind::real}},
        {"spirit.gain_good", {0x09CF46B4, place_kind::real}},
        {"shell.loaded.0", 0x09A60B58}, // Normal, Wide, Long
        {"shell.loaded.1", 0x09A60B34},
        {"shell.loaded.2", 0x09A60B30},
        {"shell.sharpness.0", 0x09BB0084},
        {"shell.sharpness.1", 0x09BB007C},
        {"shell.sharpness.2", 0x09BB0070},
        {"wyvern_fire.sharpness", 0x09BAEE8C},
        {"gunlance.thrust.radius", {0x09BF6F44, place_kind::real}}, // one of the lance itself, all of them lie before the hand that holds it
        {"gunlance.thrust.from", {0x09BF6F50, place_kind::real}},
        {"gunlance.thrust.to", {0x09BF6F5C, place_kind::real}},
        {"shell.near.0.radius", {0x09C062CC, place_kind::real}}, // Normal, Wide, Long for four frames
        {"shell.near.0.from", {0x09C062D8, place_kind::real}},
        {"shell.near.0.to", {0x09C062E4, place_kind::real}},
        {"shell.near.1.radius", {0x09C0631C, place_kind::real}},
        {"shell.near.1.from", {0x09C06328, place_kind::real}},
        {"shell.near.1.to", {0x09C06334, place_kind::real}},
        {"shell.near.2.radius", {0x09C0636C, place_kind::real}},
        {"shell.near.2.from", {0x09C06378, place_kind::real}},
        {"shell.near.2.to", {0x09C06384, place_kind::real}},
        {"shell.far.0.radius", {0x09C0640C, place_kind::real}}, // and what follows when they hit nothing
        {"shell.far.0.from", {0x09C06418, place_kind::real}},
        {"shell.far.0.to", {0x09C06424, place_kind::real}},
        {"shell.far.1.radius", {0x09C0645C, place_kind::real}},
        {"shell.far.1.from", {0x09C06468, place_kind::real}},
        {"shell.far.1.to", {0x09C06474, place_kind::real}},
        {"shell.far.2.radius", {0x09C064AC, place_kind::real}},
        {"shell.far.2.from", {0x09C064B8, place_kind::real}},
        {"shell.far.2.to", {0x09C064C4, place_kind::real}},
        {"wyvern_fire.radius", {0x09C063BC, place_kind::real}},
        {"wyvern_fire.from", {0x09C063C8, place_kind::real}},
        {"wyvern_fire.to", {0x09C063D4, place_kind::real}},
        {"wyvern_fire.again", {0x09C06582, place_kind::byte}}, // the low four bits, how often it hits after the first time
        {"shell.low_sharpness", 0x09B97718},
        {"artillery.shell", 0x09B977D8},
        {"artillery_god.shell", 0x09B97868},
        {"artillery.crag", 0x09B7CC60},
        {"artillery_god.crag", 0x09B7CD40},
        {"bow.attack.0", {0x09C01258, place_kind::real}},
        {"bow.attack.1", {0x09C0125C, place_kind::real}},
        {"bow.attack.2", {0x09C01260, place_kind::real}},
        {"bow.attack.3", {0x09C01264, place_kind::real}},
        {"bow.element.0", {0x09C01270, place_kind::real}},
        {"bow.element.1", {0x09C01274, place_kind::real}},
        {"bow.element.2", {0x09C01278, place_kind::real}},
        {"bow.element.3", {0x09C0127C, place_kind::real}},
        {"bow.arrow_speed.0", {0x09C012B0, place_kind::real}}, // added to the speed of the arrow
        {"bow.arrow_speed.1", {0x09C012C8, place_kind::real}},
        {"bow.arrow_speed.2", {0x09C012E0, place_kind::real}},
        {"bow.arrow_speed.3", {0x09C012F8, place_kind::real}},
        {"bow.arrow_spread.0", {0x09C012B4, place_kind::real}}, // the spread of its speed times this
        {"bow.arrow_spread.1", {0x09C012CC, place_kind::real}},
        {"bow.arrow_spread.2", {0x09C012E4, place_kind::real}},
        {"bow.arrow_spread.3", {0x09C012FC, place_kind::real}},
        {"bow.arrow_fall.0", {0x09C012B8, place_kind::real}}, // added to the fall of the arrow
        {"bow.arrow_fall.1", {0x09C012D0, place_kind::real}},
        {"bow.arrow_fall.2", {0x09C012E8, place_kind::real}},
        {"bow.arrow_fall.3", {0x09C01300, place_kind::real}},
        {"bow.arrow_fall_spread.0", {0x09C012BC, place_kind::real}}, // the spread of its fall times this
        {"bow.arrow_fall_spread.1", {0x09C012D4, place_kind::real}},
        {"bow.arrow_fall_spread.2", {0x09C012EC, place_kind::real}},
        {"bow.arrow_fall_spread.3", {0x09C01304, place_kind::real}},
        {"bow.arrow_lift.0", {0x09C012C0, place_kind::real}}, // added to its lift
        {"bow.arrow_lift.1", {0x09C012D8, place_kind::real}},
        {"bow.arrow_lift.2", {0x09C012F0, place_kind::real}},
        {"bow.arrow_lift.3", {0x09C01308, place_kind::real}},
        {"bow.arrow_sway.0", {0x09C012C4, place_kind::real}}, // its sway times this
        {"bow.arrow_sway.1", {0x09C012DC, place_kind::real}},
        {"bow.arrow_sway.2", {0x09C012F4, place_kind::real}},
        {"bow.arrow_sway.3", {0x09C0130C, place_kind::real}},
        {"bow.poison.0", {0x09C012A0, place_kind::real}},
        {"bow.poison.1", {0x09C012A4, place_kind::real}},
        {"bow.poison.2", {0x09C012A8, place_kind::real}},
        {"bow.poison.3", {0x09C012AC, place_kind::real}},
        {"bow.paralysis.0", {0x09C01280, place_kind::real}},
        {"bow.paralysis.1", {0x09C01284, place_kind::real}},
        {"bow.paralysis.2", {0x09C01288, place_kind::real}},
        {"bow.paralysis.3", {0x09C0128C, place_kind::real}},
        {"bow.sleep.0", {0x09C01290, place_kind::real}},
        {"bow.sleep.1", {0x09C01294, place_kind::real}},
        {"bow.sleep.2", {0x09C01298, place_kind::real}},
        {"bow.sleep.3", {0x09C0129C, place_kind::real}},
        {"power_coating.power", 0x09B89730},
        {"poison_coating.improved", 0x09B89624},
        {"paralysis_coating.improved", 0x09B895BC},
        {"sleep_coating.improved", 0x09B895F8},
        {"whetstone.carried", {0x0899B093, place_kind::byte}},
        {"power_coating.carried", {0x0899AE6B, place_kind::byte}}, // the most a hunter takes along
        {"poison_coating.carried", {0x0899AE83, place_kind::byte}},
        {"paralysis_coating.carried", {0x0899AE9B, place_kind::byte}},
        {"sleep_coating.carried", {0x0899AEB3, place_kind::byte}},
        {"close_range_coating.carried", {0x0899AECB, place_kind::byte}},
        {"status.growths", 0x09AC7B30}, // how many times the threshold of a status grows, the second one in the quests of MONSTER_RANK.HARD
        {"status.growths_hard", 0x09AC7B08},
        {"status.raised", 0x09C3F978}, // of the raw damage while the monster is paralysed
        {"status.asleep", 0x09C3F968}, // and of the first hit on a sleeping one
        {"status.sleep_wait", 0x09AC772C}, // frames it takes to count as asleep
        {"shot.distance.0", {0x09C01330, place_kind::real}}, // the power by the range a shot is in
        {"shot.distance.1", {0x09C01334, place_kind::real}},
        {"shot.distance.2", {0x09C01338, place_kind::real}},
        {"shot.distance.3", {0x09C0133C, place_kind::real}},
        {"shot.distance.4", {0x09C01340, place_kind::real}},
        {"shot.radius", {0x09BF93BC, place_kind::real}},
        {"bomb.speed", {0x09BF9DD8, place_kind::real}}, // of Clust S along both sides, 0x09B6AE48
        {"bomb.speed_spread", {0x09BF9DDC, place_kind::real}}, // times a chance from 0 to 1, the same one for all of it
        {"bomb.up", 0x09B6AEA4}, // times the speed
        {"bomb.fall", {0x09BF9DE0, place_kind::real}},
        {"bomb.fall_spread", {0x09BF9DE4, place_kind::real}},
        {"bomb.waits", {0x09BF9918, place_kind::byte}}, // in units of the clock, before it can hit
        {"bomb.radius", {0x09BF93BC, place_kind::real}},
        {"bowgun.barrel_speed", {0x08976970, place_kind::real}}, // 0x09B6ABC0 adds it to SHOT_SPEED with Long Barrel or Power Barrel
        {"bowgun.barrel_fall", {0x08976978, place_kind::real}}, // and this to SHOT_FALL
        {"bowgun.barrel_sway", {0x0897697C, place_kind::real}}, // and this to SHOT_SWAY, 0x09B6CE30
        {"precision.fall_up", 0x09B6AB64}, // Shell Deviation Up, times SHOT_FALL and SHOT_SWAY before the barrel
        {"precision.sway_up", 0x09B6CDEC},
        {"precision.fall_down", 0x09B6AC24}, // Shell Deviation Down, after the barrel
        {"precision.sway_down", 0x09B6CE50},
        {"precision.arrow_fall_up", 0x09B88560},
        {"precision.arrow_sway_up", 0x09B89E68},
        {"precision.arrow_fall_down", 0x09B884E4},
        {"precision.arrow_sway_down", 0x09B89E84},
        {"shot.sway_until", 0x09B6CD9C}, // the first frame without
        {"shot.sway_below", 0x09B6CDC8}, // of 65536, how often a frame has one
        {"shot.chance.lift", 0x09B6CD74}, // times the frame it is added to the seed of the shot, 0x09B6D888
        {"shot.chance.sway", 0x09B6CDB8},
        {"shot.chance.side", 0x09B6CE74},
        {"low_health.attack", 0x088DBB54}, // Adrenaline +2 and Emboldened, times the attack
        {"shot.bounce", 0x09B6C844}, // half of the speed Normal S Lv3 loses towards the sphere
        {"shot.quiet", 0x09B69FF4}, // the frames after a bounce without a hit
        {"pellet.every", {0x09B6D014, place_kind::mask}}, // it swells when none of these bits of the frame is left
        {"pellet.radius.0", {0x09BF940C, place_kind::real}}, // Pellet S swells every four frames
        {"pellet.radius.1", {0x09BF945C, place_kind::real}},
        {"pellet.radius.2", {0x09BF94AC, place_kind::real}},
        {"pellet.radius.3", {0x09BF94FC, place_kind::real}},
        {"pellet.radius.4", {0x09BF954C, place_kind::real}},
        {"shot.skill.0", 0x09B6B7A0}, // Rapid and Normal, Scatter and Pellet, Pierce, as the kinds of a bow's shot by five
        {"shot.skill.1", 0x09B6B804},
        {"shot.skill.2", 0x09B6B7E0},
        {"shot.element_up", 0x09B6BA54}, // of Flaming S and the other elements
        {"shot.status_up", 0x09B6B8E4},
        {"bowgun.damage", 0x09C3F1F4},
        {"bowgun.weak_recoil", 0x09A6A970}, // below it the shortest animation
        {"bowgun.medium_recoil", 0x09A6A980},
        {"bowgun.recoil_silencer", {0x09A6A928, place_kind::step}},
        {"bowgun.recoil_1", {0x09A6A968, place_kind::step}}, // Recoil Down +1 and +2
        {"bowgun.recoil_2", {0x09A6A94C, place_kind::step}},
        {"bowgun.recoil_auto_reload", {0x09A6A8E8, place_kind::step}},
        {"bowgun.fast_reload", 0x09B9F4B0}, // below it the fastest animation
        {"bowgun.medium_reload", 0x09B9F4B8},
        {"bowgun.reload_speed_fast", 0x09B9ECE4},
        {"bowgun.reload_speed_slow", 0x09B9ECD0},
        {"bowgun.reload_skill.47", {0x09C06D22, place_kind::half}}, // by skill threshold
        {"bowgun.reload_skill.48", {0x09C06D26, place_kind::half}},
        {"bowgun.reload_skill.49", {0x09C06D2A, place_kind::half}},
        {"bowgun.reload_skill.50", {0x09C06D2E, place_kind::half}},
        {"bowgun.reload_skill.51", {0x09C06D32, place_kind::half}},
        {"bowgun.reload_skill.52", {0x09C06D36, place_kind::half}},
        {"bow.coat_speed.47", 0x09BB1680},
        {"bow.coat_speed.48", 0x09BB16A8},
        {"bow.coat_speed.49", 0x09BB16D0},
        {"bow.coat_speed.50", 0x09BB16F8},
        {"bow.coat_speed.51", 0x09BB1720},
        {"bow.coat_speed.52", 0x09BB1748},
        {"dodge.safe", 0x09A98E1C}, // frames nothing hits the hunter
        {"dodge.safe_1", {0x09A8696C, place_kind::step}}, // with Evade +1 and +2
        {"dodge.safe_2", {0x09A86948, place_kind::step}},
        {"guard.light.0", 0x09A67EF8}, // by weapon class, a push below it hardly moves the shield
        {"guard.hard.0", 0x09A67EF0}, // and one from here on moves it the most
        {"guard.light.1", 0x09A68034},
        {"guard.hard.1", 0x09A68034},
        {"guard.light.3", 0x09A6808C},
        {"guard.hard.3", 0x09A68084},
        {"guard.light.4", 0x09A67E94},
        {"guard.hard.4", 0x09A67E94},
        {"guard.light.9", 0x09A6808C},
        {"guard.hard.9", 0x09A68084},
        {"guard.less_1", {0x09A67E10, place_kind::step}}, // of the push with Guard +1 and +2, a bowgun has none of them
        {"guard.less_2", {0x09A67DDC, place_kind::step}},
        {"guard.more_1", {0x09A67E44, place_kind::step}}, // with Guard -1 and -2
        {"guard.more_2", {0x09A67E78, place_kind::step}},
        {"guard.wear.0", 0x09A67F64}, // of a Great Sword by how far a blow moves it
        {"guard.wear.1", 0x09A67F48},
        {"guard.wear.2", 0x09A67F1C},
        {"hurt.light_push", 0x09A66EC4}, // a weak blow with less push hardly stops the hunter
        {"hurt.19", 0x09A8B4B4}, // frames a quake shakes the hunter, by MONSTER_ATTACK.KIND
        {"hurt.20", 0x09A8B4B8},
        {"potion.health", 0x09AA658C}, // of a Mega Potion
        {"potion.speed_quick", 0x09A9E4C4}, // units in a frame with Quick Eating, others drink two
    };
}

std::vector<game::busy_source> game::busy_sources() {
    constexpr int any = 0; // the hunters with every weapon do it the same way
    const auto roar = [](const std::string& name, const int times) { return busy_source{name, any, {{.call = 0x09A8A85C, .times = times}, {.call = 0x09A8A8DC}}}; };
    std::vector<busy_source> out = {
        {"dodge.frames", any, {{.call = dodge_call}}},
        {"hop.frames", 3, {{.call = hop_call}}},
        {"guard.frames.0.0", 0, {{.call = 0x09A8A490, .animation = 0x09A8A470}}}, // by weapon class and how far the shield moves, a class without the middle one has none
        {"guard.frames.0.1", 0, {{.call = 0x09A88508}}},
        {"guard.frames.0.2", 0, {{.call = 0x09A88554, .animation = 0x09A88534}}},
        {"guard.frames.1.0", 1, {{.call = 0x09A8A47C, .animation = 0x09A8A474}}},
        {"guard.frames.1.2", 1, {{.call = 0x09A88540}}},
        {"guard.frames.3.0", 3, {{.call = 0x09A8A490, .animation = 0x09A8A470}}},
        {"guard.frames.3.1", 3, {{.call = 0x09A8851C, .animation = 0x09A884FC}}},
        {"guard.frames.3.2", 3, {{.call = 0x09A88554, .animation = 0x09A88534}}},
        {"guard.frames.4.0", 4, {{.call = 0x09A8A490, .animation = 0x09A8A470}}},
        {"guard.frames.4.2", 4, {{.call = 0x09A88554, .animation = 0x09A88534}}},
        {"guard.frames.9.0", 9, {{.call = 0x09A8A490, .animation = 0x09A8A470}}},
        {"guard.frames.9.1", 9, {{.call = 0x09A8851C, .animation = 0x09A884FC}}},
        {"guard.frames.9.2", 9, {{.call = 0x09A88554, .animation = 0x09A88534}}},
        {"hurt.1", any, {{.call = 0x09A883C8}, {.call = 0x09A88408}}}, // by MONSTER_ATTACK.KIND, from the front
        {"hurt.2", any, {{.call = 0x09A88AA4, .frames = 0x09A88C94, .lands = true}, {.call = 0x09A88DAC}, {.call = 0x09A88DE4, .blend = 0x09A88A3C}}}, // flies, lies and gets up
        {"hurt.3", any, {{.call = 0x09A89934, .rise = 0x09A89DC0, .fall = 0x09A89E50}, {.call = 0x09A89F88}, {.call = 0x09A89FEC}}}, // flies high
        {"hurt.5", any, {{.call = 0x09A8A5B4, .until = 0x09A8A584, .times = 2}, {.call = 0x09A8A7B8}}}, // wind
        {"hurt.6", any, {{.call = 0x09A8A5B4, .until = 0x09A8A590}, {.call = 0x09A8A620}}},
        {"hurt.7", any, {{.call = 0x09A891E4}}},
        roar("hurt.22", 1),
        roar("hurt.23", 2),
        roar("hurt.24", 3),
        roar("hurt.25", 4),
        {"potion.frames", any, {{.call = 0x09A9E2E8}, {.call = 0x09AA7A68}}}, // drinks and shows it
    };
    constexpr int weapon_classes = 11;
    for (int weapon_class = 0; weapon_class < weapon_classes; weapon_class++) { // a weak blow with the weapon in the hand
        out.push_back({std::format("hurt.1.light.{}", weapon_class), weapon_class, {{.call = 0x09A8A234}}});
        if (weapon_class == 4) { // drinks behind the shield
            continue;
        }
        // the hands have to be free for a potion, a blade is drawn with an attack
        const auto blend = [weapon_class](const std::uint32_t table) { return place(table + 2 * static_cast<std::uint32_t>(weapon_class), place_kind::byte); };
        std::vector<piece_source> pieces = {{.call = 0x09A97460, .blend = blend(0x09BB2998)}};
        if (weapon_class == 1 || weapon_class == 5 || weapon_class == 10) {
            pieces.push_back({.call = 0x09A97408, .blend = blend(0x09BB2980)});
        }
        out.push_back({std::format("potion.hands.{}", weapon_class), weapon_class, std::move(pieces)});
    }
    return out;
}
