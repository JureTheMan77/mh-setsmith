#include "item_combinations.h"

#include "common/sqlite_statement.h"

namespace {
    const std::vector<user_data::item_combination>& found_in(const std::map<int, std::vector<user_data::item_combination>>& book, const int item_id) {
        static const std::vector<user_data::item_combination> none;
        const auto found = book.find(item_id);
        return found != book.end() ? found->second : none;
    }
}

user_data::item_combinations user_data::item_combinations::load(const common::sqlite_database& database) {
    item_combinations out;
    common::sqlite_statement rows = database.prepare("SELECT FIRST_ID, SECOND_ID, RESULT_ID, CHANCE, LEAST, MOST, ALCHEMY FROM COMBINATION ORDER BY ID");
    while (rows.step()) {
        const item_combination one(rows.column_int(0), rows.column_int(1), rows.column_int(2), rows.column_int(3), rows.column_int(4), rows.column_int(5), rows.column_int(6) != 0);
        out.by_result[one.get_result()].push_back(one);
        out.by_part[one.get_first()].push_back(one);
        if (one.get_second() != one.get_first()) {
            out.by_part[one.get_second()].push_back(one);
        }
    }
    return out;
}

const std::vector<user_data::item_combination>& user_data::item_combinations::making(const int item_id) const {
    return found_in(by_result, item_id);
}

const std::vector<user_data::item_combination>& user_data::item_combinations::using_item(const int item_id) const {
    return found_in(by_part, item_id);
}
