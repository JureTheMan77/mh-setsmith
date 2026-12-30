#include "aim_search.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <mutex>
#include <numbers>
#include <optional>
#include <ranges>
#include <set>

#include "aim_ways.h"
#include "bomb_landing.h"
#include "flying_shot.h"
#include "point.h"
#include "shared_work.h"
#include "shot_chance.h"
#include "shot_rules.h"
#include "search_session/weapon_attribute.h"

namespace user_data {
    namespace {
        using namespace shot_rules;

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

        std::optional<double> entry_of_ball(const way& one, const point& centre, const double radius) {
            const point to_centre = between(one.from, centre);
            const double along = dot(to_centre, one.direction);
            const double rest = radius * radius - (dot(to_centre, to_centre) - along * along);
            return rest < 0 ? std::nullopt : std::optional(along - std::sqrt(rest));
        }

        std::optional<double> entry_of(const way& one, const body_sphere& sphere, const double more) {
            const double radius = sphere.get_radius() + more;
            std::optional<double> out;
            const auto add = [&](const double enter) { out = out ? std::min(*out, enter) : enter; };
            for (const point& end : {sphere.get_from(), sphere.get_to()}) {
                if (const std::optional<double> ball = entry_of_ball(one, end, radius)) {
                    add(*ball);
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
                const double at = (-half - std::sqrt(rest)) / square;
                if (const double place = start_along + at * way_along; place >= 0 && place <= length) {
                    add(at);
                }
            }
            return out;
        }

        // how far along the way it comes to the body, nothing when it passes by
        std::optional<double> entry_of(const way& one, const std::vector<body_sphere>& body, const double radius) {
            std::optional<double> out;
            for (const body_sphere& sphere : body) {
                if (const std::optional<double> found = entry_of(one, sphere, radius); found && (!out || *found < *out)) {
                    out = found;
                }
            }
            return out;
        }

        double power_at(const flight& one, const int frame) {
            for (const shot_range& range : one.get_ranges()) {
                if (frame <= range.get_last_frame()) {
                    return range.get_power();
                }
            }
            return 0;
        }

        // a sphere of the body with a ball around all of it, most of them are far from a shot
        struct bounded_sphere {
            const body_sphere* sphere;
            point middle;
            double reach;
        };

        std::vector<bounded_sphere> bounded(const std::vector<body_sphere>& body) {
            std::vector<bounded_sphere> out;
            for (const body_sphere& one : body) {
                const point axis = between(one.get_from(), one.get_to());
                out.push_back({&one, moved(one.get_from(), axis, 0.5), one.get_radius() + std::sqrt(dot(axis, axis)) / 2});
            }
            return out;
        }

        // in a frame the shot moves from one place to the other; the game takes the first sphere in its list and not the nearest
        const bounded_sphere* first_met(const std::vector<bounded_sphere>& body, const point& from, const point& to, const double radius) {
            const point step = between(from, to);
            const point middle = moved(from, step, 0.5);
            const double around = radius + std::sqrt(dot(step, step)) / 2;
            const auto found = std::ranges::find_if(body, [&](const bounded_sphere& one) {
                const point away = between(one.middle, middle);
                return dot(away, away) <= (one.reach + around) * (one.reach + around) && one.sphere->is_met(from, to, radius);
            });
            return found != body.end() ? &*found : nullptr;
        }

        flown fly(const flight& one, const std::vector<bounded_sphere>& body, flying_shot shot) {
            const flight_kind kind = one.get_kind();
            flown out;
            int quiet = 0;
            for (int frame = 1; frame <= one.get_ranges().back().get_last_frame(); frame++) {
                const point from = shot.get_place();
                shot.fly();
                if (quiet > 0) {
                    // the first frame after a hit is as fast as before
                    if (kind == flight_kind::goes_through && quiet == quiet_after_hit) {
                        shot.slow(one.get_slowed());
                    }
                    quiet--;
                    continue;
                }
                std::size_t swell = 0;
                if (kind == flight_kind::bursts) {
                    if (frame % swell_every != 0) {
                        continue;
                    }
                    swell = static_cast<std::size_t>(frame / swell_every - 1);
                    if (swell >= one.get_radii().size() || static_cast<int>(swell) >= one.get_most_hits()) {
                        break;
                    }
                }
                const bounded_sphere* found = first_met(body, from, shot.get_place(), one.get_radii().at(swell));
                if (found == nullptr) {
                    continue;
                }
                out.hits.push_back({static_cast<std::size_t>(found->sphere->get_part()), power_at(one, frame)});
                if (kind == flight_kind::ends) {
                    out.stopped = moved(from, between(from, shot.get_place()), 0.5);
                    break;
                }
                if (static_cast<int>(out.hits.size()) >= one.get_most_hits()) {
                    break;
                }
                if (kind == flight_kind::goes_through) {
                    quiet = quiet_after_hit;
                }
                else if (kind == flight_kind::bounces) {
                    shot.bounce(found->middle);
                    quiet = quiet_after_bounce;
                }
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
        void keep_corners(const std::vector<const tried_aim*>& aims, const std::size_t second, std::set<std::size_t>& kept) {
            std::vector<std::size_t> order(aims.size());
            for (std::size_t place = 0; place < order.size(); place++) {
                order.at(place) = place;
            }
            const auto value = [&](const std::size_t aim, const std::size_t which) { return aims.at(aim)->value.at(which); };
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
                // some shots are faster than the usual one, too near they are weak
                return {critical, critical + 1, critical + 2, critical + 3};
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
            const std::vector<bounded_sphere>& spheres; // of the body
            std::optional<double> entry;

            // how far a usual shot is from the hunter so late in the frame
            [[nodiscard]] point flown_until(const int frame, const double late) const {
                const flight& leading = shot.back().first;
                flying_shot usual({}, moved({}, line.direction, leading.get_speed()), leading.get_drift());
                for (int done = 1; done < frame; done++) {
                    usual.fly();
                }
                const point before = usual.get_place();
                usual.fly();
                return moved(before, between(before, usual.get_place()), late);
            }

        public:
            aimed_way(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, const std::vector<flying_piece>& shot, const blast& explosion, const way& line, const std::vector<bounded_sphere>& spheres)
                : body(body), parts(parts), shot(shot), explosion(explosion), line(line), spheres(spheres),
                  entry(entry_of(line, body, shot.back().first.get_kind() == flight_kind::bursts ? 0 : shot.back().first.get_radii().front())) {
            }

            [[nodiscard]] bool meets_body() const {
                return entry.has_value();
            }

            // The hunter aims so that a usual shot comes to the body in the frame. The rest is up to chance, so it is shot that many times.
            [[nodiscard]] tried_aim shot_from(const int frame, const std::size_t times) const {
                const double part_of_all = 1.0 / static_cast<double>(times);
                tried_aim aim;
                aim.frame = frame;
                aim.line = &line;
                for (std::size_t time = 0; time < times; time++) {
                    const auto chance = [&](const std::size_t arrow) { return std::fmod((static_cast<double>(time) + 0.5) * std::numbers::phi + static_cast<double>(arrow) * part_of_all, 1.0); };
                    const double late = (static_cast<double>(time) + 0.5) * part_of_all;
                    const point start = moved(moved(line.from, line.direction, *entry), flown_until(frame, late), -1);
                    for (std::size_t arrow = 0; arrow < shot.size(); arrow++) {
                        const auto& [one, power] = shot.at(arrow);
                        const point velocity = moved({}, turned_aside(line.direction, one.get_angle()), one.get_speed(chance(arrow)));
                        // the numbers of the shots are spread over all there are
                        const double number = std::fmod((static_cast<double>(time) + 0.5) * std::numbers::sqrt3 + static_cast<double>(arrow) * std::numbers::sqrt2, 1.0);
                        const flown done = fly(one, spheres, flying_shot(start, velocity, one.get_drift(), shot_chance(static_cast<int>(number * 0x10000))));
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

    class aim_search::state {
    private:
        // the best of thousands was lucky in its few shots, so it is shot again
        static constexpr std::size_t chosen_times = 256;

        //// these fields cannot be changed
        const std::vector<body_sphere>& body;
        const std::vector<target_part>& parts;
        std::vector<flying_piece> shot;
        blast explosion;
        bool spreads;
        std::vector<way> ways;
        std::vector<int> frames;
        std::vector<bounded_sphere> spheres;
        ////

        shared_work trying;
        std::vector<std::vector<tried_aim>> tried; // by the way
        std::once_flag all_tried;
        std::vector<std::pair<std::size_t, const tried_aim*>> chosen; // with the part
        std::unique_ptr<shared_work> shooting;
        std::vector<std::optional<shot_aim>> shot_again;
        std::once_flag all_shot;
        std::vector<std::vector<shot_aim>> out;

        void try_way(const std::size_t number) {
            const std::size_t times = spreads ? 4 : 8;
            const aimed_way aimed(body, parts, shot, explosion, ways.at(number), spheres);
            if (!aimed.meets_body()) {
                return;
            }
            for (const int frame : frames) {
                if (tried_aim aim = aimed.shot_from(frame, times); !aim.first.empty()) {
                    tried.at(number).push_back(std::move(aim));
                }
            }
        }

        void choose() {
            std::vector<std::vector<const tried_aim*>> by_part(parts.size());
            for (const tried_aim& aim : tried | std::views::join) {
                by_part.at(std::ranges::max_element(aim.first, {}, &std::pair<const std::size_t, int>::second)->first).push_back(&aim);
            }
            for (std::size_t part = 0; part < by_part.size(); part++) {
                std::set<std::size_t> kept;
                for (std::size_t second = 1; second < worth{}.size(); second++) {
                    keep_corners(by_part.at(part), second, kept);
                }
                for (const std::size_t place : kept) {
                    chosen.emplace_back(part, by_part.at(part).at(place));
                }
            }
            shot_again.resize(chosen.size());
            shooting = std::make_unique<shared_work>(chosen.size());
        }

        void shoot_again(const std::size_t number) {
            const tried_aim& aim = *chosen.at(number).second;
            shot_again.at(number) = aim_of(aimed_way(body, parts, shot, explosion, *aim.line, spheres).shot_from(aim.frame, chosen_times));
        }

        void collect() {
            out.resize(parts.size());
            for (std::size_t number = 0; number < chosen.size(); number++) {
                out.at(chosen.at(number).first).push_back(std::move(*shot_again.at(number)));
            }
            chosen = {};
            tried = {};
            shot_again = {};
        }

    public:
        state(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, std::vector<flying_piece> its_shot, const blast& explosion)
            : body(body), parts(parts), shot(std::move(its_shot)), explosion(explosion), spreads(std::ranges::any_of(shot, [](const flying_piece& one) { return one.first.get_angle() != 0; })),
              ways(spreads ? ways_to(body, 8, {0.3}) : ways_to(body, 16, {0, 0.6})), frames(frames_to_try(shot)), spheres(bounded(body)), trying(ways.size()), tried(ways.size()) {
        }

        const std::vector<std::vector<shot_aim>>& found() {
            trying.join([this](const std::size_t number) { try_way(number); });
            std::call_once(all_tried, [this] { choose(); });
            shooting->join([this](const std::size_t number) { shoot_again(number); });
            std::call_once(all_shot, [this] { collect(); });
            return out;
        }
    };

    aim_search::aim_search(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, std::vector<flying_piece> shot, const blast& explosion)
        : all(std::make_unique<state>(body, parts, std::move(shot), explosion)) {
    }

    aim_search::~aim_search() = default;

    const std::vector<std::vector<shot_aim>>& aim_search::found() const {
        return all->found();
    }

    std::vector<std::vector<shot_aim>> aims_at(const std::vector<body_sphere>& body, const std::vector<target_part>& parts, const std::vector<flying_piece>& shot, const blast& explosion) {
        return aim_search(body, parts, shot, explosion).found();
    }
} // user_data
