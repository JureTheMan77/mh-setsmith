//
// the structure version setsmith-import writes into PRAGMA user_version and the searcher requires
//

#ifndef MHFU_COMMON_SCHEMA_VERSION_H
#define MHFU_COMMON_SCHEMA_VERSION_H

namespace common {
    // raise it together with the PRAGMA user_version line of ass-db/db/schema.sql whenever the searcher needs the new structure
    constexpr int SCHEMA_VERSION = 18;
}

#endif //MHFU_COMMON_SCHEMA_VERSION_H
