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

std::optional<game::part_place> game::spot_beside(const body_places& body, const int part, const double distance) {
    const std::optional<part_place>& there = body.parts.at(static_cast<std::size_t>(part));
    if (!there) {
        return std::nullopt;
    }
    double x = there->x - body.x;
    double z = there->z - body.z;
    if (std::hypot(x, z) < no_side) {
        x = body.hunter_x - body.x;
        z = body.hunter_z - body.z;
    }
    const double angle = std::atan2(z, x);
    const double apart = there->radius + distance;
    return part_place{there->x + apart * std::cos(angle), there->z + apart * std::sin(angle), 0};
}

void game::contact_counter::add(const std::vector<monster_attack>& now, const hunter_spot& hunter) {
    for (const monster_attack& one : now) {
        auto known = std::ranges::find(seen, one.number, [](const seen_attack& other) { return other.attack.number; });
        if (known == seen.end()) {
            known = seen.insert(seen.end(), {one});
        }
        else {
            known->attack.shapes.insert(known->attack.shapes.end(), one.shapes.begin(), one.shapes.end());
        }
        if (touches(one, hunter.x, hunter.z, hunter.ground)) {
            std::optional<touch>& there = known->touched;
            if (!there) {
                there = {frame, frame, hunter, one.kind, one.push, one.needs_guard_inc, one.might};
            }
            there->last = frame;
            there->kind = std::max(there->kind, one.kind, [](const int left, const int right) { return badness(left) < badness(right); });
            there->push = std::max(there->push, one.push);
            there->needs_guard_inc |= one.needs_guard_inc;
            there->might = std::max(there->might, one.might);
        }
    }
    frame++;
}

std::optional<int> game::contact_counter::way_out(const hunter_spot& from, const std::vector<const seen_attack*>& attacks) {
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
    std::vector<const seen_attack*> here;
    for (const seen_attack& one : seen) {
        if (one.touched) {
            here.push_back(&one);
        }
    }
    std::ranges::stable_sort(here, {}, [](const seen_attack* one) { return one->touched->first; });
    for (std::size_t first = 0; first < here.size(); ) {
        const touch& begin = *here.at(first)->touched;
        int last = begin.last;
        std::vector<const seen_attack*> together;
        while (first + together.size() < here.size() && here.at(first + together.size())->touched->first <= last) {
            together.push_back(here.at(first + together.size()));
            last = std::max(last, together.back()->touched->last);
        }
        const touch& worst = *(*std::ranges::max_element(together, {}, [](const seen_attack* one) { return badness(one->touched->kind); }))->touched;
        out.contacts.push_back({
            .kind = worst.kind,
            .push = std::ranges::max(together | std::views::transform([](const seen_attack* one) { return one->touched->push; })),
            .needs_guard_inc = std::ranges::any_of(together, [](const seen_attack* one) { return one->touched->needs_guard_inc; }),
            .frames = last - begin.first + 1,
            .away = way_out(begin.where, together),
            .might = std::ranges::max(together | std::views::transform([](const seen_attack* one) { return one->touched->might; }))
        });
        first += together.size();
    }
    return out;
}

std::vector<game::attack_contact> game::contacts_of(const int part, const std::vector<counted_fight>& fights) {
    const int frames = std::accumulate(fights.begin(), fights.end(), 0, [](const int sum, const counted_fight& one) { return sum + one.frames; });
    std::map<std::tuple<int, int, bool, int, std::optional<int>>, std::vector<int>> mights;
    for (const counted_fight& fight : fights) {
        for (const counted_contact& one : fight.contacts) {
            mights[{one.kind, one.push, one.needs_guard_inc, one.frames, one.away}].push_back(one.might);
        }
    }
    std::vector<attack_contact> out;
    for (const auto& [key, equal] : mights) {
        const auto& [kind, push, needs_guard_inc, length, away] = key;
        const auto count = static_cast<double>(equal.size());
        out.push_back({part, kind, push, needs_guard_inc, length, away, count * five_minutes / frames, std::accumulate(equal.begin(), equal.end(), 0.0) / count});
    }
    return out;
}
