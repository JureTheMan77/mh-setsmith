//
// A song of the hunting horn.
//

#ifndef MHFU_APP_SONG_H
#define MHFU_APP_SONG_H

#include <string>
#include <utility>
#include <vector>

namespace user_data {
    class song {
    private:
        //// these fields cannot be changed
        int effect;
        std::string name;
        std::vector<int> notes;
        ////

    public:
        song(const int effect, std::string name, std::vector<int> notes) : effect(effect), name(std::move(name)), notes(std::move(notes)) {
        }

        // the number the game keeps it by, some songs share one
        [[nodiscard]] int get_effect() const {
            return effect;
        }

        [[nodiscard]] const std::string& get_name() const {
            return name;
        }

        // ids of NOTE in the order they are played
        [[nodiscard]] const std::vector<int>& get_notes() const {
            return notes;
        }
    };
} // user_data

#endif //MHFU_APP_SONG_H
