//
// Reading the game and writing the database, shared by setsmith-import and the window program.
//

#ifndef MHFU_ASS_DB_IMPORTER_H
#define MHFU_ASS_DB_IMPORTER_H

#include <filesystem>
#include <functional>
#include <iosfwd>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

#include "game/game_data.h"
#include "import/import_game.h"

namespace importer {
    // what one run writes: the structure first, then the rows, and the notes the model left for the reader
    class statements {
    private:
        std::vector<std::string> structure;
        std::vector<std::string> rows;
        std::vector<std::string> notes;

    public:
        statements(std::vector<std::string> structure, std::vector<std::string> rows, std::vector<std::string> notes)
            : structure(std::move(structure)), rows(std::move(rows)), notes(std::move(notes)) {
        }

        [[nodiscard]] const std::vector<std::string>& get_structure() const {
            return structure;
        }

        [[nodiscard]] const std::vector<std::string>& get_rows() const {
            return rows;
        }

        [[nodiscard]] const std::vector<std::string>& get_notes() const {
            return notes;
        }
    };

    // how far the fights of the monsters are, a line for a tenth of them at most
    [[nodiscard]] std::function<void(int done, int all)> tell_fights(std::ostream& log);

    // writes "reading <iso>" and how far the fights are to the log and reads every value the database needs
    // throws import_stopped when it is asked to stop
    [[nodiscard]] game::data read_game(const std::filesystem::path& iso, std::ostream& log, std::stop_token stop = {}, fights which = fights::included);

    [[nodiscard]] statements build_statements(const game::data& from_game);
}

#endif //MHFU_ASS_DB_IMPORTER_H
