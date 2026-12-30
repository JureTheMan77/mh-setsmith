//
// Made up attacks around a made up monster, nothing here needs the game.
//

#include <cmath>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "game/attack_contacts.h"
#include "game/monster_attacks.h"

namespace {
    int checks = 0;
    int failures = 0;

    void check(const bool ok, const std::string& what) {
        checks++;
        if (!ok) {
            failures++;
            std::cout << "FAIL " << what << "\n";
        }
    }

    void touching() {
        const auto ball = [](const game::point& place, const double radius) {
            return game::monster_attack{.number = 1, .kind = 2, .might = 30, .push = 30, .needs_guard_inc = false, .shapes = {{place, place, radius}}};
        };
        // the hunter is two balls with a radius of 40, at 50 and at 90 above the ground
        check(game::touches(ball({0, 90, 0}, 60), 99, 0, 0), "an attack beside the hunter touches");
        check(!game::touches(ball({0, 90, 0}, 60), 101, 0, 0), "one a step away does not");
        check(game::touches(ball({0, 189, 0}, 60), 0, 0, 0), "one just above the head");
        check(!game::touches(ball({0, 191, 0}, 60), 0, 0, 0), "one over the head");
        check(game::touches(ball({0, 191, 0}, 60), 0, 0, 2), "the hunter stands higher");
        check(game::touches(ball({0, -49, 0}, 60), 0, 0, 0) && !game::touches(ball({0, -51, 0}, 60), 0, 0, 0), "one under the feet");
        game::monster_attack tail = ball({-500, 50, 0}, 20);
        tail.shapes.front().to = {500, 50, 0};
        check(game::touches(tail, 100, 59, 0) && !game::touches(tail, 100, 61, 0), "a stretched one touches along its length");
        check(game::touches(tail, 559, 0, 0) && !game::touches(tail, 561, 0, 0), "and at its end");
        tail.shapes.insert(tail.shapes.begin(), ball({5000, 50, 0}, 20).shapes.front());
        check(game::touches(tail, 100, 0, 0), "any of its shapes does");
        tail.shapes.clear();
        check(!game::touches(tail, 0, 0, 0), "one without a shape touches nothing");
    }

    constexpr game::hunter_spot here = {0, 650, 0};

    game::monster_attack blow(const int number, const game::point& place, const double radius, const int push = 30) {
        return {.number = number, .kind = 2, .might = 30, .push = push, .needs_guard_inc = false, .shapes = {{place, place, radius}}};
    }

    void beside_a_part() {
        // part 0 is a ball with a radius of 50 in front of the monster, a hunter 100 from its edge stands further ahead
        game::body_places body = {.x = 0, .z = 0, .hunter_x = 800, .hunter_z = 0, .ground = 0, .parts = {game::part_place{0, 500, 50}, game::part_place{0, 1, 50}}};
        const auto is_at = [&](const int part, const double x, const double z) {
            const std::optional<game::part_place> found = game::spot_beside(body, part, 100);
            return found && std::hypot(found->x - x, found->z - z) < 1;
        };
        check(is_at(0, 0, 650), "the hunter stands on the outer side of a part");
        check(is_at(1, 150, 1), "it does not go round to a part in the middle");
        body.parts.front()->x = -500;
        body.parts.front()->z = 0;
        check(is_at(0, -650, 0), "behind the monster");
        check(!game::spot_beside(body, 2, 100), "nobody stands beside a part that is not there");
    }

    void one_attack() {
        game::contact_counter counter;
        counter.add({}, here);
        for (int frame = 0; frame < 10; frame++) {
            counter.add({blow(1, {0, 70, 650}, 30)}, here);
        }
        counter.add({}, here);
        const game::counted_fight found = counter.finish();
        check(found.frames == 12, "every frame counts");
        check(found.contacts == std::vector{game::counted_contact{2, 30, false, 10, 100, 30}}, "an attack over the hunter is one contact");

        game::contact_counter past;
        past.add({blow(1, {400, 70, 650}, 30)}, here);
        check(past.finish().contacts.empty(), "an attack past the hunter is none");
    }

    void together() {
        game::contact_counter counter;
        const game::point there = {0, 70, 650};
        for (int frame = 0; frame < 12; frame++) {
            std::vector<game::monster_attack> now;
            if (frame < 8) {
                now.push_back(blow(1, there, 30, 20));
            }
            if (frame >= 5) {
                now.push_back(blow(2, there, 130, 40));
                now.back().needs_guard_inc = true;
                now.back().might = 50;
            }
            counter.add(now, here);
        }
        check(counter.finish().contacts == std::vector{game::counted_contact{2, 40, true, 12, 200, 50}}, "attacks at the same time are one contact, as long as both and as strong as the stronger");

        game::contact_counter apart;
        apart.add({blow(1, there, 30)}, here);
        apart.add({blow(2, there, 30)}, here);
        check(apart.finish().contacts.size() == 2, "one after the other are two");

        // the second hit of an attack is the same attack
        game::contact_counter again;
        again.add({blow(1, there, 30)}, here);
        again.add({}, here);
        again.add({blow(1, there, 30)}, here);
        const std::vector<game::counted_contact> twice = again.finish().contacts;
        check(twice.size() == 1 && twice.front().frames == 3, "an attack that comes back is one contact until it is over");
    }

    void worst_kind() {
        const auto kind_of = [](const int one, const int other) {
            game::contact_counter counter;
            game::monster_attack first = blow(1, {0, 70, 650}, 30);
            game::monster_attack second = first;
            first.kind = one;
            second.kind = other;
            second.number = 2;
            counter.add({first, second}, here);
            return counter.finish().contacts.front().kind;
        };
        check(kind_of(2, 0x18) == 2 && kind_of(0x18, 2) == 2, "a blow that knocks down is worse than a roar");
        check(kind_of(1, 0x18) == 0x18 && kind_of(0x18, 1) == 0x18, "a roar is worse than a light blow");
        check(kind_of(0x16, 0x1B) == 0x1B && kind_of(0x1B, 0x16) == 0x1B, "a strong roar is worse than a roar");
        // the game takes 0x12 for a light blow
        check(kind_of(0x12, 2) == 2 && kind_of(2, 0x12) == 2 && kind_of(0x12, 6) == 6 && kind_of(6, 0x12) == 6, "anything is worse than 0x12");
        check(kind_of(5, 6) == 5 && kind_of(6, 5) == 5, "a strong wind is worse than a light one");
    }

    void one_number_twice() {
        // a blow with wind around it is one attack of the game
        const auto of = [](const double blow_radius, const double wind_radius) {
            game::monster_attack hit = blow(1, {0, 70, 850}, blow_radius, 40);
            game::monster_attack wind = blow(1, {0, 70, 850}, wind_radius, 10);
            hit.kind = 1;
            wind.kind = 5;
            wind.might = 0;
            game::contact_counter counter;
            counter.add({hit, wind}, here);
            counter.add({hit, wind}, here);
            return counter.finish().contacts;
        };
        const std::vector<game::counted_contact> wind_only = of(30, 300);
        check(wind_only.size() == 1 && wind_only.front().kind == 5 && wind_only.front().push == 10 && wind_only.front().frames == 2, "only the wind of the attack reaches the hunter");
        const std::vector<game::counted_contact> both = of(300, 300);
        check(both.size() == 1 && both.front().kind == 5 && both.front().push == 40, "the wind is worse than the light blow with it");
        const std::vector<game::counted_contact> blow_only = of(300, 30);
        check(blow_only.size() == 1 && blow_only.front().kind == 1 && blow_only.front().push == 40, "only the blow of the attack reaches the hunter");
        check(wind_only.front().might == 0 && both.front().might == 30 && blow_only.front().might == 30, "the wind alone takes no health");
    }

    void ways_out() {
        const auto away = [](const std::vector<std::vector<game::monster_attack>>& frames) {
            game::contact_counter counter;
            for (const auto& now : frames) {
                counter.add(now, here);
            }
            return counter.finish().contacts.front().away;
        };
        check(away({{blow(1, {0, 70, 650}, 700)}}) == std::nullopt, "there is no way out of a big one");
        check(away({{blow(1, {0, 70, 700}, 80)}}) == 100, "the shortest way is the one away from its middle");
        // it touches the hunter first, then everything on the other side
        check(away({{blow(1, {0, 70, 700}, 80)}, {blow(1, {0, 70, 0}, 640)}}).value_or(0) > 100, "what it touches later is no way out");
    }

    void a_hunter_that_runs() {
        const game::monster_attack attack = blow(1, {0, 70, 650}, 30);
        game::contact_counter counter;
        counter.add({attack}, {0, 2000, 0});
        counter.add({attack}, here);
        counter.add({attack}, here);
        counter.add({attack}, {0, 2000, 0});
        check(counter.finish().contacts == std::vector{game::counted_contact{2, 30, false, 2, 100, 30}}, "it counts only while the hunter is there");
        // the way out starts where the attack found the hunter, not where it ran to
        const auto away = [](const double later) {
            game::contact_counter running;
            running.add({blow(1, {0, 70, 560}, 80)}, here);
            running.add({blow(1, {0, 70, 560}, 80)}, {0, later, 0});
            return running.finish().contacts.front().away;
        };
        check(away(650).has_value() && away(570) == away(650), "the way out of an attack that lasts while the hunter runs");
        game::contact_counter high;
        high.add({attack}, {0, 650, 500});
        check(high.finish().contacts.empty(), "the hunter stands higher than the attack");
    }

    void all_fights() {
        const game::counted_contact one = {2, 30, false, 8, 100, 20};
        const game::counted_contact other = {1, 30, false, 8, 100, 15};
        const game::counted_contact stronger = {2, 30, false, 8, 100, 50};
        const std::vector<game::attack_contact> found = game::contacts_of(3, {{1500, {one, other, one}}, {1500, {stronger}}, {0, {}}});
        check(found == std::vector{game::attack_contact{3, 1, 30, false, 8, 100, 3, 15}, game::attack_contact{3, 2, 30, false, 8, 100, 9, 30}}, "equal contacts are one row in five minutes with their mean might");
        check(game::contacts_of(0, {}).empty() && game::contacts_of(0, {{9000, {}}}).empty(), "no contacts");
    }
}

int main() {
    touching();
    beside_a_part();
    one_attack();
    together();
    worst_kind();
    one_number_twice();
    ways_out();
    a_hunter_that_runs();
    all_fights();
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
