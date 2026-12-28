#include "move_book.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace user_data {
    using data_structures::weapon_class;

    move_book::move_book(std::map<std::string, double, std::less<>> values, std::map<weapon_class, class_factor> factors, std::map<weapon_class, std::vector<weapon_move>> moves,
                         std::vector<song> songs, shot_book shots)
        : values(std::move(values)), factors(std::move(factors)), moves(std::move(moves)), songs(std::move(songs)), shots(std::move(shots)) {
    }

    double move_book::get(const std::string_view name) const {
        const auto found = values.find(name);
        if (found == values.end()) {
            throw std::out_of_range(std::format("The game data has no value {}", name));
        }
        return found->second;
    }

    double move_book::get(const std::string_view name, const int number) const {
        // std::format takes longer than all the rest of a fight
        std::array<char, 64> full{};
        if (name.size() + std::numeric_limits<int>::digits10 + 3 > full.size()) {
            throw std::out_of_range(std::format("The game data has no value {}.{}", name, number));
        }
        char* end = std::ranges::copy(name, full.begin()).out;
        *end++ = '.';
        end = std::to_chars(end, full.end(), number).ptr;
        return get(std::string_view(full.begin(), end));
    }

    const class_factor& move_book::factor_of(const weapon_class kind) const {
        const auto found = factors.find(kind);
        if (found == factors.end()) {
            throw std::out_of_range(std::format("The game data has no factors for class {}", static_cast<int>(kind)));
        }
        return found->second;
    }

    const std::vector<weapon_move>& move_book::moves_of(const weapon_class kind) const {
        const auto found = moves.find(kind);
        if (found == moves.end()) {
            throw std::out_of_range(std::format("The game data has no moves for class {}", static_cast<int>(kind)));
        }
        return found->second;
    }

    std::vector<int> move_book::reaches_of(const weapon_class kind) const {
        std::set<int> out;
        for (const weapon_move& one : moves_of(kind)) {
            for (const move_hit& hit : one.get_hits()) {
                if (hit.get_kind() == hit_kind::blade) {
                    out.insert(hit.get_top().value_or(std::numeric_limits<int>::max()));
                }
            }
        }
        return {out.begin(), out.end()};
    }
} // user_data
