//
// What an error concerns, so its sentence names the right file, and whether it was read or written.
//

#ifndef MHFU_APP_NOTICE_SUBJECT_H
#define MHFU_APP_NOTICE_SUBJECT_H

namespace notices {
    // saved_data is the user's file: saved searches, saved sets and Owned
    enum class notice_subject { game_data, saved_data, save_file, iso, search };

    enum class file_use { read, write };
}

#endif //MHFU_APP_NOTICE_SUBJECT_H
