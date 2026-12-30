#include "attack_answer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <vector>

#include "blade_wear.h"
#include "class_plan.h"
#include "named_moves.h"
#include "stamina.h"
#include "threshold_ids.h"

namespace user_data {
    namespace {
        using data_structures::weapon_class;

        constexpr double most_lost = 0.9;
        constexpr double run = 18.4; // units in a frame, measured in the animation of the sprint

        // MONSTER_ATTACK.KIND
        constexpr int blow = 2; // knocks the hunter over
        constexpr int high_blow = 3; // throws the hunter high, 4 does the same
        constexpr int last_blow = 4;
        constexpr int strong_wind = 5;
        constexpr int weak_wind = 6;
        constexpr int dragon_wind = 7;
        constexpr int quake = 19;
        constexpr int last_quake = 20;
        constexpr int roar = 22;
        constexpr int loud_roar = 26;
        constexpr int last_roar = 30;
        constexpr int roar_lengths = 4;

        bool is_roar(const int kind) {
            return kind >= roar && kind <= last_roar;
        }

        bool is_wind(const int kind) {
            return kind >= strong_wind && kind <= dragon_wind;
        }

        bool is_quake(const int kind) {
            return kind == quake || kind == last_quake;
        }

        // whether a skill lets the hunter go on
        bool is_spared(const attacker& weapon, const int kind) {
            if (is_wind(kind)) {
                return weapon.has(threshold_ids::dragon_wind) || (kind != dragon_wind && weapon.has(threshold_ids::high_wind)) || (kind == weak_wind && weapon.has(threshold_ids::low_wind));
            }
            if (is_quake(kind)) {
                return weapon.has(threshold_ids::quake);
            }
            return is_roar(kind) && (weapon.has(threshold_ids::high_grade_earplug) || (kind < loud_roar && weapon.has(threshold_ids::earplug)));
        }

        // until the hunter can attack again
        double hurt_frames(const attacker& weapon, const attack_contact& contact, const move_book& book) {
            if (is_roar(contact.kind)) {
                // two kinds are the longest of the loud ones
                const int length = contact.kind < loud_roar ? contact.kind - roar : std::min(contact.kind - loud_roar, roar_lengths - 1);
                return book.get("hurt", roar + length);
            }
            if (is_wind(contact.kind) || is_quake(contact.kind)) {
                return book.get("hurt", contact.kind);
            }
            if (contact.kind >= blow && contact.kind <= last_blow) {
                return book.get("hurt", std::min(contact.kind, high_blow));
            }
            return contact.push < book.get("hurt.light_push") ? book.get("hurt.1.light", static_cast<int>(weapon.get_class())) : book.get("hurt.1");
        }

        bool can_guard(const attacker& weapon, const attack_contact& contact) {
            if (contact.needs_guard_inc && !weapon.has(threshold_ids::guard_inc)) {
                return false;
            }
            switch (weapon.get_class()) {
                case weapon_class::great_sword:
                case weapon_class::lance:
                case weapon_class::sword_and_shield:
                case weapon_class::gunlance:
                    return true;
                default:
                    return weapon.has_shield();
            }
        }

        double push_of(const attacker& weapon, const int push, const move_book& book) {
            if (weapon.get_class() == weapon_class::heavy_bowgun) {
                return push;
            }
            const char* const name = weapon.has(threshold_ids::guard_2) ? "guard.less_2" : weapon.has(threshold_ids::guard_1) ? "guard.less_1" :
                weapon.has(threshold_ids::guard_minus_2) ? "guard.more_2" : weapon.has(threshold_ids::guard_minus_1) ? "guard.more_1" : nullptr;
            return name != nullptr ? std::max(push + book.get(name), 1.0) : push;
        }

        // without the resistances, an attack does not say its element
        double health_of(const attacker& weapon, const attack_contact& contact, const double strength) {
            constexpr double half_at = 80; // so much defence takes half of it
            return weapon.get_defence() ? contact.might * strength * half_at / (half_at + *weapon.get_defence()) : 0;
        }

        // of a potion, with what it takes to have the hands free
        double healing_frames(const attacker& weapon, const double health, const move_book& book) {
            if (health <= 0) {
                return 0;
            }
            const double healed = book.get("potion.health") * (weapon.has(threshold_ids::recovery_up) ? 1.25 : weapon.has(threshold_ids::recovery_down) ? 0.75 : 1);
            const double drinking = book.get("potion.frames") * (weapon.has(threshold_ids::quick_eating) ? units_in_frame / book.get("potion.speed_quick") : 1);
            // it drinks behind the shield of a sword
            const double hands = weapon.get_class() == weapon_class::sword_and_shield ? 0 : book.get("potion.hands", static_cast<int>(weapon.get_class()));
            return health / healed * (drinking + hands);
        }

        answer guarded(const attacker& weapon, const attack_contact& contact, const move_book& book, const double strength) {
            const int kind = static_cast<int>(weapon.get_class());
            const double push = push_of(weapon, contact.push, book);
            const int moved = push >= book.get("guard.hard", kind) ? 2 : push >= book.get("guard.light", kind) ? 1 : 0;
            answer out(book.get(std::format("guard.frames.{}", kind), moved));
            if (weapon.get_class() == weapon_class::great_sword && !is_wind(contact.kind) && !is_quake(contact.kind) && !is_roar(contact.kind)) {
                out.sharpness = worn(weapon, static_cast<int>(std::abs(book.get("guard.wear", moved))));
            }
            // a hard push gets through the shield, and so does what only Guard Inc holds
            if (moved == 2 || contact.needs_guard_inc) {
                out.health = health_of(weapon, contact, strength) * (weapon.get_class() == weapon_class::heavy_bowgun ? 0.5 : 0.25);
            }
            return out;
        }

        double safe_frames(const attacker& weapon, const move_book& book) {
            const double more = weapon.has(threshold_ids::evade_2) ? book.get("dodge.safe_2") : weapon.has(threshold_ids::evade_1) ? book.get("dodge.safe_1") : 0;
            return book.get("dodge.safe") + more;
        }

        answer dodged(const attacker& weapon, const move_book& book) {
            const bool hops = weapon.get_class() == weapon_class::lance || weapon.get_class() == weapon_class::gunlance;
            return {book.get(hops ? "hop.frames" : "dodge.frames"), 0, static_cast<double>(std::abs(stamina_of_dodge(weapon, book)))};
        }

        // with what the edge, the stamina and the health cost later
        double all_frames(const attacker& weapon, const answer& one, const move_book& book) {
            double out = one.frames + healing_frames(weapon, one.health, book);
            if (one.sharpness > 0) {
                const double skipped = weapon.has(threshold_ids::fast_sharpening) ? (book.get("sharpen.skip_to") - book.get("sharpen.skip_from")) / units_in_frame : 0;
                out += one.sharpness * (frames_between(book.moves_of(weapon.get_class()), "sharpen", "draw") - skipped) / restored_by_whetstone(weapon, book);
            }
            // only a bow needs it for its attacks
            return weapon.get_class() == weapon_class::bow ? out + one.stamina / book.get("stamina.back") : out;
        }
    }

    answer cheapest_answer(const attacker& weapon, const attack_contact& contact, const move_book& book, const double strength) {
        if (is_spared(weapon, contact.kind)) {
            return {0};
        }
        std::vector<answer> answers = {{hurt_frames(weapon, contact, book), 0, 0, health_of(weapon, contact, strength)}};
        if (contact.frames <= safe_frames(weapon, book)) {
            answers.push_back(dodged(weapon, book));
        }
        if (can_guard(weapon, contact)) {
            answers.push_back(guarded(weapon, contact, book, strength));
        }
        if (contact.away) {
            answers.push_back({contact.frames + 2 * *contact.away / run});
        }
        return *std::ranges::min_element(answers, {}, [&](const answer& one) { return all_frames(weapon, one, book); });
    }

    double lost_share(const attacker& weapon, const std::span<const attack_contact> contacts, const move_book& book, const double strength) {
        double frames = 0;
        for (const attack_contact& one : contacts) {
            frames += one.count * all_frames(weapon, cheapest_answer(weapon, one, book, strength), book);
        }
        return std::min(frames / fight_frames, most_lost);
    }

    lost_time lost_times(const attacker& weapon, const target& monster, const move_book& book) {
        if (!monster.has_attacks()) {
            return {};
        }
        const bool far = weapon.get_class() == weapon_class::bow || data_structures::is_bowgun(weapon.get_class());
        const auto shares = [&](const bool enraged) {
            const double strength = monster.get_rank().get_attack() * (enraged && monster.get_rage() ? monster.get_rage()->get_attack() : 1);
            std::vector<double> out;
            for (std::size_t part = 0; part < monster.get_parts().size(); part++) {
                out.push_back(lost_share(weapon, monster.get_motion().attacks_at({enraged, far, part}), book, strength));
            }
            return out;
        };
        return {shares(false), shares(true)};
    }
} // user_data
