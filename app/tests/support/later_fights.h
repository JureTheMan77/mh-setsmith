//
// Game data as an import without the fights leaves it, made of the whole one, for tests that cannot wait for the fights.
//

#ifndef MHFU_TEST_SUPPORT_LATER_FIGHTS_H
#define MHFU_TEST_SUPPORT_LATER_FIGHTS_H

#include <filesystem>
#include <string>
#include <vector>

namespace test_support {
    // The later file is a copy of the whole one, an existing one is replaced. Only the fights of these monsters are missing, of all without a name.
    void copy_without_fights(const std::filesystem::path& whole, const std::filesystem::path& later, const std::vector<std::string>& monsters = {});

    // as importer::monster_fights writes the monster, from the whole file
    void finish_fights_of(const std::string& monster, const std::filesystem::path& whole, const std::filesystem::path& later);
}

#endif //MHFU_TEST_SUPPORT_LATER_FIGHTS_H
