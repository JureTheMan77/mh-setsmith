#include "owned_records.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <set>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>

#include "condition_group.h"
#include "newer_file_error.h"
#include "store_rows.h"
#include "user_file.h"

using namespace user_data::store_rows;

namespace {
    void write_weapon(common::sqlite_database& database, const bool ranged, const std::string& name, const std::optional<data_structures::bowgun_state>& bowgun) {
        common::sqlite_statement insert = database.prepare("INSERT OR REPLACE INTO OWNED_WEAPONS (RANGED, NAME, STAGE, ATTACHMENTS) VALUES (?, ?, ?, ?)");
        insert.bind(1, ranged ? 1 : 0);
        insert.bind(2, name);
        if (bowgun) {
            insert.bind(3, bowgun->get_stage());
        }
        else {
            insert.bind_null(3);
        }
        insert.bind(4, bowgun ? attachments_text(*bowgun) : std::string());
        run(std::move(insert));
    }
}

user_data::owned_records::owned_records(common::sqlite_database database) : database(std::move(database)) {
}

user_data::owned_records user_data::owned_records::open(const std::filesystem::path& file) {
    return owned_records(user_file::open(file));
}

void user_data::owned_records::replace_owned(const save_source& source, const owned_list& owned) {
    restore_owned(source, owned);
}

void user_data::owned_records::restore_owned(const std::optional<save_source>& source, const owned_list& owned) {
    in_transaction(database, [&] {
        database.execute("DELETE FROM SAVE_SOURCE; DELETE FROM OWNED_MATERIALS; DELETE FROM OWNED_DECORATIONS; DELETE FROM OWNED_ARMOR; DELETE FROM OWNED_WEAPONS; "
                         "DELETE FROM OWNED_HUNTER; DELETE FROM OWNED_OBTAINED; DELETE FROM OWNED_CLEARED");
        // the sex and the progress come with the money of a reading, without money they are not kept
        if (owned.get_money().has_value()) {
            common::sqlite_statement hunter = database.prepare("INSERT INTO OWNED_HUNTER (ID, MONEY, SEX, LEVEL) VALUES (1, ?, ?, ?)");
            hunter.bind(1, *owned.get_money());
            if (owned.get_sex().has_value()) {
                hunter.bind(2, *owned.get_sex() == search_logic::hunter_sex::male ? 0 : 1);
            }
            else {
                hunter.bind_null(2);
            }
            if (owned.get_progress().has_value()) {
                hunter.bind(3, owned.get_progress()->get_level());
            }
            else {
                hunter.bind_null(3);
            }
            run(std::move(hunter));
            for (const std::string& name : owned.get_progress().has_value() ? owned.get_progress()->get_obtained() : std::vector<std::string>()) {
                common::sqlite_statement obtained = database.prepare("INSERT INTO OWNED_OBTAINED (NAME) VALUES (?)");
                obtained.bind(1, name);
                run(std::move(obtained));
            }
            for (const int bit : owned.get_progress().has_value() ? owned.get_progress()->get_cleared() : std::set<int>()) {
                common::sqlite_statement cleared = database.prepare("INSERT INTO OWNED_CLEARED (BIT) VALUES (?)");
                cleared.bind(1, bit);
                run(std::move(cleared));
            }
        }
        if (source.has_value()) {
            common::sqlite_statement where = database.prepare("INSERT INTO SAVE_SOURCE (ID, PATH, HUNTER, HUNTER_NAME, READ_AT) VALUES (1, ?, ?, ?, ?)");
            where.bind(1, source->get_path());
            where.bind(2, source->get_hunter());
            where.bind(3, source->get_hunter_name());
            where.bind(4, source->get_read_at());
            run(std::move(where));
        }
        for (const owned_material& material : owned.get_materials()) {
            set_material(material.get_name(), material.get_count());
        }
        for (const owned_decoration& decoration : owned.get_decorations()) {
            set_decoration(decoration.get_name(), decoration.get_in_box(), decoration.get_attached());
        }
        for (const owned_armor& piece : owned.get_armor()) {
            set_armor(piece.get_type(), piece.get_name(), piece.get_level());
        }
        for (const owned_weapon& weapon : owned.get_weapons()) {
            write_weapon(database, weapon.is_ranged(), weapon.get_name(), weapon.get_bowgun());
        }
    });
}

user_data::owned_list user_data::owned_records::load_owned() const {
    std::vector<owned_material> materials;
    common::sqlite_statement material = database.prepare("SELECT NAME, COUNT FROM OWNED_MATERIALS ORDER BY NAME");
    while (material.step()) {
        materials.emplace_back(material.column_text(0), material.column_int(1));
    }
    std::vector<owned_decoration> decorations;
    common::sqlite_statement decoration = database.prepare("SELECT NAME, IN_BOX, ATTACHED FROM OWNED_DECORATIONS ORDER BY NAME");
    while (decoration.step()) {
        decorations.emplace_back(decoration.column_text(0), decoration.column_int(1), decoration.column_int(2));
    }
    std::vector<owned_armor> armor;
    common::sqlite_statement piece = database.prepare("SELECT TYPE, NAME, LEVEL FROM OWNED_ARMOR ORDER BY NAME, TYPE");
    while (piece.step()) {
        armor.emplace_back(piece.column_int(0), piece.column_text(1), piece.column_int(2));
    }
    std::vector<owned_weapon> weapons;
    common::sqlite_statement weapon = database.prepare("SELECT RANGED, NAME, STAGE, ATTACHMENTS FROM OWNED_WEAPONS ORDER BY NAME, RANGED");
    while (weapon.step()) {
        std::optional<data_structures::bowgun_state> bowgun;
        if (!weapon.column_is_null(2)) {
            bowgun = data_structures::bowgun_state(weapon.column_int(2), attachments_of(weapon.column_text(3)));
        }
        weapons.emplace_back(weapon.column_int(0) != 0, weapon.column_text(1), std::move(bowgun));
    }
    std::optional<int> money;
    std::optional<search_logic::hunter_sex> sex;
    std::optional<hunter_progress> progress;
    if (common::sqlite_statement hunter = database.prepare("SELECT MONEY, SEX, LEVEL FROM OWNED_HUNTER WHERE ID = 1"); hunter.step()) {
        money = hunter.column_int(0);
        if (!hunter.column_is_null(1)) {
            sex = hunter.column_int(1) == 0 ? search_logic::hunter_sex::male : search_logic::hunter_sex::female;
        }
        if (!hunter.column_is_null(2)) {
            std::vector<std::string> obtained;
            common::sqlite_statement names = database.prepare("SELECT NAME FROM OWNED_OBTAINED");
            while (names.step()) {
                obtained.push_back(names.column_text(0));
            }
            std::set<int> cleared;
            common::sqlite_statement bits = database.prepare("SELECT BIT FROM OWNED_CLEARED");
            while (bits.step()) {
                cleared.insert(bits.column_int(0));
            }
            progress.emplace(std::move(obtained), hunter.column_int(2), std::move(cleared));
        }
    }
    return {std::move(materials), std::move(decorations), std::move(armor), std::move(weapons), money, sex, std::move(progress)};
}

std::optional<user_data::save_source> user_data::owned_records::load_save_source() const {
    common::sqlite_statement query = database.prepare("SELECT PATH, HUNTER, HUNTER_NAME, READ_AT FROM SAVE_SOURCE WHERE ID = 1");
    if (!query.step()) {
        return std::nullopt;
    }
    return save_source(query.column_text(0), query.column_int(1), query.column_text(2), query.column_text(3));
}

void user_data::owned_records::set_material(const std::string& name, const int count) {
    common::sqlite_statement statement = database.prepare(count == 0 ? "DELETE FROM OWNED_MATERIALS WHERE NAME = ?" : "INSERT OR REPLACE INTO OWNED_MATERIALS (NAME, COUNT) VALUES (?, ?)");
    statement.bind(1, name);
    if (count != 0) {
        statement.bind(2, count);
    }
    run(std::move(statement));
}

void user_data::owned_records::set_money(const int money) {
    common::sqlite_statement statement = database.prepare("INSERT INTO OWNED_HUNTER (ID, MONEY) VALUES (1, ?) ON CONFLICT (ID) DO UPDATE SET MONEY = excluded.MONEY");
    statement.bind(1, money);
    run(std::move(statement));
}

void user_data::owned_records::set_decoration(const std::string& name, const int in_box, const int attached) {
    const bool remove = in_box == 0 && attached == 0;
    common::sqlite_statement statement = database.prepare(remove ? "DELETE FROM OWNED_DECORATIONS WHERE NAME = ?"
                                                                 : "INSERT OR REPLACE INTO OWNED_DECORATIONS (NAME, IN_BOX, ATTACHED) VALUES (?, ?, ?)");
    statement.bind(1, name);
    if (!remove) {
        statement.bind(2, in_box);
        statement.bind(3, attached);
    }
    run(std::move(statement));
}

void user_data::owned_records::set_armor(const int type, const std::string& name, const std::optional<int> level) {
    common::sqlite_statement statement = database.prepare(level ? "INSERT OR REPLACE INTO OWNED_ARMOR (TYPE, NAME, LEVEL) VALUES (?, ?, ?)"
                                                                : "DELETE FROM OWNED_ARMOR WHERE TYPE = ? AND NAME = ?");
    statement.bind(1, type);
    statement.bind(2, name);
    if (level) {
        statement.bind(3, *level);
    }
    run(std::move(statement));
}

void user_data::owned_records::set_weapon(const bool ranged, const std::string& name, const std::optional<std::optional<data_structures::bowgun_state>> state) {
    if (state) {
        write_weapon(database, ranged, name, *state);
        return;
    }
    common::sqlite_statement statement = database.prepare("DELETE FROM OWNED_WEAPONS WHERE RANGED = ? AND NAME = ?");
    statement.bind(1, ranged ? 1 : 0);
    statement.bind(2, name);
    run(std::move(statement));
}

void user_data::owned_records::set_save_path(const std::string& path, const int hunter) {
    common::sqlite_statement statement = database.prepare(
        "INSERT INTO SAVE_SOURCE (ID, PATH, HUNTER, HUNTER_NAME, READ_AT) VALUES (1, ?, ?, '', '') ON CONFLICT (ID) DO UPDATE SET PATH = excluded.PATH, HUNTER = excluded.HUNTER, "
        "HUNTER_NAME = CASE WHEN PATH = excluded.PATH THEN HUNTER_NAME ELSE '' END, READ_AT = CASE WHEN PATH = excluded.PATH THEN READ_AT ELSE '' END");
    statement.bind(1, path);
    statement.bind(2, hunter);
    run(std::move(statement));
}

