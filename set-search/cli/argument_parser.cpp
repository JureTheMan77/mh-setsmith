//
// Created for the command line parameters
//

#include "argument_parser.h"

#include "common/database_location.h"
#include "common/string_tools.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <string>
#include <system_error>

namespace {
    const std::string THRESHOLDS = "--desired-skill-thresholds";
    const std::string WEAPON_STYLE = "--weapon-style";
    const std::string GENDER = "--gender";
    const std::string MIN_RARITY = "--min-rarity";
    const std::string MAX_RARITY = "--max-rarity";
    const std::string EXCLUDED_PIECES = "--excluded-pieces";
    const std::string EXCLUDED_DECORATIONS = "--excluded-decorations";
    const std::string EXCLUDED_MATERIALS = "--excluded-materials";
    const std::string WEAPON_SLOTS = "--weapon-decoration-slots";
    const std::string WEAPON = "--weapon";
    const std::string EXTRA_SKILLS = "--extra-skills";
    const std::string MAX_SOLUTIONS = "--max-solutions";
    const std::string MAX_NEGATIVE = "--max-negative-thresholds";
    const std::string THREADS = "--threads";
    const std::string DATABASE = "--db";

    // a solution holds five pieces and its decorations, so the memory grows with this number
    const int MAX_SOLUTIONS_LIMIT = 1000000;
    // no set reaches anywhere near this many negative thresholds, so the default is no limit in practice
    const int NEGATIVE_THRESHOLDS_LIMIT = 1000;
    // more workers than this makes no sense on any machine the search runs on
    const int THREADS_LIMIT = 1024;

    void require_value(const std::string& name, const bool has_value) {
        if (!has_value) {
            throw cli::usage_error("Option needs a value: " + name + "=<value>");
        }
    }

    void require_text(const std::string& name, const bool has_value, const std::string& value) {
        require_value(name, has_value);
        if (value.empty()) {
            throw cli::usage_error("Option needs a value: " + name + "=<value>");
        }
    }

    // no threshold, piece, decoration or item name holds a comma, checked against the database setsmith-import writes
    std::vector<std::string> split_names(const std::string& option, const std::string& value) {
        std::vector<std::string> names;
        size_t start = 0;
        while (true) {
            const size_t comma = value.find(',', start);
            const size_t length = comma == std::string::npos ? std::string::npos : comma - start;
            const std::string name = util::string_tools::trim(value.substr(start, length));
            if (name.empty()) {
                throw cli::usage_error("Empty name in " + option);
            }
            names.push_back(name);
            if (comma == std::string::npos) {
                return names;
            }
            start = comma + 1;
        }
    }

    // only the two spellings are accepted, so a typo cannot silently pick the other one
    bool parse_choice(const std::string& name, const std::string& value, const std::string& when_true, const std::string& when_false) {
        if (value == when_true) {
            return true;
        }
        if (value == when_false) {
            return false;
        }
        throw cli::usage_error(name + " must be " + when_true + " or " + when_false + ", got: " + value);
    }

    int parse_number_in_range(const std::string& name, const std::string& value, const int lowest, const int highest) {
        int number = 0;
        // the whole text is the number: no space, no plus, nothing after it
        const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
        if (error != std::errc{} || end != value.data() + value.size()) {
            throw cli::usage_error(name + " must be a number, got: " + value);
        }
        if (number < lowest || number > highest) {
            throw cli::usage_error(std::format("{} must be between {} and {}, got: {}", name, lowest, highest, value));
        }
        return number;
    }
}

std::string cli::argument_parser::usage_text() {
    return "Usage: setsmith-search --desired-skill-thresholds=<name>[,<name>...] [options]\n"
            "\n"
            "  --desired-skill-thresholds=<list>    threshold names as the game prints them, comma separated, at least one\n"
            "  --weapon-style=<blademaster|gunner>  default blademaster\n"
            "  --gender=<male|female>               default male\n"
            "  --min-rarity=<1-10>                  lowest rarity of a piece, default 1\n"
            "  --max-rarity=<1-10>                  highest rarity of a piece, default 10, both bounds are kept\n"
            "  --excluded-pieces=<list>             armor pieces to leave out, names as the game prints them, comma separated\n"
            "  --excluded-decorations=<list>        decorations to leave out, likewise\n"
            "  --excluded-materials=<list>          items whose pieces and decorations to leave out, a piece or decoration stays\n"
            "                                       when one of its recipes needs none of them\n"
            "  --weapon-decoration-slots=<0-3>      decoration slots of the weapon, default 0\n"
            "  --weapon=<name>                      a weapon of the game, sets the weapon style and decoration slots\n"
            "  --extra-skills[=<true|false>]        search again for every other threshold, one file per threshold, default false\n"
            "  --max-solutions=<1-1000000>          solutions to keep, default 100, the memory grows with this number\n"
            "  --max-negative-thresholds=<0-1000>   negative skills a solution may reach besides the desired ones, default 1000, no limit\n"
            "  --threads=<0-1024>                   workers to run, default 0, which is one per core, the result does not depend on it\n"
            "  --db=<file>                          the game data setsmith-import writes, otherwise the " + common::database_location::variable() + " environment variable,\n"
            "                                       otherwise " + common::database_location::default_file() + " in the current directory\n"
            "  --help                               print this and exit, no database is touched\n"
            "\n"
            "Example:\n"
            "  setsmith-search --desired-skill-thresholds=\"Guts,Abnormal Sts Atk Up,Focus,Bullet Limit\" \\\n"
            "                  --weapon-style=gunner --weapon-decoration-slots=3\n";
}

std::optional<cli::options> cli::argument_parser::parse(const std::vector<std::string>& arguments, const std::string& database_from_environment) {
    std::vector<std::string> desired_skill_thresholds;
    bool blademaster = true;
    bool male = true;
    int min_rarity = data_structures::exclusions::LOWEST_RARITY;
    int max_rarity = data_structures::exclusions::HIGHEST_RARITY;
    std::vector<std::string> excluded_pieces;
    std::vector<std::string> excluded_decorations;
    std::vector<std::string> excluded_materials;
    int weapon_decoration_slots = 0;
    std::optional<std::string> weapon_name;
    bool extra_skills = false;
    std::uint32_t max_solutions = search_logic::search_request::DEFAULT_MAX_SOLUTIONS;
    int max_negative_thresholds = search_logic::search_request::DEFAULT_MAX_NEGATIVE_THRESHOLDS;
    unsigned int threads = 0;
    std::string database_file;

    std::vector<std::string> given;

    for (const std::string& argument : arguments) {
        if (argument == "--help" || argument == "-h") {
            return std::nullopt;
        }

        std::string name = argument;
        std::string value;
        bool has_value = false;
        const size_t equals = argument.find('=');
        if (equals != std::string::npos) {
            name = argument.substr(0, equals);
            value = argument.substr(equals + 1);
            has_value = true;
        }

        if (name.rfind("--", 0) != 0 || name.size() < 3) {
            throw usage_error("Not an option: " + argument);
        }
        // the same option twice would otherwise let the last one win without a word
        if (std::find(given.begin(), given.end(), name) != given.end()) {
            throw usage_error("Option given twice: " + name);
        }
        given.push_back(name);

        if (name == THRESHOLDS) {
            require_value(name, has_value);
            desired_skill_thresholds = split_names(name, value);
        }
        else if (name == WEAPON_STYLE) {
            require_value(name, has_value);
            blademaster = parse_choice(name, value, "blademaster", "gunner");
        }
        else if (name == GENDER) {
            require_value(name, has_value);
            male = parse_choice(name, value, "male", "female");
        }
        else if (name == MIN_RARITY) {
            require_value(name, has_value);
            min_rarity = parse_number_in_range(name, value, data_structures::exclusions::LOWEST_RARITY, data_structures::exclusions::HIGHEST_RARITY);
        }
        else if (name == MAX_RARITY) {
            require_value(name, has_value);
            max_rarity = parse_number_in_range(name, value, data_structures::exclusions::LOWEST_RARITY, data_structures::exclusions::HIGHEST_RARITY);
        }
        else if (name == EXCLUDED_PIECES) {
            require_value(name, has_value);
            excluded_pieces = split_names(name, value);
        }
        else if (name == EXCLUDED_DECORATIONS) {
            require_value(name, has_value);
            excluded_decorations = split_names(name, value);
        }
        else if (name == EXCLUDED_MATERIALS) {
            require_value(name, has_value);
            excluded_materials = split_names(name, value);
        }
        else if (name == WEAPON_SLOTS) {
            require_value(name, has_value);
            weapon_decoration_slots = parse_number_in_range(name, value, 0, 3);
        }
        else if (name == WEAPON) {
            require_value(name, has_value);
            const std::vector<std::string> names = split_names(name, value);
            if (names.size() != 1) {
                throw usage_error(WEAPON + " takes one name");
            }
            weapon_name = names.front();
        }
        else if (name == EXTRA_SKILLS) {
            // a bare flag means true, which is the only reason to write it
            extra_skills = has_value ? parse_choice(name, value, "true", "false") : true;
        }
        else if (name == MAX_SOLUTIONS) {
            require_value(name, has_value);
            max_solutions = static_cast<std::uint32_t>(parse_number_in_range(name, value, 1, MAX_SOLUTIONS_LIMIT));
        }
        else if (name == MAX_NEGATIVE) {
            require_value(name, has_value);
            max_negative_thresholds = parse_number_in_range(name, value, 0, NEGATIVE_THRESHOLDS_LIMIT);
        }
        else if (name == THREADS) {
            require_value(name, has_value);
            threads = static_cast<unsigned int>(parse_number_in_range(name, value, 0, THREADS_LIMIT));
        }
        else if (name == DATABASE) {
            require_text(name, has_value, value);
            database_file = value;
        }
        else {
            throw usage_error("Unknown option: " + name);
        }
    }

    if (desired_skill_thresholds.empty()) {
        throw usage_error("Missing required option: " + THRESHOLDS);
    }
    // the weapon decides both, so a second source would contradict it or say nothing new
    if (weapon_name.has_value() && (std::ranges::find(given, WEAPON_STYLE) != given.end() || std::ranges::find(given, WEAPON_SLOTS) != given.end())) {
        throw usage_error(WEAPON + " sets the weapon style and the decoration slots, leave out " + WEAPON_STYLE + " and " + WEAPON_SLOTS);
    }
    if (min_rarity > max_rarity) {
        throw usage_error(MIN_RARITY + " is above " + MAX_RARITY);
    }
    // the option wins over the environment variable, an empty variable counts as none
    const std::filesystem::path database = common::database_location::resolve(database_file, database_from_environment.empty() ? nullptr : database_from_environment.c_str());
    const search_logic::search_request request =
        search_logic::search_request(search_logic::threshold_group::all_of(desired_skill_thresholds), blademaster ? search_logic::hunter_class::blademaster : search_logic::hunter_class::gunner,
                                     male ? search_logic::hunter_sex::male : search_logic::hunter_sex::female)
            .with_weapon_decoration_slots(weapon_decoration_slots)
            .with_max_solutions(max_solutions)
            .with_max_negative_thresholds(max_negative_thresholds);
    return options(database, request, data_structures::exclusions(excluded_pieces, excluded_decorations, excluded_materials, min_rarity, max_rarity), weapon_name,
                   extra_skills, threads);
}
