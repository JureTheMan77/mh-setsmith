#include "fight_rows.h"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "common/sqlite_statement.h"
#include "search_session/attribute_name.h"

namespace user_data {
    namespace {
        using data_structures::weapon_class;

        constexpr int every_class = -1; // ANIMATION.CLASS
        constexpr int sharpening = 413; // ANIMATION.NUMBER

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
            common::sqlite_statement lengths = database.prepare("SELECT LENGTH FROM ANIMATION WHERE CLASS = ? AND NUMBER = ?");
            lengths.bind(1, every_class);
            lengths.bind(2, sharpening);
            if (lengths.step()) {
                out.emplace("sharpen.length", lengths.column_int(0));
            }
            return out;
        }

        std::map<weapon_class, std::vector<weapon_move>> read_moves(const common::sqlite_database& database) {
            std::map<int, std::vector<move_hit>> hits;
            common::sqlite_statement hit_rows = database.prepare("SELECT MOVE_ID, KIND, AT, POWER, FREEZE, SPIRIT, FACTOR FROM MOVE_HIT ORDER BY MOVE_ID, POSITION");
            while (hit_rows.step()) {
                hits[hit_rows.column_int(0)].emplace_back(kind_of(hit_rows.column_text(1)), hit_rows.column_int(2), hit_rows.column_int(3), hit_rows.column_int(4), hit_rows.column_int(5),
                                                          hit_rows.column_int(6));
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
        shot_book read_shots(const common::sqlite_database& database) {
            std::vector<ammo> kinds;
            common::sqlite_statement rows = database.prepare("SELECT ID, NAME, POWER, KIND, VALUE, BY_ATTACK, MOST_HITS, RICOCHETS, CARRIED, RECOIL, RELOAD, CRITICAL_DISTANCE, BLAST_POWER, BLAST_FIRE, BLASTS"
                                                             " FROM AMMO ORDER BY ID");
            while (rows.step()) {
                kinds.emplace_back(rows.column_int(0), rows.column_text(1), rows.column_int(2), rows.column_is_null(3) ? std::nullopt : std::optional(attribute_named(rows.column_text(3))),
                                   rows.column_int(4), rows.column_int(5) != 0, rows.column_int(6), rows.column_int(7) != 0, rows.column_is_null(8) ? std::nullopt : std::optional(rows.column_int(8)),
                                   rows.column_int(9), rows.column_int(10), rows.column_int(11) != 0, blast(rows.column_int(12), rows.column_int(13), rows.column_int(14)));
            }
            std::map<int, std::vector<arrow>> arrows;
            common::sqlite_statement arrow_rows = database.prepare("SELECT SHOT_KIND, POWER, MOST_HITS FROM ARROW ORDER BY SHOT_KIND, POSITION");
            while (arrow_rows.step()) {
                arrows[arrow_rows.column_int(0)].emplace_back(arrow_rows.column_int(1), arrow_rows.column_int(2));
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
        return {read_values(database), std::move(factors), read_moves(database), read_songs(database), read_shots(database)};
    }

    std::vector<target> read_monsters(const common::sqlite_database& database) {
        std::map<int, std::vector<target_part>> parts;
        common::sqlite_statement part_rows = database.prepare("SELECT MONSTER_ID, CUT, IMPACT, SHOT, FIRE, WATER, ICE, THUNDER, DRAGON FROM MONSTER_PART ORDER BY MONSTER_ID, POSITION");
        while (part_rows.step()) {
            parts[part_rows.column_int(0)].emplace_back(part_rows.column_int(1), part_rows.column_int(2), part_rows.column_int(3), part_rows.column_int(4), part_rows.column_int(5),
                                                        part_rows.column_int(6), part_rows.column_int(7), part_rows.column_int(8));
        }
        std::map<int, monster_poison> poisons;
        common::sqlite_statement poison_rows =
            database.prepare("SELECT MONSTER_ID, THRESHOLD, DRAIN_FRAMES, DRAIN, TICK_DAMAGE, LENGTH, TICK_FRAMES, GROWTH FROM MONSTER_POISON WHERE THRESHOLD > 0");
        while (poison_rows.step()) {
            poisons.emplace(poison_rows.column_int(0), monster_poison(poison_rows.column_int(1), poison_rows.column_int(2), poison_rows.column_int(3), poison_rows.column_int(4),
                                                                      poison_rows.column_int(5), poison_rows.column_int(6), poison_rows.column_int(7)));
        }
        std::vector<target> out;
        common::sqlite_statement rows = database.prepare("SELECT ID, NAME FROM MONSTER ORDER BY NAME");
        while (rows.step()) {
            const auto poison = poisons.find(rows.column_int(0));
            out.emplace_back(rows.column_text(1), std::move(parts[rows.column_int(0)]), poison != poisons.end() ? std::optional(poison->second) : std::nullopt);
        }
        return out;
    }
} // user_data
