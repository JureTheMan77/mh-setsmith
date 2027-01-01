#include "chain_places.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <numbers>
#include <numeric>
#include <random>
#include <ranges>
#include <utility>

#include <QSizeF>

namespace {
    constexpr double with_chance = 1.7; // as long as an arrow without one
    constexpr double with_two = 2.6; // there and back
    constexpr int starts = 24;
    constexpr int settling = 120; // rounds
    constexpr std::size_t best_starts = 4;
    constexpr std::size_t most_rings = 40;
    constexpr int moves = 6000;
    constexpr double longest_move = 1.2;
    constexpr double shortest_move = 0.02;
    constexpr double hottest = 1;
    constexpr double coldest = 0.001;

    constexpr double stop_room = 1; // between two stops
    constexpr double arrow_room = 0.62; // between a stop or a chance and an arrow of others
    constexpr double two_more = 0.35; // beside two arrows with their chances
    constexpr double chance_room = 0.72; // between two chances or a chance and a stop
    constexpr double of_crossing = 12;
    constexpr double of_room = 8;
    constexpr double of_length = 0.25;

    constexpr int turned = 72; // directions of half a round

    struct line {
        std::size_t one;
        std::size_t other;
        double length;
        int told; // how many of its chances

        [[nodiscard]] bool has(const std::size_t stop) const {
            return stop == one || stop == other;
        }

        [[nodiscard]] bool meets(const line& next) const {
            return has(next.one) || has(next.other);
        }
    };

    double length_of(const QPointF& way) {
        return std::hypot(way.x(), way.y());
    }

    double side(const QPointF& from, const QPointF& to, const QPointF& of) {
        return (to.x() - from.x()) * (of.y() - from.y()) - (to.y() - from.y()) * (of.x() - from.x());
    }

    bool crosses(const QPointF& from, const QPointF& to, const QPointF& other_from, const QPointF& other_to) {
        return side(from, to, other_from) * side(from, to, other_to) < 0 && side(other_from, other_to, from) * side(other_from, other_to, to) < 0;
    }

    double distance(const QPointF& of, const QPointF& from, const QPointF& to) {
        const QPointF way = to - from;
        const double part = std::clamp(QPointF::dotProduct(of - from, way) / std::max(QPointF::dotProduct(way, way), 1e-9), 0.0, 1.0);
        return length_of(from + way * part - of);
    }

    // there and back are one line
    std::vector<line> lines_of(const std::vector<user_data::route_stop>& chain) {
        std::vector<line> out;
        for (std::size_t from = 0; from < chain.size(); from++) {
            const bool told = chain[from].get_turns().size() > 1;
            for (const user_data::route_turn& turn : chain[from].get_turns()) {
                const std::size_t one = std::min(from, turn.get_to());
                const std::size_t other = std::max(from, turn.get_to());
                if (one == other) {
                    continue;
                }
                const auto known = std::ranges::find_if(out, [one, other](const line& its) { return its.one == one && its.other == other; });
                line& found = known != out.end() ? *known : out.emplace_back(one, other, 1, 0);
                found.told += told ? 1 : 0;
                found.length = found.told > 1 ? with_two : found.told > 0 ? with_chance : 1;
            }
        }
        return out;
    }

    class chain_drawing {
    private:
        std::size_t count;
        std::vector<line> lines;
        std::vector<std::vector<double>> far; // the shortest way between two stops along the lines

        static double lack(const double has, const double wants) {
            return has < wants ? of_room * (wants - has) * (wants - has) : 0;
        }

        static QPointF middle(const std::vector<QPointF>& places, const line& of) {
            return (places[of.one] + places[of.other]) / 2;
        }

        static double between_stops(const std::vector<QPointF>& places, const std::size_t one, const std::size_t other) {
            return lack(length_of(places[one] - places[other]), stop_room);
        }

        // nothing for a stop of the line
        static double beside(const std::vector<QPointF>& places, const std::size_t stop, const line& of) {
            if (of.has(stop)) {
                return 0;
            }
            return lack(distance(places[stop], places[of.one], places[of.other]), arrow_room + (of.told > 1 ? two_more : 0)) + (of.told > 0 ? lack(length_of(places[stop] - middle(places, of)), chance_room) : 0);
        }

        static double between_lines(const std::vector<QPointF>& places, const line& here, const line& there) {
            double out = !here.meets(there) && crosses(places[here.one], places[here.other], places[there.one], places[there.other]) ? of_crossing : 0;
            if (here.told > 0) {
                out += lack(distance(middle(places, here), places[there.one], places[there.other]), arrow_room / 2);
            }
            if (there.told > 0) {
                out += lack(distance(middle(places, there), places[here.one], places[here.other]), arrow_room / 2);
            }
            return out + (here.told > 0 && there.told > 0 ? lack(length_of(middle(places, here) - middle(places, there)), chance_room) : 0);
        }

        static double stretched(const std::vector<QPointF>& places, const line& of) {
            const double more = length_of(places[of.one] - places[of.other]) - of.length;
            return of_length * more * more * (more < 0 ? 4 : 1);
        }

    public:
        chain_drawing(const std::size_t count, std::vector<line> of) : count(count), lines(std::move(of)), far(count, std::vector(count, 1e6)) {
            for (std::size_t stop = 0; stop < count; stop++) {
                far[stop][stop] = 0;
            }
            for (const line& one : lines) {
                far[one.one][one.other] = far[one.other][one.one] = one.length;
            }
            for (std::size_t over = 0; over < count; over++) {
                for (std::size_t one = 0; one < count; one++) {
                    for (std::size_t other = 0; other < count; other++) {
                        far[one][other] = std::min(far[one][other], far[one][over] + far[over][other]);
                    }
                }
            }
        }

        // every two stops as far from each other as the way between them, as near as that goes (stress majorization)
        void settle(std::vector<QPointF>& places) const {
            for (int round = 0; round < settling; round++) {
                for (std::size_t one = 0; one < count; one++) {
                    QPointF sum;
                    double weights = 0;
                    for (std::size_t other = 0; other < count; other++) {
                        if (one == other) {
                            continue;
                        }
                        const double weight = 1 / (far[one][other] * far[one][other]);
                        const QPointF way = places[one] - places[other];
                        sum += (places[other] + way * far[one][other] / std::max(length_of(way), 1e-6)) * weight;
                        weights += weight;
                    }
                    places[one] = sum / weights;
                }
            }
        }

        // how little room there is for everything, nothing when all is well
        [[nodiscard]] double trouble(const std::vector<QPointF>& places) const {
            double out = 0;
            for (std::size_t one = 0; one < count; one++) {
                for (std::size_t other = one + 1; other < count; other++) {
                    out += between_stops(places, one, other);
                }
            }
            for (std::size_t at = 0; at < lines.size(); at++) {
                for (std::size_t stop = 0; stop < count; stop++) {
                    out += beside(places, stop, lines[at]);
                }
                for (std::size_t next = at + 1; next < lines.size(); next++) {
                    out += between_lines(places, lines[at], lines[next]);
                }
            }
            return out;
        }

        // the trouble and how much its lines differ from their lengths
        [[nodiscard]] double cost(const std::vector<QPointF>& places) const {
            return std::ranges::fold_left(lines | std::views::transform([&](const line& one) { return stretched(places, one); }), trouble(places), std::plus());
        }

        // the part of the cost that changes with this stop
        [[nodiscard]] double cost_of(const std::vector<QPointF>& places, const std::size_t stop) const {
            double out = 0;
            for (std::size_t other = 0; other < count; other++) {
                out += other != stop ? between_stops(places, stop, other) : 0;
            }
            for (std::size_t at = 0; at < lines.size(); at++) {
                const line& here = lines[at];
                if (!here.has(stop)) {
                    out += beside(places, stop, here);
                    continue;
                }
                out += stretched(places, here);
                for (std::size_t other = 0; other < count; other++) {
                    out += beside(places, other, here);
                }
                for (std::size_t next = 0; next < lines.size(); next++) {
                    // two lines from the stop meet here once
                    out += next != at && (next > at || !lines[next].has(stop)) ? between_lines(places, here, lines[next]) : 0;
                }
            }
            return out;
        }
    };

    // the same everywhere, the distributions of the library are not
    double chance(std::mt19937& random) {
        return static_cast<double>(random()) / static_cast<double>(std::mt19937::max());
    }

    // one stop after the other moves, in the beginning also where it is a little worse
    void improve(const chain_drawing& drawing, std::vector<QPointF>& places, std::mt19937& random) {
        double now = drawing.cost(places);
        double least = now;
        std::vector<QPointF> best = places;
        for (int move = 0; move < moves; move++) {
            const double part = static_cast<double>(move) / moves;
            const double reach = longest_move * std::pow(shortest_move / longest_move, part);
            const double heat = hottest * std::pow(coldest / hottest, part);
            const std::size_t stop = random() % places.size();
            QPointF& place = places[stop];
            const QPointF before = place;
            const double had = drawing.cost_of(places, stop);
            const double angle = 2 * std::numbers::pi * chance(random);
            place += QPointF(std::cos(angle), std::sin(angle)) * reach * chance(random);
            if (const double then = now - had + drawing.cost_of(places, stop); then < now || chance(random) < std::exp((now - then) / heat)) {
                now = then;
                if (now < least) {
                    least = now;
                    best = places;
                }
            }
            else {
                place = before;
            }
        }
        places = std::move(best);
    }

    // a round of the chain outside and every other stop in the middle of its neighbours
    std::vector<QPointF> around(const std::size_t count, const std::vector<line>& lines, const std::vector<std::size_t>& ring) {
        std::vector<QPointF> out(count);
        const double radius = static_cast<double>(std::max(count, 2 * ring.size())) / (2 * std::numbers::pi);
        for (std::size_t number = 0; number < ring.size(); number++) {
            const double angle = 2 * std::numbers::pi * static_cast<double>(number) / static_cast<double>(ring.size());
            out[ring[number]] = QPointF(std::cos(angle), std::sin(angle)) * radius;
        }
        for (int round = 0; round < settling; round++) {
            for (std::size_t stop = 0; stop < count; stop++) {
                if (std::ranges::contains(ring, stop)) {
                    continue;
                }
                QPointF sum;
                int neighbours = 0;
                for (const line& one : lines) {
                    if (one.has(stop)) {
                        sum += out[one.one == stop ? one.other : one.one];
                        neighbours++;
                    }
                }
                out[stop] = sum / neighbours;
            }
        }
        return out;
    }

    // every round through the lines, the longest first
    std::vector<std::vector<std::size_t>> rings_of(const std::size_t count, const std::vector<line>& lines) {
        std::vector<std::vector<std::size_t>> out;
        std::vector<std::size_t> path;
        const auto go = [&](const auto& again, const std::size_t at) -> void {
            path.push_back(at);
            for (const line& one : lines) {
                if (!one.has(at)) {
                    continue;
                }
                const std::size_t next = one.one == at ? one.other : one.one;
                // each round once, from its first stop and in one direction
                if (next == path.front() && path.size() > 2 && path[1] < path.back()) {
                    out.push_back(path);
                }
                else if (next > path.front() && !std::ranges::contains(path, next)) {
                    again(again, next);
                }
            }
            path.pop_back();
        };
        for (std::size_t stop = 0; stop < count; stop++) {
            go(go, stop);
        }
        std::ranges::stable_sort(out, std::ranges::greater(), &std::vector<std::size_t>::size);
        return out;
    }

    std::vector<QPointF> in_a_ring(const std::vector<std::size_t>& order) {
        std::vector<QPointF> out(order.size());
        const double radius = static_cast<double>(order.size()) / (2 * std::numbers::pi);
        for (std::size_t number = 0; number < order.size(); number++) {
            const double angle = 2 * std::numbers::pi * static_cast<double>(number) / static_cast<double>(order.size());
            out[order[number]] = QPointF(std::cos(angle), std::sin(angle)) * radius;
        }
        return out;
    }

    QSizeF size_of(const std::vector<QPointF>& places) {
        const auto [left, right] = std::ranges::minmax(places | std::views::transform(&QPointF::x));
        const auto [top, bottom] = std::ranges::minmax(places | std::views::transform(&QPointF::y));
        return {right - left, bottom - top};
    }

    // as low as it gets, from the top left corner
    std::vector<QPointF> lying(const std::vector<QPointF>& places) {
        std::vector<QPointF> out;
        double least = std::numeric_limits<double>::max();
        for (int step = 0; step < turned; step++) {
            const double angle = std::numbers::pi * step / turned;
            std::vector<QPointF> now;
            std::ranges::transform(places, std::back_inserter(now), [angle](const QPointF& one) { return QPointF(one.x() * std::cos(angle) - one.y() * std::sin(angle), one.x() * std::sin(angle) + one.y() * std::cos(angle)); });
            if (const double height = size_of(now).height(); height < least - 1e-6) {
                least = height;
                out = std::move(now);
            }
        }
        const double left = std::ranges::min(out | std::views::transform(&QPointF::x));
        const double top = std::ranges::min(out | std::views::transform(&QPointF::y));
        std::ranges::for_each(out, [&](QPointF& one) { one -= QPointF(left, top); });
        return out;
    }
}

std::vector<QPointF> chain_places::places_of(const std::vector<user_data::route_stop>& chain) {
    if (chain.size() < 2) {
        return std::vector<QPointF>(chain.size());
    }
    const chain_drawing drawing(chain.size(), lines_of(chain));
    std::mt19937 random(1);
    std::vector<std::size_t> order(chain.size());
    std::ranges::iota(order, std::size_t{0});
    std::vector<std::pair<double, std::vector<QPointF>>> tried;
    for (int start = 0; start < starts; start++) {
        std::vector<QPointF> places = in_a_ring(order);
        drawing.settle(places);
        const double trouble = drawing.trouble(places);
        tried.emplace_back(drawing.cost(places), std::move(places));
        if (trouble == 0) {
            return lying(tried.back().second);
        }
        for (std::size_t last = order.size() - 1; last > 0; last--) {
            std::swap(order[last], order[random() % (last + 1)]);
        }
    }
    const std::vector<line> lines = lines_of(chain);
    for (const std::vector<std::size_t>& ring : rings_of(chain.size(), lines) | std::views::take(most_rings)) {
        std::vector<QPointF> places = around(chain.size(), lines, ring);
        tried.emplace_back(drawing.cost(places), std::move(places));
    }
    std::ranges::stable_sort(tried, {}, &std::pair<double, std::vector<QPointF>>::first);
    tried.resize(std::min(tried.size(), best_starts));
    for (auto& [cost, places] : tried) {
        improve(drawing, places, random);
        cost = drawing.cost(places);
    }
    return lying(std::ranges::min(tried, {}, &std::pair<double, std::vector<QPointF>>::first).second);
}

std::size_t chain_places::crossings(const std::vector<user_data::route_stop>& chain, const std::vector<QPointF>& places) {
    const std::vector<line> lines = lines_of(chain);
    std::size_t out = 0;
    for (std::size_t at = 0; at < lines.size(); at++) {
        for (std::size_t next = at + 1; next < lines.size(); next++) {
            const line& here = lines[at];
            const line& there = lines[next];
            out += !here.meets(there) && crosses(places.at(here.one), places.at(here.other), places.at(there.one), places.at(there.other)) ? 1 : 0;
        }
    }
    return out;
}
