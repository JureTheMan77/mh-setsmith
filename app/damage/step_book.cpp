#include "step_book.h"

#include "blade_steps.h"

namespace user_data {
    step_book::step_book(attacker weapon, const target_part& part, const move_book& book, const double poison_of_hit) : weapon(std::move(weapon)), part(part), book(book), poison_of_hit(poison_of_hit) {
    }

    const std::vector<move_edge>& step_book::of(const int colour, const stance how) const {
        const auto found = known.find({colour, how});
        if (found != known.end()) {
            return found->second;
        }
        const attacker fighting = how == stance::spirited ? weapon.with_attack(weapon.get_attack() + static_cast<int>(book.get("spirit.attack"))) : weapon;
        std::vector<move_edge> steps = blade_steps(fighting, part, colour, book, how);
        if (poison_of_hit > 0) {
            for (move_edge& step : steps) {
                damage_split damage = step.get_damage();
                damage.add_other(damage_source::poison, poison_of_hit * step.get_hits());
                step = step.with_damage(damage);
            }
        }
        return known.emplace(std::pair(colour, how), std::move(steps)).first->second;
    }
} // user_data
