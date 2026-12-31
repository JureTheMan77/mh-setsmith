#include "fight_rows.h"

#include <cstddef>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "common/sqlite_statement.h"
#include "search_session/attribute_name.h"

namespace user_data {
    namespace {
        using data_structures::weapon_class;

        // MOVE_HIT.KIND
        hit_kind kind_of(const std::string& text) {
            using enum hit_kind;
            static const std::map<std::string, hit_kind> kinds = {{"blade", blade}, {"shell", shell}, {"wyvern", wyvern}, {"reload", reload}};
            const auto found = kinds.find(text);
            if (found == kinds.end()) {
                throw std::runtime_error("The game data holds the unknown hit " + text);
            }
            return found->second;
        }

        std::map<std::string, double, std::less<>> read_values(const common::sqlite_database& database) {
            std::map<std::string, double, std::less<>> out;
            common::sqlite_statement values = database.prepare("SELECT NAME, VALUE FROM CODE_VALUE");
            while (values.step()) {
                out.emplace(values.column_text(0), values.column_double(1));
            }
            return out;
        }

        std::map<weapon_class, std::vector<weapon_move>> read_moves(const common::sqlite_database& database) {
            std::map<int, std::vector<move_hit>> hits;
            common::sqlite_statement hit_rows = database.prepare("SELECT MOVE_ID, KIND, AT, POWER, FREEZE, SPIRIT, FACTOR, WELL_TIMED, TOP, STUN FROM MOVE_HIT ORDER BY MOVE_ID, POSITION");
            while (hit_rows.step()) {
                hits[hit_rows.column_int(0)].emplace_back(kind_of(hit_rows.column_text(1)), hit_rows.column_int(2), hit_rows.column_int(3), hit_rows.column_int(4), hit_rows.column_int(5),
                                                          hit_rows.column_int(6), hit_rows.column_int(7) != 0, hit_rows.column_is_null(8) ? std::nullopt : std::optional(hit_rows.column_int(8)), hit_rows.column_int(9));
            }
            // a move is found by its place among those of the class
            std::map<int, std::size_t> places;
            std::map<int, std::size_t> counts;
            common::sqlite_statement ids = database.prepare("SELECT ID, CLASS FROM MOVE ORDER BY ID");
            while (ids.step()) {
                places.emplace(ids.column_int(0), counts[ids.column_int(1)]++);
            }
            std::map<int, std::vector<move_next>> next;
            common::sqlite_statement next_rows = database.prepare("SELECT MOVE_ID, NEXT_ID, AT, CHARGE, SPIRIT_FROM, SPIRIT_TO FROM MOVE_NEXT ORDER BY rowid");
            while (next_rows.step()) {
                next[next_rows.column_int(0)].emplace_back(places.at(next_rows.column_int(1)), next_rows.column_int(2), next_rows.column_int(3), next_rows.column_int(4), next_rows.column_int(5));
            }
            std::map<weapon_class, std::vector<weapon_move>> out;
            common::sqlite_statement rows = database.prepare("SELECT ID, CLASS, NAME, LABEL, SPIRIT, BOUNCES FROM MOVE ORDER BY ID");
            while (rows.step()) {
                const int id = rows.column_int(0);
                out[static_cast<weapon_class>(rows.column_int(1))].emplace_back(rows.column_text(2), rows.column_text(3), rows.column_int(4), rows.column_int(5) != 0, std::move(hits[id]),
                                                                                std::move(next[id]));
            }
            return out;
        }
    }

    namespace {
        std::vector<song> read_songs(const common::sqlite_database& database) {
            std::map<int, std::vector<int>> notes;
            common::sqlite_statement note_rows = database.prepare("SELECT SONG_ID, NOTE_ID FROM SONG_NOTES ORDER BY SONG_ID, POSITION");
            while (note_rows.step()) {
                notes[note_rows.column_int(0)].push_back(note_rows.column_int(1));
            }
            std::vector<song> out;
            common::sqlite_statement rows = database.prepare("SELECT ID, EFFECT, NAME FROM SONG ORDER BY ID");
            while (rows.step()) {
                out.emplace_back(rows.column_int(1), rows.column_text(2), std::move(notes[rows.column_int(0)]));
            }
            return out;
        }
    }

    namespace {
        using code_values = std::map<std::string, double, std::less<>>;

        // AMMO.FLIGHT
        flight_kind flight_named(const std::string& text) {
            using enum flight_kind;
            static const std::map<std::string, flight_kind> kinds = {{"ends", ends}, {"goes_through", goes_through}, {"bounces", bounces}, {"bursts", bursts}};
            const auto found = kinds.find(text);
            if (found == kinds.end()) {
                throw std::runtime_error("The game data holds the unknown flight " + text);
            }
            return found->second;
        }

        // FLIGHT, MOST_HITS, SPEED, SLOWED, the angle, RANGE_1 to 5, SPEED_SPREAD, FALL, FALL_SPREAD, FALL_AFTER, LIFT and SWAY from this column on
        flight flight_from(const common::sqlite_statement& row, const int column, const code_values& values, const bool turning) {
            constexpr int first_range = 5;
            constexpr int most_ranges = 5;
            constexpr int first_drift = first_range + most_ranges + 1;
            const auto drift = [&](const int place) { return row.column_double(column + first_drift + place); };
            const flight_kind kind = flight_named(row.column_text(column));
            std::vector<shot_range> ranges;
            for (int range = 0; range < most_ranges && !row.column_is_null(column + first_range + range); range++) {
                ranges.emplace_back(row.column_int(column + first_range + range), values.at("shot.distance." + std::to_string(range)));
            }
            std::vector<double> radii;
            if (kind == flight_kind::bursts) {
                for (int swell = 0; swell < row.column_int(column + 1); swell++) {
                    radii.push_back(values.at("pellet.radius." + std::to_string(swell)));
                }
            }
            else {
                radii.push_back(values.at("shot.radius"));
            }
            return {kind, row.column_int(column + 1), row.column_double(column + 2), row.column_double(column + 3), row.column_double(column + 4), std::move(ranges), std::move(radii),
                    row.column_double(column + first_range + most_ranges),
                    // 0x09B6CD24 leaves the lift and the sway of Pellet S out
                    {drift(0), drift(1), row.column_int(column + first_drift + 2), kind == flight_kind::bursts ? 0 : drift(3), kind == flight_kind::bursts ? 0 : drift(4), turning}};
        }

        // BLAST_POWER, BLAST_FIRE, BLASTS and BLAST_RADIUS from this column on, more than one explosion are bombs that fly off
        blast blast_from(const common::sqlite_statement& row, const int column, const int stun, const code_values& values) {
            std::optional<bomb_flight> bombs;
            if (row.column_int(column + 2) > 1) {
                constexpr int clock = 2; // units in a frame
                bombs.emplace(values.at("bomb.speed"), values.at("bomb.speed_spread"), values.at("bomb.up"), values.at("bomb.fall"), values.at("bomb.fall_spread"),
                              static_cast<int>(values.at("bomb.waits")) / clock, values.at("bomb.radius"));
            }
            return {row.column_int(column), row.column_int(column + 1), row.column_int(column + 2), row.column_double(column + 3), row.column_int(stun), bombs};
        }

        shot_book read_shots(const common::sqlite_database& database, const code_values& values) {
            std::vector<ammo> kinds;
            common::sqlite_statement rows = database.prepare("SELECT ID, NAME, POWER, KIND, VALUE, BY_ATTACK, CARRIED, RECOIL, RELOAD, BLAST_POWER, BLAST_FIRE, BLASTS, BLAST_RADIUS,"
                                                             " FLIGHT, MOST_HITS, SPEED, SLOWED, 0, RANGE_1, RANGE_2, RANGE_3, RANGE_4, RANGE_5, SPEED_SPREAD, FALL, FALL_SPREAD, FALL_AFTER, LIFT, SWAY, BLAST_STUN FROM AMMO ORDER BY ID");
            while (rows.step()) {
                kinds.emplace_back(rows.column_int(0), rows.column_text(1), rows.column_int(2), rows.column_is_null(3) ? std::nullopt : std::optional(attribute_named(rows.column_text(3))),
                                   rows.column_int(4), rows.column_int(5) != 0, flight_from(rows, 13, values, true), rows.column_is_null(6) ? std::nullopt : std::optional(rows.column_int(6)),
                                   rows.column_int(7), rows.column_int(8), blast_from(rows, 9, 29, values));
            }
            std::map<int, std::vector<arrow>> arrows;
            common::sqlite_statement arrow_rows =
                database.prepare("SELECT SHOT_KIND, POWER, FLIGHT, MOST_HITS, SPEED, SLOWED, ANGLE, RANGE_1, RANGE_2, RANGE_3, RANGE_4, RANGE_5, SPEED_SPREAD, FALL, FALL_SPREAD, FALL_AFTER, LIFT, SWAY FROM ARROW ORDER BY SHOT_KIND, POSITION");
            while (arrow_rows.step()) {
                arrows[arrow_rows.column_int(0)].emplace_back(arrow_rows.column_int(1), flight_from(arrow_rows, 2, values, false));
            }
            std::map<int, int> poison;
            common::sqlite_statement poison_rows = database.prepare("SELECT SHOT_KIND, VALUE FROM ARROW_POISON");
            while (poison_rows.step()) {
                poison.emplace(poison_rows.column_int(0), poison_rows.column_int(1));
            }
            return {std::move(kinds), std::move(arrows), std::move(poison)};
        }
    }

    move_book read_move_book(const common::sqlite_database& database) {
        std::map<weapon_class, class_factor> factors;
        common::sqlite_statement rows = database.prepare("SELECT CLASS, CUT, IMPACT FROM CLASS_FACTOR");
        while (rows.step()) {
            factors.emplace(static_cast<weapon_class>(rows.column_int(0)), class_factor(rows.column_int(1), rows.column_int(2)));
        }
        std::map<std::string, double, std::less<>> values = read_values(database);
        shot_book shots = read_shots(database, values);
        return {std::move(values), std::move(factors), read_moves(database), read_songs(database), std::move(shots)};
    }

    namespace {
        constexpr int nothing_broken = -1;

        // MONSTER_STANCE.PHASE
        enum class stance_phase { calm, rage, reaction, paralysed, stunned, asleep };

        // of a monster and either way to fight, by the phase and the part that ran out
        using stance_groups = std::map<std::pair<int, bool>, std::map<std::pair<stance_phase, int>, std::vector<body_stance>>>;

        stance_groups read_stances(const common::sqlite_database& database) {
            constexpr int first_low = 7;
            constexpr int most_parts = 7;
            stance_groups out;
            common::sqlite_statement rows = database.prepare("SELECT MONSTER_ID, HARD, PHASE, BROKEN, NEAR, FRAMES, sum(FRAMES) OVER (PARTITION BY MONSTER_ID, HARD, PHASE, BROKEN), LOW_0, LOW_1, LOW_2, LOW_3, LOW_4, LOW_5, LOW_6"
                                                             " FROM MONSTER_STANCE ORDER BY MONSTER_ID, HARD, PHASE, BROKEN, POSITION");
            while (rows.step()) {
                std::vector<std::optional<int>> low;
                for (int part = 0; part < most_parts; part++) {
                    low.push_back(rows.column_is_null(first_low + part) ? std::nullopt : std::optional(rows.column_int(first_low + part)));
                }
                out[{rows.column_int(0), rows.column_int(1) != 0}][{static_cast<stance_phase>(rows.column_int(2)), rows.column_int(3)}].emplace_back(rows.column_double(5) / rows.column_double(6), rows.column_int(4) != 0, std::move(low));
            }
            return out;
        }

        // of a monster and either way to fight
        using attack_groups = std::map<std::pair<int, bool>, attack_contacts>;

        attack_groups read_attacks(const common::sqlite_database& database) {
            attack_groups out;
            common::sqlite_statement rows = database.prepare("SELECT MONSTER_ID, HARD, ENRAGED, FAR, PART, KIND, PUSH, NEEDS_GUARD_INC, FRAMES, AWAY, COUNT, MIGHT FROM MONSTER_ATTACK ORDER BY MONSTER_ID, HARD, ENRAGED, FAR, PART, POSITION");
            while (rows.step()) {
                const attack_place place(rows.column_int(2) != 0, rows.column_int(3) != 0, static_cast<std::size_t>(rows.column_int(4)));
                out[{rows.column_int(0), rows.column_int(1) != 0}][place].emplace_back(rows.column_int(5), rows.column_int(6), rows.column_int(7) != 0, rows.column_double(8),
                                                                                       rows.column_is_null(9) ? std::nullopt : std::optional(rows.column_double(9)), rows.column_double(10), rows.column_double(11));
            }
            return out;
        }

        std::map<int, std::vector<rank_effect>> read_ranks(const common::sqlite_database& database, const code_values& values) {
            const stance_groups stances = read_stances(database);
            const attack_groups attacks = read_attacks(database);
            std::map<int, std::vector<part_break>> breaks;
            common::sqlite_statement break_rows = database.prepare("SELECT MONSTER_ID, PART, HEALTH, FRAMES FROM MONSTER_BREAK ORDER BY MONSTER_ID, PART");
            while (break_rows.step()) {
                const int part = break_rows.column_int(1);
                breaks[break_rows.column_int(0)].emplace_back(static_cast<std::size_t>(part), break_rows.column_int(2), break_rows.column_int(3), stances.at({break_rows.column_int(0), false}).at({stance_phase::reaction, part}));
            }
            std::map<std::pair<int, bool>, std::shared_ptr<const body_motion>> motions;
            for (const auto& [key, groups] : stances) {
                // some monsters fight the same way in the hard quests, all of them lie the same way
                const int monster = key.first;
                const auto stances_of = [&](const stance_phase phase) -> const std::vector<body_stance>* {
                    for (const auto* from : {&groups, &stances.at({monster, false})}) {
                        if (const auto found = from->find({phase, nothing_broken}); found != from->end()) {
                            return &found->second;
                        }
                    }
                    return nullptr;
                };
                std::map<fight_phase, std::vector<body_stance>> others;
                for (const auto& [from, to] : {std::pair(stance_phase::rage, fight_phase::rage), std::pair(stance_phase::paralysed, fight_phase::paralysed), std::pair(stance_phase::stunned, fight_phase::stunned), std::pair(stance_phase::asleep, fight_phase::asleep)}) {
                    if (const std::vector<body_stance>* found = stances_of(from)) {
                        others.emplace(to, *found);
                    }
                }
                const std::vector<body_stance>* calm = stances_of(stance_phase::calm);
                if (calm == nullptr) {
                    throw std::runtime_error(std::format("Monster {} never fights", monster));
                }
                // measured in the same fight as the stances
                attack_contacts reaching;
                for (const bool enraged : {false, true}) {
                    const std::pair phase(enraged ? stance_phase::rage : stance_phase::calm, nothing_broken);
                    const auto found = attacks.find({monster, key.second && groups.contains(phase)});
                    if (found == attacks.end()) {
                        continue;
                    }
                    for (const auto& [place, contacts] : found->second) {
                        if (place.enraged == enraged) {
                            reaching.emplace(place, contacts);
                        }
                    }
                }
                motions.emplace(key, std::make_shared<const body_motion>(body_motion(*calm, breaks[monster], std::move(others)).with_attacks(std::move(reaching))));
            }
            std::map<int, std::vector<rank_effect>> out;
            common::sqlite_statement rows = database.prepare("SELECT MONSTER_ID, RANK, DAMAGE, PART_HEALTH, HARD, HEALTH, QUEST_FRAMES, ATTACK FROM MONSTER_RANK ORDER BY MONSTER_ID, RANK");
            while (rows.step()) {
                const int monster = rows.column_int(0);
                // some fight the same way in the hard quests
                const auto motion_of = [&](const bool hard) {
                    const auto found = motions.find({monster, hard});
                    return found != motions.end() ? found->second : nullptr;
                };
                std::shared_ptr<const body_motion> motion = motion_of(rows.column_int(4) != 0);
                if (motion == nullptr) {
                    motion = motion_of(false);
                }
                // not known before its fights
                if (motion == nullptr) {
                    motion = std::make_shared<const body_motion>();
                }
                out[monster].emplace_back(static_cast<hunt_rank>(rows.column_int(1)), rows.column_double(2), rows.column_double(3), std::move(motion));
                const int growths = static_cast<int>(values.at(rows.column_int(4) != 0 ? "status.growths_hard" : "status.growths"));
                out[monster].back() = out[monster].back().with_health(rows.column_int(5), rows.column_int(6), growths).with_attack(rows.column_double(7));
            }
            return out;
        }

        status_kind status_named(const std::string_view name) {
            if (name == "paralysis") {
                return status_kind::paralysis;
            }
            if (name == "stun") {
                return status_kind::stun;
            }
            if (name == "sleep") {
                return status_kind::sleep;
            }
            throw std::runtime_error(std::format("MONSTER_STATUS has an unknown status {}", name));
        }

        std::map<int, std::vector<monster_status>> read_statuses(const common::sqlite_database& database) {
            std::map<int, std::vector<monster_status>> out;
            common::sqlite_statement rows = database.prepare("SELECT MONSTER_ID, STATUS, THRESHOLD, DRAIN_FRAMES, DRAIN, GROWTH, LENGTH, RAISED FROM MONSTER_STATUS ORDER BY MONSTER_ID, STATUS");
            while (rows.step()) {
                out[rows.column_int(0)].emplace_back(status_named(rows.column_text(1)), rows.column_int(2), rows.column_int(3), rows.column_int(4), rows.column_int(5), rows.column_double(6), rows.column_double(7));
            }
            return out;
        }

        std::map<int, monster_rage> read_rages(const common::sqlite_database& database) {
            constexpr int first_factor = 4;
            std::map<int, monster_rage> out;
            common::sqlite_statement rows = database.prepare("SELECT MONSTER_ID, THRESHOLD, LENGTH, DEFENCE, FACTOR_0, FACTOR_1, FACTOR_2, FACTOR_3, FACTOR_4, FACTOR_5, FACTOR_6, FACTOR_7, FACTOR_8, FACTOR_9, FACTOR_10, ATTACK FROM MONSTER_RAGE");
            while (rows.step()) {
                monster_rage::factor_list factors{};
                for (std::size_t step = 0; step < factors.size(); step++) {
                    factors.at(step) = rows.column_double(first_factor + static_cast<int>(step));
                }
                out.emplace(rows.column_int(0), monster_rage(rows.column_int(1), rows.column_int(2), rows.column_double(3), factors, rows.column_double(first_factor + static_cast<int>(factors.size()))));
            }
            return out;
        }
    }

    std::vector<target> read_monsters(const common::sqlite_database& database) {
        std::set<int> simulated;
        common::sqlite_statement fight_rows = database.prepare("SELECT MONSTER_ID FROM MONSTER_FIGHT");
        while (fight_rows.step()) {
            simulated.insert(fight_rows.column_int(0));
        }
        std::map<int, std::vector<target_part>> parts;
        common::sqlite_statement part_rows = database.prepare("SELECT MONSTER_ID, CUT, IMPACT, SHOT, FIRE, WATER, ICE, THUNDER, DRAGON, STUN FROM MONSTER_PART ORDER BY MONSTER_ID, POSITION");
        while (part_rows.step()) {
            parts[part_rows.column_int(0)].emplace_back(part_rows.column_int(1), part_rows.column_int(2), part_rows.column_int(3), part_rows.column_int(4), part_rows.column_int(5),
                                                        part_rows.column_int(6), part_rows.column_int(7), part_rows.column_int(8));
            parts[part_rows.column_int(0)].back() = parts[part_rows.column_int(0)].back().with_stun(part_rows.column_int(9));
        }
        std::map<int, monster_poison> poisons;
        common::sqlite_statement poison_rows =
            database.prepare("SELECT MONSTER_ID, THRESHOLD, DRAIN_FRAMES, DRAIN, TICK_DAMAGE, LENGTH, TICK_FRAMES, GROWTH FROM MONSTER_POISON WHERE THRESHOLD > 0");
        while (poison_rows.step()) {
            poisons.emplace(poison_rows.column_int(0), monster_poison(poison_rows.column_int(1), poison_rows.column_int(2), poison_rows.column_int(3), poison_rows.column_int(4),
                                                                      poison_rows.column_int(5), poison_rows.column_int(6), poison_rows.column_int(7)));
        }
        std::map<int, std::vector<body_sphere>> bodies;
        common::sqlite_statement body_rows = database.prepare("SELECT MONSTER_ID, PART, RADIUS, FROM_X, FROM_Y, FROM_Z, TO_X, TO_Y, TO_Z, COUNTED FROM MONSTER_BODY ORDER BY MONSTER_ID, POSITION");
        while (body_rows.step()) {
            const auto point_from = [&](const int column) { return point{body_rows.column_double(column), body_rows.column_double(column + 1), body_rows.column_double(column + 2)}; };
            bodies[body_rows.column_int(0)].emplace_back(body_rows.column_int(1), body_rows.column_double(2), point_from(3), point_from(6), body_rows.column_int(9));
        }
        std::map<int, std::vector<rank_effect>> ranks = read_ranks(database, read_values(database));
        std::map<int, std::vector<monster_status>> statuses = read_statuses(database);
        const std::map<int, monster_rage> rages = read_rages(database);
        std::vector<target> out;
        common::sqlite_statement rows = database.prepare("SELECT ID, NAME, ICON FROM MONSTER ORDER BY NAME");
        while (rows.step()) {
            const auto poison = poisons.find(rows.column_int(0));
            out.emplace_back(rows.column_text(1), std::move(parts[rows.column_int(0)]), poison != poisons.end() ? std::optional(poison->second) : std::nullopt,
                             rows.column_int(2), std::move(bodies[rows.column_int(0)]), std::move(ranks[rows.column_int(0)]));
            const auto rage = rages.find(rows.column_int(0));
            out.back() = out.back().with_statuses(std::move(statuses[rows.column_int(0)]), rage != rages.end() ? std::optional(rage->second) : std::nullopt).with_body_parts(body_parts_of(rows.column_int(0)));
            if (!simulated.contains(rows.column_int(0))) {
                out.back() = out.back().without_fights();
            }
        }
        return out;
    }
} // user_data
