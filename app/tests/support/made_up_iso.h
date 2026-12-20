//
// The smallest ISO 9660 image iso::iso_image reads: a volume descriptor and an empty root directory, so no game.
//

#ifndef MHFU_TEST_SUPPORT_MADE_UP_ISO_H
#define MHFU_TEST_SUPPORT_MADE_UP_ISO_H

#include <filesystem>

namespace test_support {
    void write_made_up_iso(const std::filesystem::path& file);
}

#endif //MHFU_TEST_SUPPORT_MADE_UP_ISO_H
