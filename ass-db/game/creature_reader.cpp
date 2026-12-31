#include "creature_reader.h"

#include <algorithm>
#include <format>
#include <set>
#include <stdexcept>
#include <utility>

#include "break_reader.h"
#include "monster_quests.h"
#include "monster_reader.h"
#include "monster_state_reader.h"

namespace {
    // The second kind the game calls Rajang. It fights like the first, so the fights leave it out, but gives other materials. Only this quest of the guild has it.
    constexpr int other_rajang = 89;
    constexpr const char* other_rajang_name = "Rajang (Child of Destruction)";

    constexpr int rock = 29;

    game::creature creature_of(const game::loaded_module& eboot, const game::loaded_module& task, const game::subfile_reader& subfile, const int kind, std::string name, const bool large, const int icon, std::string type) {
        std::set<int> numbers;
        const std::vector<game::sphere_record> spheres = game::read_sphere_records(task, game::read_monster_files(subfile, kind), kind);
        for (const game::sphere_record& sphere : spheres) {
            numbers.insert(sphere.part);
        }
        std::vector<game::creature_part> parts;
        for (const int number : numbers) {
            parts.push_back({number, game::part_of(task, kind, number)});
        }
        return {kind, std::move(name), large, icon, std::move(type), std::move(parts), game::poison_of(task, kind), game::statuses_of(task, kind), large ? game::read_breaks(eboot, task, spheres, kind) : std::vector<game::creature_break>()};
    }
}

std::vector<game::creature> game::read_creatures(const loaded_module& eboot, const loaded_module& task, const subfile_reader& subfile, const std::vector<std::string>& texts, const std::vector<std::string>& names, const std::vector<monster>& monsters) {
    const auto type = [&](const int kind) { return type_of(eboot, texts, names, kind); };
    std::vector<creature> out;
    for (const monster& one : monsters) {
        out.push_back(creature_of(eboot, task, subfile, one.kind, one.name, true, one.icon, type(one.kind)));
        out.back().fighter = one.kind;
    }
    const auto first = std::ranges::find(monsters, names.at(other_rajang), &monster::name);
    if (first == monsters.end()) {
        throw std::runtime_error("The second Rajang has no first one");
    }
    out.push_back(creature_of(eboot, task, subfile, other_rajang, other_rajang_name, true, first->icon, type(other_rajang)));
    out.back().fighter = first->kind;
    for (const auto& [kind, icon] : small_monster_icons(eboot)) {
        out.push_back(creature_of(eboot, task, subfile, kind, names.at(static_cast<std::size_t>(kind)), false, icon, type(kind)));
    }
    return out;
}

void game::settle_creatures(const loaded_module& task, const std::vector<map_sheet>& maps, const std::vector<creature>& known, quest& one) {
    std::erase_if(one.creatures, [](const quest_creature& creature) { return creature.kind == rock; });
    const auto map = std::ranges::find(maps, one.map, &map_sheet::number);
    if (map == maps.end()) {
        throw std::runtime_error(std::format("Quest {} is on the unknown map {}", one.id, one.map));
    }
    for (quest_creature& creature : one.creatures) {
        if (!std::ranges::contains(known, creature.kind, &game::creature::kind)) {
            throw std::runtime_error(std::format("Quest {} has the unknown monster {}", one.id, creature.kind));
        }
        const auto room = std::ranges::find(map->areas, creature.room, &map_area::room);
        if (room == map->areas.end()) {
            throw std::runtime_error(std::format("Quest {} puts monster {} into room {}, which its map does not have", one.id, creature.kind, creature.room));
        }
        creature.area = static_cast<int>(room - map->areas.begin());
        creature.health = health_in(task, one.stage, creature.row, creature.kind);
    }
}
