#include "blade_fight.h"

#include <algorithm>
#include <optional>
#include <set>
#include <utility>

#include "class_plan.h"

namespace user_data {
    namespace {
        constexpr double nothing = 1e-6;
        constexpr double spare = 30; // a song is played a second early
    }

    blade_fight::blade_fight(blade_plans& plans, song_plan songs) : plans(&plans), songs(std::move(songs)) {
    }

    void blade_fight::strike(const chain& one, const double times) {
        const double frames = times * one.get_frames();
        damage.add(one.get_damage(), times);
        hits.emplace_back(now, frames, times * one.get_hits());
        now += frames;
    }

    // attacks until so much of the bar is gone or the time is up, a red blade cannot get worse
    void blade_fight::attack(const int colour, double wear) {
        while (fight_frames - now > nothing && (colour == blade_bar::red || wear > nothing)) {
            wear -= play_when_due(colour, 0);
            const double until = std::min({songs.next_end(now), fight_frames, next_recital(colour)});
            if (until - now <= nothing) {
                break;
            }
            const chain& one = plans->plan_of(colour, songs.active_at(now)).get_cycle();
            double times = (until - now) / one.get_frames();
            if (one.get_wear() > 0 && colour > blade_bar::red) {
                times = std::min(times, std::max(wear, 0.0) / one.get_wear());
            }
            strike(one, times);
            wear -= times * one.get_wear();
            attacking += times * one.get_frames();
        }
    }

    double blade_fight::next_recital(const int colour) {
        const std::set<int> due = songs.next_songs(now);
        if (due.empty()) {
            return song_plan::never;
        }
        const double start = songs.latest_start(plans->recital_of(colour, songs.active_at(now), due)) - spare;
        return start > now + nothing ? start : song_plan::never;
    }

    // the wear of a recital that has to begin before so many frames are over
    double blade_fight::play_when_due(const int colour, const double reserve) {
        const std::set<int> due = songs.next_songs(now);
        if (due.empty()) {
            return 0;
        }
        const recital& one = plans->recital_of(colour, songs.active_at(now), due);
        const double start = songs.latest_start(one);
        const chain& played = one.get_chain();
        if (now < start - spare - reserve - nothing || now > start || now + played.get_frames() > fight_frames) {
            return 0;
        }
        songs.play(one, now);
        strike(played, 1);
        return played.get_wear();
    }

    double blade_fight::rate_of(const int colour) {
        return plans->plan_of(colour, songs.active_at(now)).get_cycle().get_rate();
    }

    // the last whetstone has to pay off before the time is up
    bool blade_fight::worth_sharpening() {
        const double left = fight_frames - now;
        const int top = plans->get_top();
        return top > blade_bar::red && left > plans->get_sharpening() && (left - plans->get_sharpening()) * rate_of(top) > left * rate_of(plans->get_bar().next_below(top));
    }

    void blade_fight::run() {
        const int top = plans->get_top();
        double worn = 0;
        if (const std::optional<chain>& opening = plans->plan_of(top, songs.active_at(now)).get_opening()) {
            strike(*opening, 1);
            attacking += opening->get_frames();
            worn = opening->get_wear();
        }
        attack(top, std::max(0.0, plans->get_bar().length_of(top) - worn));
        while (fight_frames - now > nothing && worth_sharpening()) {
            const double worn_before = play_when_due(top, plans->get_sharpening());
            if (!worth_sharpening()) {
                break;
            }
            now += plans->get_sharpening();
            sharpenings++;
            attack(top, plans->get_restored() - worn_before);
        }
        for (int colour = top; fight_frames - now > nothing && colour > blade_bar::red;) {
            colour = plans->get_bar().next_below(colour);
            attack(colour, plans->get_bar().length_of(colour));
        }
    }
} // user_data
