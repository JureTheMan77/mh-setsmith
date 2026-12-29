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

    // Part 0 is a ball with a radius of 50 in front of the monster, so a hunter 100 from its edge has its middle place at 0, 650.
    constexpr double beside = 100;

    game::body_places body() {
        return {.x = 0, .z = 0, .hunter_x = 0, .hunter_z = 800, .ground = 0, .parts = {game::part_place{0, 500, 50}}};
    }

    game::monster_attack blow(const int number, const game::point& place, const double radius, const int push = 30) {
        return {.number = number, .kind = 2, .might = 30, .push = push, .needs_guard_inc = false, .shapes = {{place, place, radius}}};
    }

    std::vector<game::counted_contact> at_place(const game::counted_fight& fight, const int place) {
        std::vector<game::counted_contact> out;
        for (const game::counted_contact& one : fight.contacts) {
            if (one.place == place) {
                out.push_back(one);
            }
        }
        return out;
    }

    constexpr int middle = 2;

    void one_attack() {
        game::contact_counter counter(beside);
        counter.stand(body());
        counter.add({});
        for (int frame = 0; frame < 10; frame++) {
            counter.add({blow(1, {0, 70, 650}, 30)});
        }
        counter.add({});
        const game::counted_fight found = counter.finish();
        check(found.frames == 12, "every frame counts");
        check(found.contacts == std::vector{game::counted_contact{0, middle, 2, 30, false, 10, 100}}, "an attack over a place is one contact there and none at the others");

        game::contact_counter past(beside);
        past.stand(body());
        past.add({blow(1, {400, 70, 650}, 30)});
        check(past.finish().contacts.empty(), "an attack past the places is none");
    }

    void half_circle() {
        // each place alone: to both sides of the part, across and straight ahead of it
        const double across = 150 / std::sqrt(2);
        const std::vector<game::point> places = {{-150, 70, 500}, {-across, 70, 500 + across}, {0, 70, 650}, {across, 70, 500 + across}, {150, 70, 500}};
        for (int number = 0; number < 5; number++) {
            game::contact_counter counter(beside);
            counter.stand(body());
            counter.add({blow(1, places.at(number), 1)});
            const std::vector<game::counted_contact> found = counter.finish().contacts;
            check(found.size() == 1 && (found.front().place == number || found.front().place == 4 - number), "place " + std::to_string(number));
        }
        // a part in the middle of the monster is attacked from where the hunter comes
        game::body_places inside = body();
        inside.parts.front() = game::part_place{0, 1, 50};
        inside.hunter_x = 800;
        inside.hunter_z = 0;
        game::contact_counter counter(beside);
        counter.stand(inside);
        counter.add({blow(1, {150, 70, 0}, 1)});
        check(at_place(counter.finish(), middle).size() == 1, "the hunter does not go round to a part in the middle");
    }

    void together() {
        game::contact_counter counter(beside);
        counter.stand(body());
        const game::point here = {0, 70, 650};
        for (int frame = 0; frame < 12; frame++) {
            std::vector<game::monster_attack> now;
            if (frame < 8) {
                now.push_back(blow(1, here, 30, 20));
            }
            if (frame >= 5) {
                now.push_back(blow(2, here, 130, 40));
                now.back().needs_guard_inc = true;
            }
            counter.add(now);
        }
        const std::vector<game::counted_contact> found = at_place(counter.finish(), middle);
        check(found == std::vector{game::counted_contact{0, middle, 2, 40, true, 12, 200}}, "attacks at the same time are one contact, as long as both and as strong as the stronger");

        game::contact_counter apart(beside);
        apart.stand(body());
        apart.add({blow(1, here, 30)});
        apart.add({blow(2, here, 30)});
        check(at_place(apart.finish(), middle).size() == 2, "one after the other are two");

        // the second hit of an attack is the same attack
        game::contact_counter again(beside);
        again.stand(body());
        again.add({blow(1, here, 30)});
        again.add({});
        again.add({blow(1, here, 30)});
        const std::vector<game::counted_contact> twice = at_place(again.finish(), middle);
        check(twice.size() == 1 && twice.front().frames == 3, "an attack that comes back is one contact until it is over");
    }

    void worst_kind() {
        const auto kind_of = [](const int one, const int other) {
            game::contact_counter counter(beside);
            counter.stand(body());
            game::monster_attack first = blow(1, {0, 70, 650}, 30);
            game::monster_attack second = first;
            first.kind = one;
            second.kind = other;
            second.number = 2;
            counter.add({first, second});
            return at_place(counter.finish(), middle).front().kind;
        };
        check(kind_of(2, 0x18) == 2 && kind_of(0x18, 2) == 2, "a blow that knocks down is worse than a roar");
        check(kind_of(1, 0x18) == 0x18 && kind_of(0x18, 1) == 0x18, "a roar is worse than a light blow");
        check(kind_of(0x16, 0x1B) == 0x1B && kind_of(0x1B, 0x16) == 0x1B, "a strong roar is worse than a roar");
        // the game takes 0x12 for a light blow
        check(kind_of(0x12, 2) == 2 && kind_of(2, 0x12) == 2 && kind_of(0x12, 6) == 6 && kind_of(6, 0x12) == 6, "anything is worse than 0x12");
        check(kind_of(5, 6) == 5 && kind_of(6, 5) == 5, "a strong wind is worse than a light one");
    }

    void ways_out() {
        const auto away = [](const std::vector<std::vector<game::monster_attack>>& frames) {
            game::contact_counter counter(beside);
            counter.stand(body());
            for (const auto& now : frames) {
                counter.add(now);
            }
            return at_place(counter.finish(), middle).front().away;
        };
        check(away({{blow(1, {0, 70, 650}, 700)}}) == std::nullopt, "there is no way out of a big one");
        check(away({{blow(1, {0, 70, 700}, 80)}}) == 100, "the shortest way is the one away from its middle");
        // it touches the hunter first, then everything on the other side
        check(away({{blow(1, {0, 70, 700}, 80)}, {blow(1, {0, 70, 0}, 640)}}).value_or(0) > 100, "what it touches later is no way out");
    }

    void moving() {
        game::contact_counter counter(beside);
        counter.stand(body());
        const game::monster_attack attack = blow(1, {0, 70, 650}, 30);
        counter.add({attack});
        game::body_places elsewhere = body();
        elsewhere.parts.front() = game::part_place{0, 2000, 50};
        elsewhere.parts.back() = game::part_place{0, 500, 50};
        counter.stand(elsewhere);
        counter.add({attack});
        counter.add({attack});
        const game::counted_fight found = counter.finish();
        check(at_place(found, middle) == std::vector{game::counted_contact{0, middle, 2, 30, false, 1, 100}, game::counted_contact{6, middle, 2, 30, false, 2, 100}}, "the places move with the parts and only then");
    }

    // the way out starts where the attack found the hunter, not where the part went during it
    void moving_during_an_attack() {
        const auto away = [](const double later) {
            game::contact_counter counter(beside);
            counter.stand(body());
            const game::monster_attack attack = blow(1, {0, 70, 560}, 80);
            counter.add({attack});
            game::body_places moved = body();
            moved.parts.front() = game::part_place{0, later, 50};
            counter.stand(moved);
            counter.add({attack});
            return at_place(counter.finish(), middle).front().away;
        };
        check(away(500).has_value() && away(420) == away(500), "the way out of an attack that lasts while the part moves");
    }

    void best_place() {
        const auto contact = [](const int part, const int place, const int frames) { return game::counted_contact{part, place, 2, 30, false, frames, 100}; };
        const auto many = [&](const int part, const std::vector<int>& counts, const int frames) {
            std::vector<game::counted_contact> out;
            for (int place = 0; place < static_cast<int>(counts.size()); place++) {
                out.insert(out.end(), counts.at(place), contact(part, place, frames));
            }
            return out;
        };
        // place 1 is the best of the first fight, place 3 of both
        const std::vector<game::attack_contact> found = game::contacts_of({{1500, many(0, {4, 1, 4, 2, 4}, 8)}, {1500, many(0, {4, 5, 4, 1, 4}, 8)}});
        check(found == std::vector{game::attack_contact{0, 2, 30, false, 8, 100, 9}}, "the place is the best of all fights, equal contacts are one row in five minutes");
        check(game::contacts_of({{9000, many(2, {1, 1, 1, 1, 0}, 8)}}).empty(), "a place that nothing reaches has no rows");
        const std::vector<game::attack_contact> parts = game::contacts_of({{9000, many(3, {2, 2, 2, 2, 2}, 6)}, {0, {}}});
        check(parts.size() == 1 && parts.front().part == 3 && parts.front().count == 2, "a fight without a frame changes nothing");
        check(game::contacts_of({}).empty(), "no fights");
    }
}

int main() {
    touching();
    one_attack();
    half_circle();
    together();
    worst_kind();
    ways_out();
    moving();
    moving_during_an_attack();
    best_place();
    std::cout << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
