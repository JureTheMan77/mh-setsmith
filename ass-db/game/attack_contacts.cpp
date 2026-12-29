#include "attack_contacts.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <numeric>
#include <ranges>
#include <tuple>
#include <utility>

namespace {
    constexpr double five_minutes = 9000;

    // the search for a way out
    constexpr int step = 50;
    constexpr int longest_way = 600;
    constexpr int directions = 16;

    // a part nearer to the middle of the monster is on no side of it
    constexpr double no_side = 50;

    // the time the hunter loses to it decides, see monster_attack for the kinds
    int badness(const int kind) {
        if (kind >= 0x1A) {
            return 5;
        }
        if (kind >= 0x16) {
            return 4;
        }
        switch (kind) {
            case 0x13:
            case 0x14: return 3;
            case 5:
            case 7: return 2;
            case 6: return 1;
            case 1:
            case 0x12: return 0;
            default: return 6;
        }
    }
}

game::contact_counter::contact_counter(const double distance) : distance(distance) {}

void game::contact_counter::stand(const body_places& body) {
    for (std::size_t part = 0; part < parts; part++) {
        const std::optional<part_place>& there = body.parts.at(part);
        spots.at(part).reset();
        if (!there) {
            continue;
        }
        double x = there->x - body.x;
        double z = there->z - body.z;
        if (std::hypot(x, z) < no_side) {
            x = body.hunter_x - body.x;
            z = body.hunter_z - body.z;
        }
        const double ahead = std::atan2(z, x);
        std::array<spot, places>& around = spots.at(part).emplace();
        for (std::size_t place = 0; place < places; place++) {
            const double angle = ahead + std::numbers::pi * (static_cast<double>(place) / (places - 1) - 0.5);
            around.at(place) = {there->x + (there->radius + distance) * std::cos(angle), there->z + (there->radius + distance) * std::sin(angle), body.ground};
        }
    }
}

void game::contact_counter::add(const std::vector<monster_attack>& now) {
    for (const monster_attack& one : now) {
        auto known = std::ranges::find(seen, one.number, [](const seen_attack& other) { return other.attack.number; });
        if (known == seen.end()) {
            known = seen.insert(seen.end(), {one});
        }
        else {
            known->attack.shapes.insert(known->attack.shapes.end(), one.shapes.begin(), one.shapes.end());
        }
        for (std::size_t part = 0; part < parts; part++) {
            for (std::size_t place = 0; spots.at(part) && place < places; place++) {
                const spot& where = spots.at(part)->at(place);
                if (!touches(one, where.x, where.z, where.ground)) {
                    continue;
                }
                std::optional<touch>& there = known->touches.at(part).at(place);
                there = {there ? there->first : frame, frame, there ? there->where : where};
            }
        }
    }
    frame++;
}

std::optional<int> game::contact_counter::way_out(const spot& from, const std::vector<const seen_attack*>& attacks) {
    for (int way = step; way <= longest_way; way += step) {
        for (int direction = 0; direction < directions; direction++) {
            const double angle = 2 * std::numbers::pi * direction / directions;
            const double x = from.x + way * std::cos(angle);
            const double z = from.z + way * std::sin(angle);
            if (std::ranges::none_of(attacks, [&](const seen_attack* one) { return touches(one->attack, x, z, from.ground); })) {
                return way;
            }
        }
    }
    return std::nullopt;
}

game::counted_fight game::contact_counter::finish() const {
    counted_fight out{frame, {}};
    for (std::size_t part = 0; part < parts; part++) {
        for (std::size_t place = 0; place < places; place++) {
            std::vector<const seen_attack*> here;
            for (const seen_attack& one : seen) {
                if (one.touches.at(part).at(place)) {
                    here.push_back(&one);
                }
            }
            const auto touch_of = [&](const seen_attack* one) -> const touch& { return *one->touches.at(part).at(place); };
            std::ranges::stable_sort(here, {}, [&](const seen_attack* one) { return touch_of(one).first; });
            for (std::size_t first = 0; first < here.size(); ) {
                int last = touch_of(here.at(first)).last;
                std::vector<const seen_attack*> together;
                while (first + together.size() < here.size() && touch_of(here.at(first + together.size())).first <= last) {
                    together.push_back(here.at(first + together.size()));
                    last = std::max(last, touch_of(together.back()).last);
                }
                const touch& begin = touch_of(together.front());
                const monster_attack& worst = (*std::ranges::max_element(together, {}, [](const seen_attack* one) { return badness(one->attack.kind); }))->attack;
                out.contacts.push_back({
                    .part = static_cast<int>(part),
                    .place = static_cast<int>(place),
                    .kind = worst.kind,
                    .push = std::ranges::max(together | std::views::transform([](const seen_attack* one) { return one->attack.push; })),
                    .needs_guard_inc = std::ranges::any_of(together, [](const seen_attack* one) { return one->attack.needs_guard_inc; }),
                    .frames = last - begin.first + 1,
                    .away = way_out(begin.where, together)
                });
                first += together.size();
            }
        }
    }
    return out;
}

std::vector<game::attack_contact> game::contacts_of(const std::vector<counted_fight>& fights) {
    const int frames = std::accumulate(fights.begin(), fights.end(), 0, [](const int sum, const counted_fight& one) { return sum + one.frames; });
    // how many reach each place of a part and how long
    constexpr int places = 5;
    std::map<int, std::array<std::pair<int, int>, places>> reached;
    for (const counted_fight& fight : fights) {
        for (const counted_contact& one : fight.contacts) {
            auto& [count, length] = reached[one.part].at(static_cast<std::size_t>(one.place));
            count++;
            length += one.frames;
        }
    }
    std::map<std::tuple<int, int, int, bool, int, std::optional<int>>, int> counts;
    for (const counted_fight& fight : fights) {
        for (const counted_contact& one : fight.contacts) {
            const auto& of_part = reached.at(one.part);
            if (std::ranges::min_element(of_part) - of_part.begin() == one.place) {
                counts[{one.part, one.kind, one.push, one.needs_guard_inc, one.frames, one.away}]++;
            }
        }
    }
    std::vector<attack_contact> out;
    for (const auto& [key, count] : counts) {
        const auto& [part, kind, push, needs_guard_inc, length, away] = key;
        out.push_back({part, kind, push, needs_guard_inc, length, away, count * five_minutes / frames});
    }
    return out;
}
