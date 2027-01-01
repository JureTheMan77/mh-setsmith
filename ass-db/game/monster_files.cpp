#include "monster_files.h"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace {
    constexpr std::uint32_t body_table = 0x09BB3C70;
    constexpr std::uint32_t kind_record = 0x1D0;
    constexpr std::uint32_t families = 0x08998FF0; // a list for each kind
    constexpr std::uint32_t sphere_length = 40;
    constexpr std::uint32_t overlay_address = 0x09D15100;
    constexpr std::size_t first_overlay = 6042;
    constexpr std::size_t first_model = 6058; // by kind
    constexpr int end_of_list = -1;
    constexpr int with_cut_tail = 0x7D; // only then the game skips the next ones
    constexpr int most_spheres = 80;
    constexpr int parts = 7;
    constexpr int healths = 8;

    // the kinds with an overlay of their own, in the order of the files, and the ones that share it
    const std::vector<std::pair<int, std::vector<int>>> overlays = {
        {1, {1, 11, 37, 41, 42, 49}}, {2, {2, 36, 71}}, {7, {7, 50}}, {14, {14, 26, 43, 44}}, {15, {15, 45}}, {17, {17, 22, 47}}, {20, {20, 6, 38, 39}}, {21, {21, 46}}, {33, {33}},
        {40, {40, 78}}, {54, {54, 60, 64, 65}}, {55, {55}}, {58, {58}}, {59, {59}}, {75, {75, 76, 81, 88}}, {82, {82}}, {83, {83}}};

    // the game passes a shot by the spheres with these flags
    bool can_be_hit(const game::loaded_module& module, const std::uint32_t at) {
        return (module.u8(at + 8) & 0x4) == 0 && (module.u8(at + 9) & 0xE) == 0 && (module.u8(at + 10) & 0xA) == 0 && (module.u8(at + 11) & 0x1) == 0;
    }
}

game::monster_files game::read_monster_files(const subfile_reader& files, const int kind) {
    return {read_monster_overlay(files, kind), files(first_model + static_cast<std::size_t>(kind))};
}

std::optional<game::loaded_module> game::read_monster_overlay(const subfile_reader& files, const int kind) {
    const auto own = std::ranges::find_if(overlays, [kind](const auto& overlay) { return std::ranges::contains(overlay.second, kind); });
    if (own == overlays.end()) {
        return std::nullopt;
    }
    return loaded_module::overlay(files(first_overlay + static_cast<std::size_t>(own - overlays.begin())), std::format("em{:02}.ovl", own->first), overlay_address);
}

int game::family_of(const loaded_module& eboot, const int kind) {
    return eboot.u8(eboot.u32(families + 4 * static_cast<std::uint32_t>(kind)));
}

std::vector<game::sphere_record> game::read_sphere_records(const loaded_module& task, const monster_files& files, const int kind) {
    const loaded_module& module = sphere_module(task, files);
    std::vector<sphere_record> out;
    std::uint32_t at = task.u32(body_table + kind_record * static_cast<std::uint32_t>(kind));
    for (int number = 0; module.s16(at) != end_of_list; number++, at += sphere_length) {
        if (number == most_spheres) {
            throw std::runtime_error(std::format("The list of spheres of monster {} has no end", kind));
        }
        if (module.s16(at) == with_cut_tail || !can_be_hit(module, at)) {
            continue;
        }
        const int part = module.s16(at + 4);
        const int counted = module.s16(at + 6);
        if (part < 0 || part >= parts || counted < 0 || counted >= healths) {
            throw std::runtime_error(std::format("The sphere {} of monster {} is not one the game has", number, kind));
        }
        out.push_back({at, part, counted});
    }
    if (out.empty()) {
        throw std::runtime_error(std::format("Nothing hits monster {}", kind));
    }
    return out;
}

const game::loaded_module& game::sphere_module(const loaded_module& task, const monster_files& files) {
    return files.overlay ? *files.overlay : task;
}
