#include "step_book.h"

#include "blade_steps.h"

namespace user_data {
    step_book::step_book(attacker weapon, const target_part& part, const move_book& book) : weapon(std::move(weapon)), part(part), book(book) {
    }

    const std::vector<move_edge>& step_book::of(const int colour, const stance how) const {
        const auto found = known.find({colour, how});
        if (found != known.end()) {
            return found->second;
        }
        const attacker fighting = how == stance::spirited ? weapon.with_attack(weapon.get_attack() + static_cast<int>(book.get("spirit.attack"))) : weapon;
        return known.emplace(std::pair(colour, how), blade_steps(fighting, part, colour, book, how)).first->second;
    }
} // user_data
