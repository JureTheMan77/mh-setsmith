#include "monster_reader.h"

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

#include "icon_sheet.h"
#include "monster_state_reader.h"

namespace {
    constexpr int kinds = 90;
    constexpr std::size_t plain_names = 103; // in the text section
    constexpr std::size_t own_names = 193;
    constexpr std::size_t types = 94;
    constexpr int type_count = 9;
    constexpr std::array unnamed = {18, 29, 32, 72}; // not in the second list

    constexpr std::array large = {1, 2, 6, 7, 8, 11, 14, 15, 17, 20, 21, 22, 26, 27, 28, 31, 33, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52,
                                  53, 54, 55, 58, 59, 60, 64, 65, 67, 68, 71, 72, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89};

    // the game calls them the same as the first of their kind, the quests tell them apart: the red dragon, the ancestral one, the brown one, the one with a torn ear is seen
    const std::map<int, std::string> variants = {{36, "Crimson "}, {40, "One-Eared "}, {60, "Rusted "}, {71, "White "}};

    constexpr std::uint32_t parts_table = 0x09BB3D2C;
    constexpr std::uint32_t poison_table = 0x09BB3D58;
    constexpr std::uint32_t kind_record = 0x1D0;
    constexpr int part_count = 7;
    constexpr std::uint32_t part_record = 10;

    // the monster list of the game: x and y of the picture, the kind and the type, small monsters too, no subspecies
    constexpr std::uint32_t list_table = 0x0892E2E0;
    constexpr std::uint32_t list_record = 14;
    constexpr std::uint32_t list_length = 62;

    std::string last_word(const std::string& name) {
        return name.substr(name.find_last_of(" .") + 1);
    }

    // the game fills the parts it does not use with 100 for every weapon
    bool is_unused(const game::monster_part& part) {
        if (part.cut != 100 || part.impact != 100 || part.shot != 100) {
            return false;
        }
        const std::array elements = {part.fire, part.water, part.ice, part.thunder, part.dragon};
        return std::ranges::all_of(elements, [](const int one) { return one == 100; }) || elements == std::array{0, 0, 100, 0, 0};
    }

    std::vector<game::monster_part> parts_of(const game::loaded_module& task, const int kind) {
        std::vector<game::monster_part> out;
        for (int number = 0; number < part_count; number++) {
            const game::monster_part part = game::part_of(task, kind, number);
            if (!is_unused(part)) {
                out.push_back(part);
            }
        }
        if (out.empty()) {
            throw std::runtime_error(std::format("Monster {} has no part", kind));
        }
        return out;
    }

    std::map<int, int> icons_of_list(const game::loaded_module& eboot) {
        std::map<int, int> out;
        for (std::uint32_t number = 0; number < list_length; number++) {
            const std::uint32_t at = list_table + number * list_record;
            const int x = eboot.u8(at + 1);
            const int y = eboot.u8(at + 2);
            if (static_cast<std::uint32_t>(eboot.u8(at)) != number || x % game::monster_icon_size != 0 || y % game::monster_icon_size != 0) {
                throw std::runtime_error(std::format("Entry {} of the monster list is not one the game has", number));
            }
            out.emplace(eboot.u8(at + 3), y / game::monster_icon_size * game::monster_icons_in_row + x / game::monster_icon_size);
        }
        return out;
    }

    // the first type is the one before the names
    std::map<int, int> types_of_list(const game::loaded_module& eboot) {
        std::map<int, int> out;
        for (std::uint32_t number = 0; number < list_length; number++) {
            const std::uint32_t at = list_table + number * list_record;
            const int type = eboot.u16(at + 12);
            if (type < 1 || type > type_count) {
                throw std::runtime_error(std::format("Entry {} of the monster list has the type {}", number, type));
            }
            out.emplace(eboot.u8(at + 3), type);
        }
        return out;
    }

    // a subspecies has what the listed monsters called the same have
    int of_species(const int kind, const std::vector<std::string>& names, const std::map<int, int>& listed) {
        if (const auto own = listed.find(kind); own != listed.end()) {
            return own->second;
        }
        const std::string species = last_word(names.at(static_cast<std::size_t>(kind)));
        std::set<int> found;
        for (const auto& [other, value] : listed) {
            if (last_word(names.at(static_cast<std::size_t>(other))) == species) {
                found.insert(value);
            }
        }
        if (found.size() != 1) {
            throw std::runtime_error(std::format("The monster list has {} pictures or types for {}", found.size(), names.at(static_cast<std::size_t>(kind))));
        }
        return *found.begin();
    }
}

game::monster_part game::part_of(const loaded_module& task, const int kind, const int number) {
    const std::uint32_t table = task.u32(task.u32(parts_table + static_cast<std::uint32_t>(kind) * kind_record));
    const std::uint32_t at = table + static_cast<std::uint32_t>(number) * part_record;
    const auto percent = [&](const std::uint32_t field) {
        const int value = task.u8(at + field);
        if (value > 200) {
            throw std::runtime_error(std::format("Part {} of monster {} lets {} percent through, which the game does not have", number, kind, value));
        }
        return value;
    };
    return {percent(1), percent(2), percent(3), percent(4), percent(5), percent(6), percent(7), percent(8), percent(9)};
}

game::monster_poison game::poison_of(const loaded_module& task, const int kind) {
    const auto field = [&](const std::uint32_t number) { return task.s16(poison_table + static_cast<std::uint32_t>(kind) * kind_record + 2 * number); };
    const monster_poison out = {field(0), field(1), field(2), field(3), field(4), field(5), field(6)};
    if ((out.threshold < 1 && out.threshold != -1) || out.drain_frames < 1 || out.drain < 0 || out.tick_damage < 0 || out.length < 0 || out.tick_frames < 1 || out.growth < 0) {
        throw std::runtime_error(std::format("Monster {} has poison values the game does not have", kind));
    }
    return out;
}

std::map<int, int> game::small_monster_icons(const loaded_module& eboot) {
    std::map<int, int> out = icons_of_list(eboot);
    std::erase_if(out, [](const auto& listed) { return std::ranges::contains(large, listed.first); });
    return out;
}

std::string game::type_of(const loaded_module& eboot, const std::vector<std::string>& texts, const std::vector<std::string>& names, const int kind) {
    return texts.at(types + static_cast<std::size_t>(of_species(kind, names, types_of_list(eboot))) - 1);
}

std::vector<std::string> game::monster_names(const std::vector<std::string>& texts) {
    if (texts.size() < own_names + kinds - unnamed.size()) {
        throw std::runtime_error("The text archive does not list every monster");
    }
    std::vector<std::string> out;
    std::size_t own = own_names;
    for (int kind = 0; kind < kinds; kind++) {
        const std::string& plain = texts.at(plain_names + static_cast<std::size_t>(kind));
        if (std::ranges::contains(unnamed, kind)) {
            out.push_back(plain);
            continue;
        }
        const std::string& name = texts.at(own++);
        if (last_word(name) != last_word(plain)) {
            throw std::runtime_error(std::format("The monster {} is called {} in the second list", plain, name));
        }
        out.push_back(name);
    }
    return out;
}

std::vector<game::monster> game::read_monsters(const loaded_module& eboot, const loaded_module& task, const std::vector<std::string>& names) {
    const std::map<int, int> listed = icons_of_list(eboot);
    std::vector<monster> out;
    for (const int kind : large) {
        const auto variant = variants.find(kind);
        monster one = {kind, (variant == variants.end() ? "" : variant->second) + names.at(static_cast<std::size_t>(kind)), parts_of(task, kind), poison_of(task, kind),
                       of_species(kind, names, listed)};
        const bool known = std::ranges::any_of(out, [&](const monster& other) { return other.name == one.name && other.parts == one.parts && other.poison == one.poison; });
        if (!known) {
            one.statuses = statuses_of(task, kind);
            one.rage = rage_of(task, kind);
            out.push_back(std::move(one));
        }
    }
    std::set<std::string> seen;
    for (const monster& one : out) {
        if (!seen.insert(one.name).second) {
            throw std::runtime_error(std::format("Two different monsters are called {}", one.name));
        }
    }
    return out;
}
