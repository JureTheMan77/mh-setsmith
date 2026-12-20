//
// The whole import in one call, for the window program, which needs nothing of the model of the ISO.
//

#ifndef MHFU_ASS_DB_IMPORT_GAME_H
#define MHFU_ASS_DB_IMPORT_GAME_H

#include <filesystem>
#include <iosfwd>

namespace importer {
    // the whole run, the earlier database stays as it was when anything fails
    void import_game(const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log);
}

#endif //MHFU_ASS_DB_IMPORT_GAME_H
