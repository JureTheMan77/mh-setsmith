#include "skeleton_reader.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <stdexcept>

#include "../util/bytes.h"

namespace {
    constexpr std::uint32_t bones_mark = 0xC0000000;
    constexpr std::uint32_t most_files = 20;
    constexpr std::uint32_t most_bones = 400;
    constexpr std::uint32_t bone_mark = 0x40000001; // the first record is no bone
    constexpr std::uint32_t bone_record = 268;
    constexpr std::uint32_t longest_record = 1000;

    // a package begins with how many files it holds, then the offset and the size of each
    std::size_t bones_in(const std::string& package) {
        const std::uint32_t files = bytes::u32(package, 0);
        for (std::uint32_t file = 0; file < files && files < most_files; file++) {
            const std::uint32_t offset = bytes::u32(package, 4 + 8 * static_cast<std::size_t>(file));
            if (bytes::fits(package, offset, 12) && bytes::u32(package, offset) == bones_mark) {
                return offset;
            }
        }
        throw std::runtime_error("A model holds no bones");
    }

    game::point point_at(const std::string& package, const std::size_t offset) {
        const auto real = [&](const std::size_t place) { return static_cast<double>(std::bit_cast<float>(bytes::u32(package, offset + 4 * place))); };
        return {real(0), real(1), real(2)};
    }

    game::point turned(const std::array<game::point, 3>& turn, const game::point& one) {
        game::point out{};
        for (std::size_t row = 0; row < out.size(); row++) {
            out.at(row) = turn.at(row).at(0) * one.at(0) + turn.at(row).at(1) * one.at(1) + turn.at(row).at(2) * one.at(2);
        }
        return out;
    }

    std::array<game::point, 3> product(const std::array<game::point, 3>& left, const std::array<game::point, 3>& right) {
        std::array<game::point, 3> out{};
        for (std::size_t column = 0; column < out.size(); column++) {
            const game::point of_column = turned(left, {right.at(0).at(column), right.at(1).at(column), right.at(2).at(column)});
            for (std::size_t row = 0; row < out.size(); row++) {
                out.at(row).at(column) = of_column.at(row);
            }
        }
        return out;
    }

    // around x first, then y and z
    std::array<game::point, 3> turn_by(const game::point& angles) {
        const auto [cx, cy, cz] = std::array{std::cos(angles.at(0)), std::cos(angles.at(1)), std::cos(angles.at(2))};
        const auto [sx, sy, sz] = std::array{std::sin(angles.at(0)), std::sin(angles.at(1)), std::sin(angles.at(2))};
        const std::array<game::point, 3> x = {game::point{1, 0, 0}, {0, cx, -sx}, {0, sx, cx}};
        const std::array<game::point, 3> y = {game::point{cy, 0, sy}, {0, 1, 0}, {-sy, 0, cy}};
        const std::array<game::point, 3> z = {game::point{cz, -sz, 0}, {sz, cz, 0}, {0, 0, 1}};
        return product(z, product(y, x));
    }
}

game::point game::bone_place::apply(const point& inside) const {
    const point moved = turned(turn, inside);
    return {origin.at(0) + moved.at(0), origin.at(1) + moved.at(1), origin.at(2) + moved.at(2)};
}

game::bone_place game::bone_place::around(const bone_place& inside) const {
    return {product(turn, inside.turn), apply(inside.origin)};
}

game::bone_place game::place_of(const point& angles, const point& origin) {
    return {turn_by(angles), origin};
}

std::vector<game::bone> game::read_bones(const std::string& package) {
    std::size_t at = bones_in(package);
    const std::uint32_t count = bytes::u32(package, at + 4);
    if (count < 1 || count > most_bones) {
        throw std::runtime_error(std::format("A model has {} bones", count));
    }
    at += 12;
    std::vector<bone> out;
    for (std::uint32_t number = 0; number < count; number++, at += bytes::u32(package, at + 8)) {
        const bool is_bone = bytes::u32(package, at) == bone_mark;
        if (const std::uint32_t size = bytes::u32(package, at + 8); size == 0 || size > longest_record || (is_bone && size != bone_record)) {
            throw std::runtime_error(std::format("The bone {} of a model is not one the game has", number));
        }
        // the scale before the angles is 1 in every model
        if (is_bone) {
            out.push_back({static_cast<int>(bytes::u32(package, at + 12)), static_cast<int>(bytes::u32(package, at + 16)), point_at(package, at + 44), point_at(package, at + 60)});
        }
    }
    return out;
}

std::map<int, game::bone_place> game::read_skeleton(const std::string& package) {
    std::map<int, bone> bones;
    for (const bone& one : read_bones(package)) {
        bones.emplace(one.id, one);
    }
    std::map<int, bone_place> out;
    const std::function<const bone_place&(int, std::size_t)> place = [&](const int id, const std::size_t depth) -> const bone_place& {
        const auto done = out.find(id);
        if (done != out.end()) {
            return done->second;
        }
        const auto found = bones.find(id);
        if (found == bones.end() || depth > bones.size()) {
            throw std::runtime_error(std::format("The bone {} of a model hangs on nothing", id));
        }
        const bone_place own = place_of(found->second.angles, found->second.origin);
        return out.emplace(id, found->second.parent < 0 ? own : place(found->second.parent, depth + 1).around(own)).first->second;
    };
    for (const auto& [id, one] : bones) {
        (void) place(id, 0);
    }
    return out;
}
