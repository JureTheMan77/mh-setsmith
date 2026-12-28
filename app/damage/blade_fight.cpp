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

    blade_fight::blade_fight(blade_plans& plans, song_plan songs, const whetstone_use& use)
        : plans(&plans), songs(std::move(songs)), use(use), left(plans.get_bar().get_length()) {
    }

    void blade_fight::strike(const chain& one, const double times) {
        const double frames = times * one.get_frames();
        damage.add(one.get_damage(), times);
        hits.emplace_back(now, frames, times * one.get_hits());
        stun += times * one.get_stun();
        now += frames;
    }

    // Attacks until so much of the bar is gone or the time is up, to the end when the blade cannot get worse.
    // What is left of the wear, below 0 when a song took more.
    double blade_fight::attack(const int colour, double wear, const bool to_the_end) {
        const double price = to_the_end ? 0 : plans->frames_of_wear(colour, use);
        while (fight_frames - now > nothing && (to_the_end || wear > nothing)) {
            wear -= play_when_due(colour, 0);
            const double until = std::min({songs.next_end(now), fight_frames, next_recital(colour)});
            if (until - now <= nothing) {
                now = until; // the rounding left it just before the end of a song
                continue;
            }
            const chain& one = plans->plan_of(colour, songs.active_at(now), price).get_cycle();
            double times = (until - now) / one.get_frames();
            if (one.get_wear() > 0 && !to_the_end) {
                times = std::min(times, std::max(wear, 0.0) / one.get_wear());
            }
            strike(one, times);
            wear -= times * one.get_wear();
            attacking += times * one.get_frames();
        }
        return wear;
    }

    // down to that level, or as far as the time allows
    void blade_fight::use_up(const int level) {
        const blade_bar& bar = plans->get_bar();
        while (fight_frames - now > nothing && left - level > nothing) {
            const int colour = bar.colour_at(left);
            const int end = std::max(bar.end_of(colour), level);
            left = std::min(end + attack(colour, left - end, false), static_cast<double>(end));
        }
    }

    // without another whetstone
    void blade_fight::blunt() {
        const blade_bar& bar = plans->get_bar();
        for (int colour = bar.colour_at(left); colour > blade_bar::red && fight_frames - now > nothing; colour = bar.colour_at(left)) {
            left = std::min(bar.end_of(colour) + attack(colour, left - bar.end_of(colour), false), static_cast<double>(bar.end_of(colour)));
        }
        static_cast<void>(attack(blade_bar::red, 0, true));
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

    // false when the time is too short
    bool blade_fight::sharpen() {
        const blade_bar& bar = plans->get_bar();
        const auto sharp = [&] { return std::min<double>(bar.get_length(), std::max(left, 0.0) + plans->get_restored()); };
        const auto stop = [&]() -> const whetstone_stop& { return plans->stop_of(bar.colour_at(left), bar.colour_at(sharp()), songs.active_at(now)); };
        left -= play_when_due(bar.colour_at(left), stop().get_all_frames());
        const whetstone_stop& one = stop();
        if (fight_frames - now <= one.get_all_frames()) {
            return false;
        }
        strike(one.get_before(), 1);
        left -= one.get_before().get_wear();
        now += one.get_frames();
        left = sharp();
        strike(one.get_after(), 1);
        left -= one.get_after().get_wear();
        stopped += one.get_all_frames();
        sharpenings++;
        return true;
    }

    void blade_fight::run() {
        const int top = plans->get_top();
        if (const std::optional<chain>& opening = plans->plan_of(top, songs.active_at(now), plans->frames_of_wear(top, use)).get_opening()) {
            strike(*opening, 1);
            attacking += opening->get_frames();
            left -= opening->get_wear();
        }
        while (sharpenings < use.get_most()) {
            use_up(use.get_level());
            if (!sharpen()) {
                break;
            }
        }
        blunt();
    }
} // user_data
