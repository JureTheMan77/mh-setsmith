#include "aim_search.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <optional>
#include <set>

#include "aim_ways.h"
#include "bomb_landing.h"
#include "point.h"
#include "shot_rules.h"
#include "search_session/weapon_attribute.h"

namespace user_data {
    namespace {
        using namespace shot_rules;

        // where a straight way enters a sphere of the body and leaves it
        struct crossing {
            const body_sphere* sphere;
            double enter;
            double leave;
        };

        // one hit of one piece
        struct landed {
            std::size_t part;
            double power;
        };

        // everything one piece does on its way
        struct flown {
            std::vector<landed> hits;
            std::optional<point> stopped; // where the last hit held it
        };

        std::optional<std::pair<double, double>> through_ball(const way& one, const point& centre, const double radius) {
            const point to_centre = between(one.from, centre);
            const double along = dot(to_centre, one.direction);
            const double rest = radius * radius - (dot(to_centre, to_centre) - along * along);
            if (rest < 0) {
                return std::nullopt;
            }
            return std::pair{along - std::sqrt(rest), along + std::sqrt(rest)};
        }

        std::optional<crossing> through(const way& one, const body_sphere& sphere, const double more) {
            const double radius = sphere.get_radius() + more;
            std::optional<crossing> out;
            const auto add = [&](const double enter, const double leave) { out = out ? crossing{&sphere, std::min(out->enter, enter), std::max(out->leave, leave)} : crossing{&sphere, enter, leave}; };
            for (const point& end : {sphere.get_from(), sphere.get_to()}) {
                if (const auto ball = through_ball(one, end, radius)) {
                    add(ball->first, ball->second);
                }
            }
            const point axis = between(sphere.get_from(), sphere.get_to());
            const double length = std::sqrt(dot(axis, axis));
            if (length <= 0) {
                return out;
            }
            // the round side between both ends
            const point along = direction_of(axis);
            const point start = between(sphere.get_from(), one.from);
            const double way_along = dot(one.direction, along);
            const double start_along = dot(start, along);
            const point across = moved(one.direction, along, -way_along);
            const point off = moved(start, along, -start_along);
            const double square = dot(across, across);
            const double half = dot(off, across);
            const double rest = half * half - square * (dot(off, off) - radius * radius);
            constexpr double parallel = 1e-9;
            if (square > parallel && rest >= 0) {
                for (const double at : {(-half - std::sqrt(rest)) / square, (-half + std::sqrt(rest)) / square}) {
                    if (const double place = start_along + at * way_along; place >= 0 && place <= length) {
                        add(at, at);
                    }
                }
            }
            return out;
        }

        // in the order of the body, the game takes the first one it finds and not the nearest
        std::vector<crossing> crossings_of(const way& one, const std::vector<body_sphere>& body, const double radius) {
            std::vector<crossing> out;
            for (const body_sphere& sphere : body) {
                if (const auto found = through(one, sphere, radius)) {
                    out.push_back(*found);
                }
            }
            return out;
        }

        // a frame moves the shot from one place to the other
        const crossing* first_hit(const std::vector<crossing>& crossings, const double from, const double to) {
            const auto found = std::ranges::find_if(crossings, [&](const crossing& one) { return one.enter <= to && one.leave >= from; });
            return found != crossings.end() ? &*found : nullptr;
        }

        double power_at(const flight& one, const int frame) {
            for (const shot_range& range : one.get_ranges()) {
                if (frame <= range.get_last_frame()) {
                    return range.get_power();
                }
            }
            return 0;
        }

        std::size_t part_of(const crossing& one) {
            return static_cast<std::size_t>(one.sphere->get_part());
        }

        // the crossings are of the whole way, the shot starts somewhere on it; one set for each radius
        flown fly_straight(const flight& one, const way& line, const std::vector<std::vector<crossing>>& crossings, const double start, double speed) {
            const bool bursts = one.get_kind() == flight_kind::bursts;
            const bool stops = one.get_kind() == flight_kind::ends;
            flown out;
            double at = start;
            for (int frame = 1; frame <= one.get_ranges().back().get_last_frame(); frame++) {
                const double from = at;
                at += speed;
                if (bursts && frame % swell_every != 0) {
                    continue;
                }
                const std::size_t swell = bursts ? static_cast<std::size_t>(frame / swell_every - 1) : 0;
                if (bursts && (swell >= crossings.size() || static_cast<int>(swell) >= one.get_most_hits())) {
                    break;
                }
                const crossing* found = first_hit(crossings.at(swell), from, at);
                if (found == nullptr) {
                    continue;
                }
                out.hits.push_back({part_of(*found), power_at(one, frame)});
                if (stops) {
                    out.stopped = moved(line.from, line.direction, (from + at) / 2);
                }
                if (!bursts) {
                    if (stops || static_cast<int>(out.hits.size()) >= one.get_most_hits()) {
                        break;
                    }
                    // two frames hit nothing, the first is as fast as before
                    at += speed;
                    speed *= one.get_slowed();
                    at += speed;
                    frame += 2;
                }
            }
            return out;
        }

        // off the sphere like a ball, slower
        flown fly_bouncing(const flight& one, const std::vector<body_sphere>& body, way line, const double start, double speed) {
            flown out;
            double at = start;
            int quiet = 0;
            std::vector<crossing> crossings = crossings_of(line, body, one.get_radii().front());
            for (int frame = 1; frame <= one.get_ranges().back().get_last_frame() && static_cast<int>(out.hits.size()) < one.get_most_hits(); frame++) {
                const double from = at;
                at += speed;
                if (quiet > 0) {
                    quiet--;
                    continue;
                }
                const crossing* found = first_hit(crossings, from, at);
                if (found == nullptr) {
                    continue;
                }
                out.hits.push_back({part_of(*found), power_at(one, frame)});
                const point place = moved(line.from, line.direction, at);
                const point off = direction_of(between(moved(found->sphere->get_from(), between(found->sphere->get_from(), found->sphere->get_to()), 0.5), place));
                const point velocity = moved(moved({}, line.direction, speed), off, -thrown_back * speed * dot(line.direction, off));
                speed = std::sqrt(dot(velocity, velocity));
                line = {place, direction_of(velocity)};
                crossings = crossings_of(line, body, one.get_radii().front());
                at = 0;
                quiet = quiet_after_bounce;
            }
            return out;
        }

        // what makes one aim better than another: the raw damage, that of every element, the explosions and the hits themselves
        constexpr std::array elements = {weapon_attribute::fire, weapon_attribute::water, weapon_attribute::ice, weapon_attribute::thunder, weapon_attribute::dragon};
        using worth = std::array<double, 3 + elements.size()>;

        struct tried_aim {
            std::map<std::array<std::size_t, 2>, std::map<double, double>> hits; // arrow and part, by power
            std::map<std::size_t, double> blast;
            double from_ground = 0;
            worth value{};
            std::map<std::size_t, int> first; // the parts the last arrow hits first, how often
            const way* line = nullptr;
            int frame = 0;
        };

        // the corners of the best border between two of the worths
        void keep_corners(const std::vector<tried_aim>& aims, const std::size_t second, std::set<std::size_t>& kept) {
            std::vector<std::size_t> order(aims.size());
            for (std::size_t place = 0; place < order.size(); place++) {
                order.at(place) = place;
            }
            const auto value = [&](const std::size_t aim, const std::size_t which) { return aims.at(aim).value.at(which); };
            std::ranges::stable_sort(order, [&](const std::size_t one, const std::size_t other) {
                return value(one, 0) != value(other, 0) ? value(one, 0) > value(other, 0) : value(one, second) > value(other, second);
            });
            std::vector<std::size_t> corners;
            for (const std::size_t next : order) {
                constexpr double same = 1e-9;
                if (!corners.empty() && value(next, second) <= value(corners.back(), second) + same) {
                    continue;
                }
                while (corners.size() > 1) {
                    const std::size_t before = corners.at(corners.size() - 2);
                    const std::size_t last = corners.back();
                    const double turn = (value(before, 0) - value(last, 0)) * (value(next, second) - value(last, second)) - (value(last, 0) - value(next, 0)) * (value(last, second) - value(before, second));
                    if (turn < 0) {
                        break;
                    }
                    corners.pop_back();
                }
                corners.push_back(next);
            }
            kept.insert(corners.begin(), corners.end());
        }

        shot_aim aim_of(const tried_aim& one) {
            std::vector<aimed_hits> hits;
            for (const auto& [place, by_power] : one.hits) {
                for (const auto& [power, count] : by_power) {
                    hits.emplace_back(place.at(0), place.at(1), power, count);
                }
            }
            return shot_aim(std::move(hits), one.blast, one.from_ground);
        }

        // every shot throws its bombs by another chance
        void add_blast(tried_aim& aim, const blast& explosion, const std::vector<body_sphere>& body, const point& at, const double chance, const double part_of_all) {
            double reached = 0;
            const auto add = [&](const std::size_t part, const double share) {
                aim.blast[part] += share * part_of_all;
                reached += share;
            };
            if (explosion.get_bombs()) {
                const bomb_share share = land_bombs(*explosion.get_bombs(), explosion.get_radius(), body, at, chance);
                for (const auto& [part, touched] : share.touched) {
                    add(part, touched);
                }
                aim.from_ground += share.from_ground * part_of_all;
                reached += share.from_ground;
            }
            else if (const auto sphere = std::ranges::find_if(body, [&](const body_sphere& one) { return one.is_within(at, explosion.get_radius()); }); sphere != body.end()) {
                add(static_cast<std::size_t>(sphere->get_part()), 1);
            }
            aim.value.at(aim.value.size() - 2) += reached * part_of_all;
        }

        // the frames in which the first hit is tried
        std::vector<int> frames_to_try(const std::vector<flying_piece>& shot) {
            constexpr int nearest = 2;
            const flight& one = shot.back().first;
            const std::size_t best = one.best_range();
            const int critical = std::max(nearest, best == 0 ? 0 : static_cast<int>(std::floor(one.get_ranges().at(best - 1).get_last_frame())) + 1);
            if (one.get_kind() == flight_kind::bursts) {
                // from close by a small monster is passed before the last swell, from far away the first one is too early
                std::vector<int> out;
                for (int frame = nearest; frame <= 3 * swell_every; frame += 2) {
                    out.push_back(frame);
                }
                return out;
            }
            if (shot.size() == 1) {
                return {critical};
            }
            // the arrows are not equally fast and those of Scatter part on the way
            std::set<int> out = {nearest, nearest + 1, nearest + 2};
            for (int more = 0; more < 4; more++) {
                out.insert(critical + more);
            }
            return {out.begin(), out.end()};
        }

        // one way of the shot at the body
        class aimed_way {
        private:
            const std::vector<body_sphere>& body; // all of them outlive it
            const std::vector<target_part>& parts;
            const std::vector<flying_piece>& shot;
            const blast& explosion;
            const way& line;
            std::vector<std::vector<crossing>> straight; // by radius
            double entry = 0;
            bool meets = false;

        public:
            aimed_way(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, const std::vector<flying_piece>& shot, const blast& explosion, const way& line)
                : body(body), parts(parts), shot(shot), explosion(explosion), line(line) {
                const flight& leading = shot.back().first;
                for (const double radius : leading.get_radii()) {
                    straight.push_back(crossings_of(line, body, radius));
                }
                const std::vector<crossing> body_only = leading.get_kind() == flight_kind::bursts ? crossings_of(line, body, 0) : straight.front();
                if (!body_only.empty()) {
                    entry = std::ranges::min_element(body_only, {}, &crossing::enter)->enter;
                    meets = true;
                }
            }

            [[nodiscard]] bool meets_body() const {
                return meets;
            }

            // The first hit is in the frame. The place in it and the speeds are up to chance, so it is shot that many times.
            [[nodiscard]] tried_aim shot_from(const int frame, const std::size_t times) const {
                const flight& leading = shot.back().first;
                const double part_of_all = 1.0 / static_cast<double>(times);
                tried_aim aim;
                aim.frame = frame;
                aim.line = &line;
                for (std::size_t time = 0; time < times; time++) {
                    const auto chance = [&](const std::size_t arrow) { return std::fmod((static_cast<double>(time) + 0.5) * std::numbers::phi + static_cast<double>(arrow) * part_of_all, 1.0); };
                    const double late = (static_cast<double>(time) + 0.5) * part_of_all;
                    const double start = entry - (frame - 1 + late) * leading.get_speed(chance(shot.size() - 1));
                    for (std::size_t arrow = 0; arrow < shot.size(); arrow++) {
                        const auto& [one, power] = shot.at(arrow);
                        const double speed = one.get_speed(chance(arrow));
                        flown done;
                        if (one.get_kind() == flight_kind::bounces) {
                            done = fly_bouncing(one, body, line, start, speed);
                        }
                        else if (one.get_angle() != 0) {
                            const way aside = {moved(line.from, line.direction, start), turned_aside(line.direction, one.get_angle())};
                            done = fly_straight(one, aside, {crossings_of(aside, body, one.get_radii().front())}, 0, speed);
                        }
                        else {
                            done = fly_straight(one, line, straight, start, speed);
                        }
                        if (arrow + 1 == shot.size() && !done.hits.empty()) {
                            aim.first[done.hits.front().part]++;
                        }
                        for (const landed& hit : done.hits) {
                            const target_part& part = parts.at(hit.part);
                            aim.hits[{arrow, hit.part}][hit.power] += part_of_all;
                            aim.value.at(0) += hit.power * power * part.get_shot() * part_of_all;
                            for (std::size_t element = 0; element < elements.size(); element++) {
                                aim.value.at(1 + element) += part.get_element(elements.at(element)) * part_of_all;
                            }
                            aim.value.back() += part_of_all;
                        }
                        if (explosion.get_count() > 0 && done.stopped) {
                            // how the bombs fly has nothing to do with the place in the frame
                            add_blast(aim, explosion, body, *done.stopped, std::fmod((static_cast<double>(time) + 0.5) * std::numbers::sqrt2, 1.0), part_of_all);
                        }
                    }
                }
                return aim;
            }
        };
    }

    std::vector<std::vector<shot_aim>> aims_at(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, const std::vector<flying_piece>& shot, const blast& explosion) {
        const bool spreads = std::ranges::any_of(shot, [](const flying_piece& one) { return one.first.get_angle() != 0; });
        const std::size_t times = spreads ? 4 : 8;
        const std::vector<way> ways = spreads ? ways_to(body, 8, {0.3}) : ways_to(body, 16, {0, 0.6});
        const std::vector<int> frames = frames_to_try(shot);
        std::vector<std::vector<tried_aim>> tried(parts.size());
        for (const way& line : ways) {
            const aimed_way aimed(body, parts, shot, explosion, line);
            if (!aimed.meets_body()) {
                continue;
            }
            for (const int frame : frames) {
                if (tried_aim aim = aimed.shot_from(frame, times); !aim.first.empty()) {
                    tried.at(std::ranges::max_element(aim.first, {}, &std::pair<const std::size_t, int>::second)->first).push_back(std::move(aim));
                }
            }
        }
        std::vector<std::vector<shot_aim>> out;
        for (const std::vector<tried_aim>& aims : tried) {
            std::set<std::size_t> kept;
            for (std::size_t second = 1; second < worth{}.size(); second++) {
                keep_corners(aims, second, kept);
            }
            std::vector<shot_aim>& chosen = out.emplace_back();
            for (const std::size_t place : kept) {
                // the best of thousands was lucky in its few shots
                chosen.push_back(aim_of(aimed_way(body, parts, shot, explosion, *aims.at(place).line).shot_from(aims.at(place).frame, 8 * times)));
            }
        }
        return out;
    }
} // user_data
