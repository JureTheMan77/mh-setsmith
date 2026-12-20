//
// Sets up the mhfu database from the game itself.
//
// The program finds the ISO of the game, reads every value out of it and writes a fresh SQLite
// file with the structure and the rows. With --sql it prints the statements instead of running them.
//
// The canonical names in the database are the names the game prints. Before 2026-08-04 they were
// the names of the fan translation that came before the official one, so a list of wanted skills
// written against the old names has to be rewritten.
//

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <ostream>
#include <print>
#include <string>
#include <utility>
#include <vector>

#include "common/database_location.h"
#include "common/string_tools.h"
#include "game/game_data.h"
#include "import/importer.h"
#include "sql/database.h"

#ifndef MHFU_PROJECT_DIR
// fallback for builds without the CMake definition
#define MHFU_PROJECT_DIR "."
#endif

namespace {
    struct options {
        std::string iso;
        // empty means SETSMITH_DB or the default file, the same as the searcher reads
        std::string db;
        bool print_sql = false;
        bool dump_pieces = false;
    };

    void print_usage(const char* program) {
        std::print(std::cerr,
                   "Usage: {} [options]\n\n"
                   "Reads the game and writes the mhfu database, a SQLite file with the structure of\n"
                   "db/schema.sql. An existing file is replaced only when the whole run succeeds.\n\n"
                   "  --iso=<path>       ISO of the game, by default looked for beside the project\n"
                   "  --sql              print the statements instead of running them\n"
                   "  --db=<path>        the file to write, otherwise the {} environment variable,\n"
                   "                     otherwise {} in the current directory\n"
                   "  --dump-pieces      print the values of every armor piece as a tsv and stop\n"
                   "  --help\n\n"
                   "The structure is built into the program.\n",
                   program, common::database_location::variable(), common::database_location::default_file());
    }

    // the value after "=" or in the next argument, so --db=x works as in the searcher
    std::string option_value(const int argc, char** argv, int& index, const std::string& name, const std::optional<std::string>& attached) {
        if (attached.has_value()) {
            if (attached->empty()) {
                throw std::runtime_error(name + " needs a value");
            }
            return attached.value();
        }
        if (index + 1 >= argc) {
            throw std::runtime_error(name + " needs a value");
        }
        return argv[++index];
    }

    options parse(const int argc, char** argv, bool& stop) {
        options parsed;
        for (int index = 1; index < argc; index++) {
            const std::string argument = argv[index];
            const auto [name, attached] = util::string_tools::split_option(argument);
            if (argument == "--help" || argument == "-h") {
                print_usage(argv[0]);
                stop = true;
                return parsed;
            }
            else if (name == "--iso") parsed.iso = option_value(argc, argv, index, name, attached);
            else if (name == "--db") parsed.db = option_value(argc, argv, index, name, attached);
            else if (argument == "--sql") parsed.print_sql = true;
            else if (argument == "--dump-pieces") parsed.dump_pieces = true;
            else {
                throw std::runtime_error("Unknown option: " + argument);
            }
        }
        return parsed;
    }

    bool is_iso(const std::filesystem::path& path) {
        return util::string_tools::to_lower_ascii(util::string_tools::path_text(path.extension())) == ".iso";
    }

    // The ISO is far too big for the repository, so git ignores it. It is looked for in this directory,
    // in the root of the repository and beside the searcher, which is where it has always been.
    std::filesystem::path find_iso() {
        const char* from_environment = std::getenv("SETSMITH_ISO");
        if (from_environment != nullptr) {
            return from_environment;
        }
        const std::filesystem::path project = MHFU_PROJECT_DIR;
        const std::vector<std::filesystem::path> candidates = {
            project, project.parent_path(), project.parent_path() / "set-search", std::filesystem::current_path()
        };
        for (const std::filesystem::path& directory : candidates) {
            if (!std::filesystem::is_directory(directory)) {
                continue;
            }
            std::vector<std::filesystem::path> found;
            for (const auto& entry : std::filesystem::directory_iterator(directory)) {
                if (entry.is_regular_file() && is_iso(entry.path())) {
                    found.push_back(entry.path());
                }
            }
            if (found.size() == 1) {
                return found.front();
            }
            if (found.size() > 1) {
                std::string all;
                for (const std::filesystem::path& one : found) {
                    all += "\n  " + util::string_tools::path_text(one);
                }
                throw std::runtime_error("There is more than one ISO in " + util::string_tools::path_text(directory) + ", pass the right one with --iso:" + all);
            }
        }
        throw std::runtime_error("Found no ISO of the game beside the project, pass it with --iso or set SETSMITH_ISO");
    }

    void dump_pieces(const game::data& from_game) {
        std::print(std::cout, "type\tindex\tname\tdefence\tslots\trarity\tfire\twater\tthunder\tdragon\tice\tmale\tfemale\tblademaster\tgunner");
        for (int number = 1; number <= 5; number++) {
            std::print(std::cout, "\tskill_{}", number);
        }
        std::println(std::cout);
        for (const game::piece& piece : from_game.pieces) {
            // the flags as 1 and 0, as the stream printed them
            std::print(std::cout, "{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{:d}\t{:d}\t{:d}\t{:d}", std::to_underlying(piece.type), piece.index, piece.name, piece.defence, piece.slots, piece.rarity,
                       piece.fire, piece.water, piece.thunder, piece.dragon, piece.ice, piece.male, piece.female, piece.blademaster, piece.gunner);
            for (size_t slot = 0; slot < 5; slot++) {
                std::print(std::cout, "\t");
                if (slot < piece.skills.size()) {
                    const game::skill_points& skill = piece.skills.at(slot);
                    std::print(std::cout, "{}={}{}", from_game.skill(skill.skill_number), skill.points > 0 ? "+" : "", skill.points);
                }
            }
            std::println(std::cout);
        }
    }
}

int main(const int argc, char** argv) {
    std::ios::sync_with_stdio(false);
    try {
        bool stop = false;
        options chosen = parse(argc, argv, stop);
        if (stop) {
            return 0;
        }

        const std::filesystem::path iso_path = chosen.iso.empty() ? find_iso() : std::filesystem::path(chosen.iso);
        if (chosen.dump_pieces) {
            dump_pieces(importer::read_game(iso_path, std::cerr));
            return 0;
        }
        if (chosen.print_sql) {
            const importer::statements built = importer::build_statements(importer::read_game(iso_path, std::cerr));
            std::print(std::cout, "{}", output::script(built.get_structure(), built.get_rows()));
            for (const std::string& line : built.get_notes()) {
                std::println(std::cerr, "{}", line);
            }
            return 0;
        }
        const std::filesystem::path database = common::database_location::resolve(chosen.db, std::getenv(common::database_location::variable().c_str()));
        importer::import_game(iso_path, database, std::cerr);
        return 0;
    }
    catch (const std::exception& exception) {
        std::println(std::cerr, "Error: {}", exception.what());
        return 1;
    }
}
