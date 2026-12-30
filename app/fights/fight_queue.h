//
// Whose fights are watched next. Knows the names only, the window does the work.
//

#ifndef MHFU_APP_FIGHT_QUEUE_H
#define MHFU_APP_FIGHT_QUEUE_H

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace fights {
    class fight_queue {
    private:
        std::vector<std::string> by_name; // everyone who was not simulated at last, the failed ones come back in this order
        std::vector<std::string> waiting; // the next one first
        std::map<std::string, std::string> failed; // and why
        std::optional<std::string> last_choice;
        std::optional<std::string> urgent; // the chosen one, goes before everyone and through a pause
        std::size_t all;
        bool paused;

        void leave(const std::string& monster);

    public:
        // the waiting ones by name, out of all monsters
        fight_queue(std::vector<std::string> waiting, std::size_t all, bool paused);

        // who should run now, given who does
        [[nodiscard]] std::optional<std::string> wanted(const std::optional<std::string>& running) const;

        // chosen in an earlier run of the program: the next one, but it interrupts nobody and does not go through a pause
        void remember(const std::optional<std::string>& monster);
        // chosen now, the same one again changes nothing
        void choose(const std::optional<std::string>& monster);
        // after the one that runs, nothing for one that does not wait
        void move_to_front(const std::string& monster);

        void pause();
        void resume();

        void finish(const std::string& monster);
        // whoever is not simulated in the game data by now, by name; another program may have finished some or imported again
        void follow(const std::vector<std::string>& not_simulated);
        void fail(const std::string& monster, std::string why);
        // the failed ones wait again, before the others
        void retry();

        [[nodiscard]] std::size_t get_done() const {
            return all - waiting.size() - failed.size();
        }

        [[nodiscard]] std::size_t get_all() const {
            return all;
        }

        [[nodiscard]] std::size_t get_waiting() const {
            return waiting.size();
        }

        [[nodiscard]] const std::map<std::string, std::string>& get_failed() const {
            return failed;
        }

        [[nodiscard]] bool is_paused() const {
            return paused;
        }

        // the one that runs waits too, until it is finished
        [[nodiscard]] bool is_waiting(const std::string& monster) const;

        // everyone is done
        [[nodiscard]] bool is_over() const {
            return waiting.empty() && failed.empty();
        }
    };
} // fights

#endif //MHFU_APP_FIGHT_QUEUE_H
