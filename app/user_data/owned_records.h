//
// What the hunter has, as read from a save and edited on the owned page, and the save it came from.
//

#ifndef MHFU_APP_OWNED_RECORDS_H
#define MHFU_APP_OWNED_RECORDS_H

#include <filesystem>
#include <optional>
#include <string>

#include "common/sqlite_database.h"
#include "data_structures/bowgun_state.h"
#include "owned_list.h"
#include "save_source.h"

namespace user_data {
    class owned_records {
    private:
        //// these fields cannot be changed
        common::sqlite_database database;
        ////

        explicit owned_records(common::sqlite_database database);

    public:
        // see user_file::open
        [[nodiscard]] static owned_records open(const std::filesystem::path& file);

        // the list read from a save and where it came from, everything replaced in one transaction
        void replace_owned(const save_source& source, const owned_list& owned);

        // the list and source before a reading back in one transaction, without a source there is none
        void restore_owned(const std::optional<save_source>& source, const owned_list& owned);

        // each list sorted by name
        [[nodiscard]] owned_list load_owned() const;

        // nothing until a save was read
        [[nodiscard]] std::optional<save_source> load_save_source() const;

        // the edits of the owned page, each written at once; a count of 0 removes the row
        void set_material(const std::string& name, int count);

        // typed money, the sex, the progress and the save of the last reading stay
        void set_money(int money);

        // both counts 0 remove the row
        void set_decoration(const std::string& name, int in_box, int attached);

        // nullopt removes the piece
        void set_armor(int type, const std::string& name, std::optional<int> level);

        // the outer nullopt removes the weapon, the inner one is a weapon that is no bowgun
        void set_weapon(bool ranged, const std::string& name, std::optional<std::optional<data_structures::bowgun_state>> state);

        // the save the next reading takes; another path forgets the hunter name and the time of the last reading
        void set_save_path(const std::string& path, int hunter);
    };
} // user_data

#endif //MHFU_APP_OWNED_RECORDS_H
