#include "sleep_orders.h"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <utility>

namespace {
    constexpr int most_calls = 8; // the programs have three levels

    constexpr int action = 0x05;
    constexpr int order = 0x06;
    constexpr int in_room = 0x0E;
    constexpr int walk_places = 0x0F;
    constexpr int by_room = 0x15;
    constexpr int flees = 0x1B;
    constexpr int by_family = 0x2C;

    // questions with a branch for each answer
    constexpr std::array by_value = {0x1C, 0x1D, 0x20, 0x27, 0x2C, 0x33, 0x56, 0x57, 0x70, 0x75, 0x76, 0x7A, 0x7E};

    // the forms of a question
    constexpr int first = 0;
    constexpr int next = 1; // the other branch of a question with only two
    constexpr int others = 2; // the end of a question with only two

    constexpr int to_a_place = 2; // of the orders
    constexpr int places_to_walk = 1; // the list

    // groups of actions, and the one on foot that only turns
    constexpr int on_the_spot = 0;
    constexpr int on_foot = 1;
    constexpr int in_the_air = 2;
    constexpr int turn = 3;

    class order_search {
    public:
        order_search(const game::monster_program& program, const game::program_answers& answers) : program(program), answers(answers) {}

        std::vector<game::sleep_order> run() {
            for (std::size_t number = 0; number < game::most_first_scripts; number++) {
                way = {};
                follow({game::first_group, number}, 0);
            }
            return std::move(found);
        }

    private:
        struct walked {
            std::optional<int> room;
            std::optional<game::program_point> aim;
            std::optional<game::program_point> bed;
        };

        struct question {
            walked before;
            bool taken; // whether the program comes to it at all
            bool answered = false; // by one of its branches
        };

        void follow(const game::script_name& name, const int calls) {
            if (calls > most_calls) {
                throw std::runtime_error(std::format("The script {} of group {} calls itself", name.number, name.group));
            }
            std::vector<question> open;
            bool taken = true;
            for (const game::program_command& command : program.script(name)) {
                if (!ask(command, open, taken) && taken) {
                    obey(command);
                    if (const std::optional<game::script_name> called = game::called_by(command)) {
                        const std::optional<int> room = way.room;
                        follow(*called, calls + 1);
                        way.room = room;
                    }
                }
            }
        }

        // whether the command belongs to a question
        bool ask(const game::program_command& command, std::vector<question>& open, bool& taken) {
            const int code = command.front();
            const bool of_two = code == in_room || code == flees;
            if (!of_two && code != by_room && !std::ranges::contains(by_value, code)) {
                return false;
            }
            const int form = command[1];
            if (form == first) {
                open.push_back({way, taken});
            }
            if (open.empty()) {
                throw std::runtime_error(std::format("The program of a monster has the branch {} of no question {:#x}", form, code));
            }
            question& asked = open.back();
            if (form == (of_two ? others : others + 1)) {
                taken = asked.taken;
                way.room = asked.before.room;
                open.pop_back();
                return true;
            }
            way = asked.before;
            if (form == (of_two ? next : others)) {
                taken = asked.taken && !asked.answered;
                return true;
            }
            // a question starts with its first branch
            const std::size_t at = of_two ? 2 : form == first ? 5 : 2;
            taken = asked.taken && (code == in_room || code == by_room ? is_in(256 * command[at] + command[at + 1], asked) : is_answer(code, command[at], asked));
            return true;
        }

        bool is_in(const int room, question& asked) {
            const int here = answers.room_of(room);
            if (way.room && *way.room != here) {
                return false;
            }
            asked.answered = way.room.has_value();
            way.room = here;
            return true;
        }

        bool is_answer(const int code, const int value, question& asked) const {
            if (code == flees) {
                asked.answered = value != 0;
                return asked.answered;
            }
            const auto known = answers.known.find(code);
            if (known == answers.known.end()) {
                return true;
            }
            const bool is_it = code == by_family ? answers.family_of(known->second) == answers.family_of(value) : known->second == value;
            asked.answered = asked.answered || is_it;
            return is_it;
        }

        void obey(const game::program_command& command) {
            if (command.front() == order && command[1] == to_a_place) {
                way.aim = {command[2], command[3]};
            }
            else if (command.front() == walk_places) {
                way.bed = {places_to_walk, command[2] - 1};
            }
            else if (command.front() == action) {
                if (command[1] == in_the_air || (command[1] == on_foot && command[2] != turn)) {
                    way.bed = way.aim;
                }
                const game::sleep_order here{way.room, way.room ? way.bed : std::nullopt};
                if (command[1] == on_the_spot && answers.sleeps.contains(command[2]) && !std::ranges::contains(found, here)) {
                    found.push_back(here);
                }
            }
        }

        const game::monster_program& program;
        const game::program_answers& answers;
        walked way;
        std::vector<game::sleep_order> found;
    };
}

std::vector<game::sleep_order> game::sleep_orders(const monster_program& program, const program_answers& answers) {
    return order_search(program, answers).run();
}
