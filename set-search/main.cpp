#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <ostream>
#include <print>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "cli/argument_parser.h"
#include "common/database_location.h"
#include "common/sqlite_database.h"
#include "db/controller.h"
#include "search_logic/console_listener.h"
#include "search_logic/exclusion_filter.h"
#include "search_logic/result_text.h"
#include "search_logic/search.h"
#include "search_logic/search_rules.h"
#include "common/string_tools.h"

namespace {
    // threshold names contain characters that are not valid in a file name, for example "PierceS/PierceBow Up"
    std::string to_file_name(const std::string& name) {
        std::string file_name = name;
        std::replace_if(file_name.begin(), file_name.end(), [](const char character) {
            return character == '/' || character == '\\';
        }, '_');
        return file_name;
    }

    std::ofstream open_for_writing(const std::filesystem::path& path) {
        std::ofstream file(path);
        if (!file) {
            throw std::runtime_error("Cannot write to file: " + util::string_tools::path_text(path));
        }
        return file;
    }

    // a misspelled or renamed name would otherwise match nothing and the search would quietly do something else
    void reject_unknown_names(const std::string& what, const std::vector<std::string>& unknown) {
        if (unknown.empty()) {
            return;
        }
        std::string message = "The database knows no " + what + " named:";
        for (const std::string& name : unknown) {
            message += "\n  " + name;
        }
        // the game names replaced the old ones on 2026-08-04, for example Survival became Guts and Concentration became Focus
        message += "\nThe names are the ones the game prints.";
        throw std::runtime_error(message);
    }

    // read only, so a missing file is reported and never created
    std::tuple<data_structures::game_data, data_structures::recipe_book, data_structures::weapon_tree> load(const std::filesystem::path& file) {
        const std::string hint = "\nThe file is written by setsmith-import --db=" + util::string_tools::path_text(file) + ".";
        if (!std::filesystem::is_regular_file(file)) {
            throw std::runtime_error("No game data at " + util::string_tools::path_text(file) + hint);
        }
        try {
            const auto start = std::chrono::steady_clock::now();
            const common::sqlite_database database = common::sqlite_database::open_read_only(file);
            db::controller::require_current_schema(database);
            data_structures::game_data data = db::controller::load_game_data(database);
            data_structures::recipe_book recipes = db::controller::load_recipe_book(database);
            // the command line only finds weapons by name, the Felyne's stage does not matter there
            data_structures::weapon_tree weapons = db::controller::load_weapon_tree(database, db::controller::highest_felyne_stage);
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
            std::println(std::cerr, "Loaded game data in {} ms", elapsed.count());
            return {std::move(data), std::move(recipes), std::move(weapons)};
        }
        catch (const std::exception& error) {
            throw std::runtime_error("Cannot read the game data from " + util::string_tools::path_text(file) + ": " + error.what() + hint);
        }
    }

    // a named weapon decides the style and the slots, bows and bowguns are for gunners
    cli::options with_named_weapon(const cli::options& parsed, const data_structures::weapon_tree& weapons) {
        if (!parsed.get_weapon_name().has_value()) {
            return parsed;
        }
        const std::optional<data_structures::weapon> found = weapons.find(parsed.get_weapon_name().value());
        if (!found.has_value()) {
            reject_unknown_names("weapon", {parsed.get_weapon_name().value()});
        }
        return parsed.with_weapon(found.value());
    }

    std::string from_environment(const std::string& variable) {
        const char* value = std::getenv(variable.c_str());
        return value != nullptr ? value : "";
    }
}

int main(const int argument_count, char** arguments) {
    // the search prints a lot, no need to stay in sync with C streams
    std::ios::sync_with_stdio(false);

    std::optional<cli::options> parsed;
    try {
        // the database file may come from the environment, the option wins over it
        parsed = cli::argument_parser::parse(std::vector<std::string>(arguments + 1, arguments + argument_count),
                                            from_environment(common::database_location::variable()));
    }
    catch (const cli::usage_error& error) {
        std::print(std::cerr, "Error: {}\n\n{}", error.what(), cli::argument_parser::usage_text());
        return 1;
    }
    if (!parsed.has_value()) {
        std::print(std::cout, "{}", cli::argument_parser::usage_text());
        return 0;
    }
    try {
        const auto [all_data, recipes, weapons] = load(parsed->get_database_file());
        const cli::options options = with_named_weapon(parsed.value(), weapons);

        const std::vector<std::string>& desired_skill_thresholds = options.get_desired_skill_thresholds();
        const data_structures::exclusions& excluded = options.get_exclusions();
        reject_unknown_names("skill threshold", all_data.unknown_threshold_names(desired_skill_thresholds));
        search_logic::reject_both_signs(all_data, desired_skill_thresholds);
        reject_unknown_names("armor piece", all_data.unknown_piece_names(excluded.get_piece_names()));
        reject_unknown_names("decoration", all_data.unknown_decoration_names(excluded.get_decoration_names()));
        reject_unknown_names("item", recipes.unknown_item_names(excluded.get_material_names()));
        const data_structures::game_data data = search_logic::apply_exclusions(all_data, recipes, excluded);
        // one stream for all of the standard output, the listener writes to std::cout as well
        std::println(std::cout, "{}", options.describe());
        std::cout.flush();

        // the found sets and the work go to the standard output
        search_logic::console_listener listener(std::cout);
        search_logic::search_result search_result = search_logic::search::find_solutions(data, options.get_request(), options.get_threads(), listener);

        std::println(std::cout, "\n\n\nSolutions: {}", search_result.get_sets().size());
        std::cout.flush();

        std::ofstream solutions_file = open_for_writing("solutions.txt");
        for (const std::string& set : search_logic::set_texts(search_result.get_sets(), data)) {
            solutions_file << set << "\n";
        }
        solutions_file << "\nSTATISTICS\n";
        std::println(solutions_file, "Armor sets in search space: {}", search_result.get_search_space_size());
        for (const std::string& skill_points : search_logic::skill_point_lines(search_result.get_sets(), data)) {
            solutions_file << skill_points << "\n";
        }
        solutions_file.close();

        if (options.wants_extra_skills() && !search_result.get_sets().empty()) {
            std::filesystem::remove_all("extra");
            std::filesystem::create_directory("extra");

            const std::vector<std::string> all_thresholds = data.extra_candidates(desired_skill_thresholds);
            int progress = 1;
            for (const auto& threshold : all_thresholds) {
                std::println(std::cout, "{} ({}/{})", threshold, progress, all_thresholds.size());
                std::cout.flush();
                progress++;
                std::vector<std::string> extra_skill_thresholds(desired_skill_thresholds);
                extra_skill_thresholds.push_back(threshold);
                const search_logic::search_result extra_result =
                    search_logic::search::find_solutions(data, options.get_request().with_condition(search_logic::threshold_group::all_of(extra_skill_thresholds)), options.get_threads(),
                                                         listener);
                if (extra_result.get_sets().empty()) {
                    continue;
                }
                std::ofstream extra_file = open_for_writing(std::filesystem::path("extra") / (to_file_name(threshold) + ".txt"));
                for (const std::string& set : search_logic::set_texts(extra_result.get_sets(), data)) {
                    extra_file << set << "\n";
                }
                extra_file.close();
            }
        }

        return 0;
    }
    catch (const std::exception& exception) {
        std::println(std::cerr, "Error: {}", exception.what());
        return 1;
    }
}
