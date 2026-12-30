//
// Why a save could not be read; the window tells the reason in its own words.
//

#ifndef MHFU_APP_SAVE_ERROR_H
#define MHFU_APP_SAVE_ERROR_H

#include <stdexcept>
#include <string>

namespace save_game {
    class save_error : public std::runtime_error {
    public:
        enum class reason { unreadable, not_a_save, damaged, unknown_equipment };

    private:
        reason why;

        static std::string text_of(const reason why) {
            switch (why) {
                case reason::unreadable: return "Cannot read the file.";
                case reason::not_a_save: return "Not a save file.";
                case reason::damaged: return "Damaged save or another game.";
                case reason::unknown_equipment: return "The save holds equipment the game data does not know.";
            }
            return "";
        }

    public:
        explicit save_error(const reason why) : std::runtime_error(text_of(why)), why(why) {
        }

        [[nodiscard]] reason get_reason() const {
            return why;
        }
    };
}

#endif //MHFU_APP_SAVE_ERROR_H
