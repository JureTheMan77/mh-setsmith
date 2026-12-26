#include "song_plan.h"

#include <algorithm>
#include <string>
#include <utility>

#include "class_plan.h"
#include "song_effects.h"
#include "threshold_ids.h"

namespace user_data {
    song_plan::song_plan(const attacker& weapon, const move_book& book, std::set<int> kept, const int most, const bool together) : kept(std::move(kept)), most(most), together(together) {
        const std::string expert = weapon.has(threshold_ids::flute_expert) ? "_expert" : "";
        for (const int effect : song_effects(weapon, book)) {
            const length one{book.get("song.length" + expert, effect), book.get("song.more" + expert, effect)};
            lengths.emplace(effect, one);
            ends.emplace(effect, one.full);
        }
    }

    std::set<int> song_plan::active_at(const double frame) const {
        std::set<int> out;
        for (const auto& [effect, end] : ends) {
            if (frame < end) {
                out.insert(effect);
            }
        }
        return out;
    }

    double song_plan::next_end(const double frame) const {
        double out = never;
        for (const auto& [effect, end] : ends) {
            if (end > frame) {
                out = std::min(out, end);
            }
        }
        return out;
    }

    std::set<int> song_plan::next_songs(const double frame) const {
        std::set<int> out;
        if (replays >= most) {
            return out;
        }
        double first = fight_frames;
        for (const int effect : kept) {
            const double end = ends.at(effect);
            if (end <= frame || end >= fight_frames) {
                continue;
            }
            if (!together && end < first) {
                out.clear();
            }
            if (together || end < first) {
                out.insert(effect);
            }
            first = std::min(first, end);
        }
        return out;
    }

    double song_plan::latest_start(const recital& songs) const {
        double out = never;
        for (const auto& [effect, sound] : songs.get_sounds()) {
            out = std::min(out, ends.at(effect) - sound);
        }
        return out;
    }

    void song_plan::play(const recital& songs, const double frame) {
        for (const auto& [effect, sound] : songs.get_sounds()) {
            const length& one = lengths.at(effect);
            double& end = ends.at(effect);
            // once it is over it has to be played twice, which the plan never does
            if (frame + sound <= end) {
                end = std::min(end + one.more, frame + sound + one.full);
            }
        }
        replays++;
        frames += songs.get_chain().get_frames();
    }
} // user_data
