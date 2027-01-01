#include "script_watch.h"

#include <algorithm>
#include <format>
#include <functional>
#include <iterator>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "route_chances.h"

namespace {
    constexpr std::uint32_t most_steps = 20'000'000;

    // the functions for the commands of a program
    constexpr std::uint32_t draw_branch = 0x09AB3CB0;
    constexpr std::uint32_t pick_path = 0x09AB8990;
    constexpr std::uint32_t go_to_room = 0x09AB6F60;
    constexpr std::uint32_t follow_order = 0x09AB4018;
    constexpr std::uint32_t call_part = 0x09AB5CC8;
    constexpr std::uint32_t call_inner_part = 0x09AB5D08;
    constexpr std::uint32_t call_way = 0x09AB8948;
    constexpr std::uint32_t go_on_path = 0x09AB89E8;
    constexpr std::uint32_t draw_stop_of_path = 0x09AB8C78; // only go_on_path calls it

    // from one command to the next, and to the next one with the given number of the same kind
    constexpr std::uint32_t next_command = 0x09AB2A28;
    constexpr std::uint32_t next_branch = 0x09AB28F8;

    constexpr std::uint32_t draw_command = 0x80;
    constexpr std::uint8_t last_command = 0xFF; // also the number of the end of a draw
    constexpr int most_commands = 2000;
    constexpr int most_calls = 8; // the programs have three levels

    // fields of the monster
    constexpr std::uint32_t chance = 0x322; // new in every frame
    constexpr std::uint32_t program = 0x4C8;
    constexpr std::uint32_t path_number = 0x538;
    constexpr std::uint32_t path_length = 0x53A;
    constexpr std::uint32_t path_position = 0x53B;
    constexpr std::uint8_t no_path = 0xFF;

    constexpr std::uint32_t paths_of_program = 0x14;

    // the draw of a stop: its count, then its branches with their cases and rooms
    constexpr std::uint32_t count_of_stop = 4;
    constexpr std::uint32_t branches_of_stop = 6;
    constexpr std::uint32_t length_of_branch = 8;
    constexpr std::uint32_t cases_of_branch = 4;
    constexpr std::uint32_t room_of_branch = 6;

    constexpr std::uint8_t into_a_room = 3; // of the orders
}

game::script_watch::script_watch(allegrex::machine& machine, std::function<int()> area) : machine(machine), area(std::move(area)) {
    using runner = std::function<std::uint32_t()>;
    watch(draw_branch, [this](const std::uint32_t monster, const std::uint32_t at, const runner& run) {
        if (this->machine.read<std::uint8_t>(at) != 0) {
            (void)run(); // the end of a branch
            return;
        }
        const draw& here = draw_at(monster, at);
        const std::uint32_t to = run_draw(monster, at, here.cases, run);
        const auto branch = std::ranges::find(here.starts, to);
        taken[at] = static_cast<std::size_t>(branch - here.starts.begin());
    });
    watch(pick_path, [this](const std::uint32_t monster, const std::uint32_t at, const runner& run) {
        // it stays on a path to its end
        if (this->machine.read<std::uint8_t>(monster + path_length) == no_path) {
            leave(at);
            picked = last;
        }
        (void)run();
    });
    watch(go_on_path, [this](std::uint32_t, std::uint32_t, const runner& run) { follow_path(run); });
    watch(draw_stop_of_path, [this](const std::uint32_t monster, const std::uint32_t at, const runner& run) { draw_stop(monster, at, run); });
    watch(go_to_room, [this](std::uint32_t, const std::uint32_t at, const runner& run) {
        if (this->machine.read<std::uint8_t>(at) == 0) {
            leave(at);
        }
        (void)run();
    });
    watch(follow_order, [this](std::uint32_t, const std::uint32_t at, const runner& run) {
        if (this->machine.read<std::uint8_t>(at) == into_a_room) {
            leave(at);
        }
        (void)run();
    });
    for (const std::uint32_t function : {call_part, call_inner_part, call_way}) {
        watch(function, [this](const std::uint32_t monster, const std::uint32_t at, const runner& run) {
            if (const std::uint32_t start = run(); start != 0) {
                called_from[{start, end_of(monster, start)}] = at;
            }
        });
    }
}

void game::script_watch::watch(const std::uint32_t function, const std::function<void(std::uint32_t, std::uint32_t, const std::function<std::uint32_t()>&)>& work) {
    machine.hook(function, [function, work](allegrex::machine& game) {
        const std::uint32_t monster = game.reg(4);
        const std::uint32_t at = game.reg(5);
        std::uint32_t out = 0;
        work(monster, at, [&] {
            game.set_hook(function, false);
            out = game.call(function, {monster, at}, most_steps);
            game.set_hook(function, true);
            return out;
        });
        game.reg(2) = out;
    });
}

const game::script_watch::draw& game::script_watch::draw_at(const std::uint32_t monster, const std::uint32_t at) {
    const auto [found, added] = draws.try_emplace(at);
    draw& out = found->second;
    if (!added) {
        return out;
    }
    // the count, then before every branch its number and its cases
    const int count = machine.read<std::uint8_t>(at + 1);
    std::uint32_t place = at + 2;
    int left = cases_of_draw;
    for (int number = 0; number <= count; number++) {
        place = machine.call(next_branch, {monster, place, draw_command, last_command}, most_steps);
        if (machine.read<std::uint8_t>(place + 1) == last_command) {
            break;
        }
        const int cases = std::min<int>(left, machine.read<std::uint8_t>(place + 2));
        left -= cases;
        out.cases.push_back(cases);
        place += 3;
        out.starts.push_back(place);
    }
    if (out.cases.empty()) {
        throw std::runtime_error(std::format("The draw at {:#x} has no branches", at));
    }
    // the last one takes what is left
    out.cases.back() += left;
    out.starts.push_back(place);
    return out;
}

std::uint32_t game::script_watch::run_draw(const std::uint32_t monster, const std::uint32_t place, const std::vector<int>& cases, const std::function<std::uint32_t()>& run) {
    const auto own = machine.read<std::uint16_t>(monster + chance);
    if (turned != nullptr && turned->decides(place)) {
        const std::size_t wanted = turned->rarest(area(), place, cases);
        machine.write<std::uint16_t>(monster + chance, static_cast<std::uint16_t>(std::ranges::fold_left(cases.begin(), cases.begin() + static_cast<std::ptrdiff_t>(wanted), 0, std::plus())));
    }
    const std::uint32_t to = run();
    machine.write<std::uint16_t>(monster + chance, own);
    return to;
}

std::uint32_t game::script_watch::stop_of_path(const std::uint32_t monster) const {
    const auto paths = machine.read<std::uint32_t>(machine.read<std::uint32_t>(monster + program) + paths_of_program);
    const auto path = machine.read<std::uint32_t>(paths + 4U * machine.read<std::uint8_t>(monster + path_number));
    return path + 2U * machine.read<std::uint8_t>(monster + path_position);
}

void game::script_watch::draw_stop(const std::uint32_t monster, const std::uint32_t at, const std::function<std::uint32_t()>& run) {
    way_draw out{.place = stop_of_path(monster), .cases = {}, .taken = 0};
    int left = cases_of_draw;
    for (int number = 0; number < machine.read<std::uint16_t>(at + count_of_stop); number++) {
        const int cases = std::min<int>(left, machine.read<std::uint8_t>(at + branches_of_stop + static_cast<std::uint32_t>(number) * length_of_branch + cases_of_branch));
        left -= cases;
        out.cases.push_back(cases);
    }
    if (left != 0) {
        throw std::runtime_error(std::format("The draw of a stop at {:#x} leaves {} cases without a room", at, left));
    }
    const std::uint32_t to = run_draw(monster, out.place, out.cases, run);
    out.taken = (to - at - branches_of_stop - room_of_branch) / length_of_branch;
    stops.push_back(std::move(out));
}

void game::script_watch::follow_path(const std::function<std::uint32_t()>& run) {
    const int here = area();
    if (picked && picked->area != here) {
        picked.reset();
    }
    stops.clear();
    (void)run();
    if (!stops.empty()) {
        last = picked.value_or(way_choice{.area = here, .command = stops.front().place});
        std::ranges::move(stops, std::back_inserter(last->draws));
    }
}

std::uint32_t game::script_watch::end_of(const std::uint32_t monster, const std::uint32_t start) {
    const auto [found, added] = ends.try_emplace(start, start);
    for (int command = 0; added && command < most_commands && machine.read<std::uint8_t>(found->second) != last_command; command++) {
        found->second = machine.call(next_command, {monster, found->second}, most_steps);
    }
    return found->second;
}

void game::script_watch::leave(const std::uint32_t at) {
    way_choice out{.area = area(), .command = at};
    std::uint32_t place = at;
    for (int call = 0; call < most_calls; call++) {
        // the inner draws begin later
        for (const auto& [start, branch] : taken | std::views::reverse) {
            const draw& one = draws.at(start);
            if (branch + 1 < one.starts.size() && place >= one.starts[branch] && place < one.starts[branch + 1]) {
                out.draws.push_back({.place = start, .cases = one.cases, .taken = branch});
            }
        }
        const std::uint32_t* from = nullptr;
        for (const auto& [called, caller] : called_from) {
            if (place >= called.from && place <= called.to) {
                from = &caller;
            }
        }
        if (from == nullptr) {
            break;
        }
        place = *from;
    }
    std::ranges::reverse(out.draws);
    last = std::move(out);
}

void game::script_watch::turn(const route_chances& to) {
    turned = &to;
}

std::optional<game::way_choice> game::script_watch::take() {
    return std::exchange(last, std::nullopt);
}
