//
// The whole import in one call, for the window program, which needs nothing of the model of the ISO.
//

#ifndef MHFU_ASS_DB_IMPORT_GAME_H
#define MHFU_ASS_DB_IMPORT_GAME_H

#include <filesystem>
#include <iosfwd>
#include <stdexcept>
#include <stop_token>

namespace importer {
    class import_stopped : public std::runtime_error {
    public:
        import_stopped() : std::runtime_error("The import was stopped") {}
    };

    // the whole run, the earlier database stays as it was when anything fails
    // throws import_stopped when it is asked to stop before the writing, the writing itself is always finished
    void import_game(const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log, std::stop_token stop = {});
}

#endif //MHFU_ASS_DB_IMPORT_GAME_H
