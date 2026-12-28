#include "aim_book.h"

#include <algorithm>
#include <map>
#include <ranges>
#include <set>
#include <string>

#include "shell_search.h"

namespace user_data {
    namespace {
        shell_shape shape_named(const std::string& name, const move_book& book) {
            return {book.get(name + ".radius"), book.get(name + ".from"), book.get(name + ".to")};
        }
    }

    aim_book::aim_book(std::vector<body_sphere> body, std::vector<target_part> parts) : body(std::move(body)), parts(std::move(parts)) {
    }

    bool aim_book::can_hit(const std::size_t part) const {
        return body.empty() || std::ranges::contains(body, static_cast<int>(part), &body_sphere::get_part);
    }

    std::vector<std::vector<shot_aim>> aim_book::aims_without_body(const std::vector<flying_piece>& shot, const double blast_radius) const {
        std::vector<std::vector<shot_aim>> out;
        for (std::size_t part = 0; part < parts.size(); part++) {
            std::vector<aimed_hits> hits;
            for (std::size_t arrow = 0; arrow < shot.size(); arrow++) {
                const flight& one = shot.at(arrow).first;
                hits.emplace_back(arrow, part, one.get_ranges().at(one.best_range()).get_power(), one.get_kind() == flight_kind::bounces ? 1 : one.get_most_hits());
            }
            out.push_back({shot_aim(std::move(hits), blast_radius > 0 ? std::map<std::size_t, double>{{part, 1}} : std::map<std::size_t, double>{})});
        }
        return out;
    }

    std::vector<std::vector<shot_aim>> aim_book::aims(const std::vector<flying_piece>& shot, const double blast_radius) const {
        return body.empty() ? aims_without_body(shot, blast_radius) : aims_at(body, parts, shot, blast_radius);
    }

    const std::vector<shot_aim>& aim_book::arrows_at(const std::size_t part, const int shot_kind, const int charge, const move_book& book, const bool close_range) const {
        const std::scoped_lock lock(guard);
        const shot_key key = {0, static_cast<double>(shot_kind), static_cast<double>(charge), close_range ? 1.0 : 0.0};
        auto place = found.find(key);
        if (place == found.end()) {
            std::vector<flying_piece> shot;
            for (const arrow& one : book.get_shots().arrows_of(shot_kind)) {
                const flight way = one.get_flight().changed(1, book.get("bow.arrow_speed", charge), 1);
                shot.emplace_back(close_range ? way.strong_from_near() : way, one.get_power());
            }
            place = found.emplace(key, aims(shot, 0)).first;
        }
        return place->second.at(part);
    }

    const std::vector<shot_aim>& aim_book::ammo_at(const std::size_t part, const ammo& one, const double shot_speed, const double shot_reach) const {
        const std::scoped_lock lock(guard);
        const shot_key key = {1, static_cast<double>(one.get_id()), shot_speed, shot_reach};
        auto place = found.find(key);
        if (place == found.end()) {
            place = found.emplace(key, aims({{one.get_flight().changed(shot_speed, 0, shot_reach), one.get_power()}}, one.get_blast().get_radius())).first;
        }
        return place->second.at(part);
    }

    int aim_book::fire_at(const std::size_t part, const int key, const std::vector<shell_shape>& shell, const move_book& book) const {
        const auto fire = [&](const std::size_t one) { return parts.at(one).get_element(weapon_attribute::fire); };
        if (body.empty()) {
            return fire(part);
        }
        const std::scoped_lock lock(guard);
        auto place = shell_fires.find(key);
        if (place == shell_fires.end()) {
            std::vector<int> most;
            for (const std::set<std::size_t>& reached : parts_of_shells(body, parts.size(), shape_named("gunlance.thrust", book), shell)) {
                // where no thrust was found the shell stays on the part
                most.push_back(reached.empty() ? fire(most.size()) : std::ranges::max(reached | std::views::transform(fire)));
            }
            place = shell_fires.emplace(key, std::move(most)).first;
        }
        return place->second.at(part);
    }

    int aim_book::shell_fire_at(const std::size_t part, const int shell_kind, const move_book& book) const {
        const std::string kind = std::to_string(shell_kind);
        return fire_at(part, shell_kind, {shape_named("shell.near." + kind, book), shape_named("shell.far." + kind, book)}, book);
    }

    int aim_book::wyvern_fire_at(const std::size_t part, const move_book& book) const {
        constexpr int no_shell = -1;
        return fire_at(part, no_shell, {shape_named("wyvern_fire", book)}, book);
    }
} // user_data
