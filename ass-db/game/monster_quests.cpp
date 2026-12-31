#include "monster_quests.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>

#include "monster_state_reader.h"

namespace {
    // the strength: a table for every class of monsters, in it one for every stage, in it rows of health, attack, damage and health of the parts
    constexpr std::uint32_t strength_tables = 0x09BC30F0;
    constexpr std::uint32_t row_length = 16;
    constexpr std::uint32_t health_at = 0;
    constexpr std::uint32_t attack_at = 4;
    constexpr std::uint32_t damage_at = 8;
    constexpr std::uint32_t part_health_at = 12;

    constexpr std::uint32_t monster_class = 0x09BB3D6F;
    constexpr std::uint32_t kind_record = 0x1D0;

    constexpr int ranks = 3;

    std::uint32_t strength_of(const game::loaded_module& task, const int stage, const int row, const int kind) {
        const auto of_class = static_cast<std::uint32_t>(task.u8(monster_class + kind_record * static_cast<std::uint32_t>(kind)));
        const std::uint32_t stages = task.u32(strength_tables + 4 * of_class);
        return task.u32(stages + 4 * static_cast<std::uint32_t>(stage)) + row_length * static_cast<std::uint32_t>(row);
    }

    double health_at_row(const game::loaded_module& task, const std::uint32_t row, const int kind) {
        return task.f32(row + health_at) * static_cast<float>(game::health_of(task, kind));
    }

    double median(std::vector<double> values) {
        std::ranges::sort(values);
        return values.at((values.size() - 1) / 2);
    }
}

std::vector<game::monster_place> game::places_of(const std::vector<quest_content>& quests, const int kind) {
    std::map<std::pair<int, int>, std::pair<int, std::string>> found;
    for (const quest_content& quest : quests) {
        if (quest.rank == no_rank) {
            continue;
        }
        for (const placed_monster& one : quest.monsters) {
            if (one.kind == kind) {
                auto& [count, record] = found[{quest.map, one.area}];
                record = count++ == 0 ? one.record : record;
            }
        }
    }
    std::vector<std::pair<int, monster_place>> order;
    for (const auto& [place, seen] : found) {
        order.emplace_back(seen.first, monster_place{place.first, place.second, seen.second});
    }
    std::ranges::stable_sort(order, std::ranges::greater{}, &std::pair<int, monster_place>::first);
    std::vector<monster_place> out;
    for (std::size_t number = 0; number < std::min(order.size(), most_places); number++) {
        out.push_back(std::move(order.at(number).second));
    }
    return out;
}

int game::health_in(const loaded_module& task, const int stage, const int row, const int kind) {
    return static_cast<int>(health_at_row(task, strength_of(task, stage, row, kind), kind));
}

std::vector<game::monster_rank> game::ranks_of(const loaded_module& task, const std::vector<quest_content>& quests, const int kind) {
    std::vector<monster_rank> out;
    for (int rank = 1; rank <= ranks; rank++) {
        std::vector<double> healths;
        std::vector<double> attacks;
        std::vector<double> damages;
        std::vector<double> part_healths;
        std::vector<double> frames;
        std::size_t hard = 0;
        for (const quest_content& quest : quests) {
            if (quest.rank != rank) {
                continue;
            }
            for (const placed_monster& one : quest.monsters) {
                if (one.kind != kind) {
                    continue;
                }
                const std::uint32_t row = strength_of(task, quest.stage, one.row, kind);
                healths.push_back(health_at_row(task, row, kind));
                attacks.push_back(task.f32(row + attack_at));
                damages.push_back(task.f32(row + damage_at));
                part_healths.push_back(task.f32(row + part_health_at) / damages.back());
                frames.push_back(quest.frames);
                hard += quest.hard ? 1 : 0;
            }
        }
        if (!damages.empty()) {
            out.push_back({rank, median(damages), median(part_healths), static_cast<int>(median(healths)), static_cast<int>(median(frames)), 2 * hard >= damages.size(), median(attacks)});
        }
    }
    return out;
}
