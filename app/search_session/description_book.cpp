#include "description_book.h"

#include <utility>

#include "common/sqlite_statement.h"

namespace {
    const std::string NOTHING;
}

user_data::description_book user_data::description_book::load(const common::sqlite_database& database) {
    description_book out;
    for (const auto& [kind, query] : {std::pair(gear_kind::piece, "SELECT ID, DESCRIPTION FROM ARMOR_PIECES"), {gear_kind::weapon, "SELECT ID, DESCRIPTION FROM WEAPON"},
                                      {gear_kind::decoration, "SELECT D.ID, I.DESCRIPTION FROM DECORATIONS D JOIN ITEM I ON I.ID = D.ITEM_ID"}}) {
        common::sqlite_statement rows = database.prepare(query);
        while (rows.step()) {
            out.gear.emplace(gear_ref(kind, rows.column_int(0)), rows.column_text(1));
        }
    }
    common::sqlite_statement rows = database.prepare("SELECT ID, DESCRIPTION FROM ITEM");
    while (rows.step()) {
        out.items.emplace(rows.column_int(0), rows.column_text(1));
    }
    return out;
}

const std::string& user_data::description_book::of(const gear_ref& one) const {
    const auto found = gear.find(one);
    return found != gear.end() ? found->second : NOTHING;
}

const std::string& user_data::description_book::of_item(const int item_id) const {
    const auto found = items.find(item_id);
    return found != items.end() ? found->second : NOTHING;
}
