#include "recital.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "blade_steps.h"
#include "song_effects.h"

namespace user_data {
    namespace {
        constexpr double units_in_frame = 2;

        // the moves of a recital with what they do to the part
        class stage {
        private:
            const std::vector<weapon_move>& moves;
            const std::vector<move_edge> steps;
            const move_book& book;

            [[nodiscard]] std::size_t place_of(const std::string_view name) const {
                const auto found = std::ranges::find(moves, name, &weapon_move::get_name);
                if (found == moves.end()) {
                    throw std::out_of_range(std::format("The game data has no move {}", name));
                }
                return static_cast<std::size_t>(found - moves.begin());
            }

            // from the end of an attack to the idle stance, where a recital begins
            [[nodiscard]] double frames_to_stand() const {
                const std::size_t idle = place_of("idle");
                int least = std::numeric_limits<int>::max();
                for (const move_next& first : moves.at(idle).get_next()) {
                    const std::vector<move_next>& next = moves.at(first.get_to()).get_next();
                    const auto end = std::ranges::find(next, idle, &move_next::get_to);
                    if (end == next.end()) {
                        continue;
                    }
                    for (const move_next& other : next) {
                        if (other.get_at() < end->get_at() && moves.at(other.get_to()).get_name() != "dodge") {
                            least = std::min(least, end->get_at() - other.get_at());
                        }
                    }
                }
                return least < std::numeric_limits<int>::max() ? least / units_in_frame : 0;
            }

            // out of the swing before it, which another attack would let go on for longer
            [[nodiscard]] double frames_to_quick() const {
                const std::size_t quick = place_of("quick_recital");
                int least = std::numeric_limits<int>::max();
                for (const weapon_move& swing : moves) {
                    const auto begins = std::ranges::find(swing.get_next(), quick, &move_next::get_to);
                    if (begins == swing.get_next().end()) {
                        continue;
                    }
                    for (const move_next& other : swing.get_next()) {
                        const std::string& name = moves.at(other.get_to()).get_name();
                        if (other.get_to() != quick && name != "dodge" && name != "idle") {
                            least = std::min(least, begins->get_at() - other.get_at());
                        }
                    }
                }
                return least < std::numeric_limits<int>::max() ? least / units_in_frame : 0;
            }

            // the move up to the next one
            [[nodiscard]] chain part_of(const std::string_view name, const std::string_view following) const {
                const std::size_t from = place_of(name);
                const std::size_t to = place_of(following);
                const auto found = std::ranges::find_if(steps, [&](const move_edge& one) { return one.get_from() == from && one.get_to() == to; });
                if (found != steps.end()) {
                    return {{}, found->get_frames(), found->get_damage(), found->get_wear(), 0, false, found->get_hits()};
                }
                const auto next = std::ranges::find(moves.at(from).get_next(), to, &move_next::get_to);
                if (next == moves.at(from).get_next().end()) {
                    throw std::out_of_range(std::format("{} does not follow {}", following, name));
                }
                return pause(next->get_at() / units_in_frame);
            }

        public:
            stage(const attacker& weapon, const target_part& part, const int colour, const move_book& book)
                : moves(book.moves_of(weapon.get_class())), steps(blade_steps(weapon, part, colour, book)), book(book) {
            }

            [[nodiscard]] static chain pause(const double frames) {
                return {{}, frames, {}, 0, 0, false};
            }

            // after gets the frame every note sounds in
            [[nodiscard]] chain play(const std::vector<int>& stances, const bool quick, std::vector<double>& after) const {
                const chain begins = quick ? part_of("quick_recital", "leave_3") : part_of("recital", "leave_1");
                chain out = pause(quick ? frames_to_quick() : frames_to_stand()).followed_by(begins);
                int stance = quick ? 3 : 1;
                bool fresh = true;
                if (quick && stances.front() == stance) {
                    // the time to the first note runs from the start of the recital
                    out = out.followed_by(pause(-std::min(begins.get_frames(), book.get("song.first_note"))));
                }
                for (const int wanted : stances) {
                    if (wanted != stance) {
                        out = out.followed_by(part_of(std::format("swing_{}_to_{}", stance, wanted), std::format("leave_{}", wanted)));
                        stance = wanted;
                        fresh = true;
                    }
                    out = out.followed_by(pause(book.get(fresh ? "song.first_note" : "song.next_note")));
                    fresh = false;
                    after.push_back(out.get_frames());
                }
                return out.followed_by(part_of(std::format("leave_{}", stance), "right"));
            }
        };

        // the notes of all the songs, the end of one can be the start of the next
        std::vector<int> joined(const std::vector<const song*>& songs, std::map<int, std::size_t>& lasts) {
            std::vector<int> out;
            for (const song* one : songs) {
                const std::vector<int>& notes = one->get_notes();
                std::size_t shared = std::min(out.size(), notes.size());
                while (!std::equal(out.end() - static_cast<std::ptrdiff_t>(shared), out.end(), notes.begin(), notes.begin() + static_cast<std::ptrdiff_t>(shared))) {
                    shared--;
                }
                out.insert(out.end(), notes.begin() + static_cast<std::ptrdiff_t>(shared), notes.end());
                lasts[one->get_effect()] = out.size() - 1;
            }
            return out;
        }
    }

    recital play_songs(const attacker& weapon, const target_part& part, const int colour, const move_book& book, const std::set<int>& effects) {
        std::vector<const song*> songs;
        for (const song& one : book.get_songs()) {
            if (effects.contains(one.get_effect()) && can_play(weapon.get_notes(), one)) {
                songs.push_back(&one);
            }
        }
        if (songs.size() != effects.size()) {
            throw std::invalid_argument("the horn cannot play the songs");
        }
        const stage place(weapon, part, colour, book);
        std::optional<recital> best;
        std::ranges::sort(songs);
        do {
            std::map<int, std::size_t> lasts;
            std::vector<int> stances;
            for (const int note : joined(songs, lasts)) {
                stances.push_back(static_cast<int>(std::ranges::find(weapon.get_notes(), note) - weapon.get_notes().begin()) + 1);
            }
            for (const bool quick : {false, true}) {
                std::vector<double> after;
                const chain played = place.play(stances, quick, after);
                if (!best || played.get_frames() < best->get_chain().get_frames()) {
                    std::map<int, double> sounds;
                    for (const auto& [effect, last] : lasts) {
                        sounds.emplace(effect, after.at(last));
                    }
                    best = recital(played, std::move(sounds));
                }
            }
        } while (std::ranges::next_permutation(songs).found);
        return *best;
    }
} // user_data
