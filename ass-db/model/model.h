//
// The whole content of the database, as tables of rows with ids this program hands out itself.
//
// Ids are assigned here and not left to AUTO_INCREMENT, which is what lets every foreign key be a
// plain number instead of a subquery by name. It also makes two runs produce the same statements.
//

#ifndef MHFU_ASS_DB_MODEL_H
#define MHFU_ASS_DB_MODEL_H

#include <string>
#include <vector>

#include "../game/game_data.h"

namespace model {
    class value {
    public:
        static value number(long long content);
        static value real(double content);
        static value text(std::string content);
        static value flag(bool content);
        // raw bytes, written as X'...'
        static value blob(std::string content);
        static value null();

        std::string literal() const;
        // see string_tools::is_valid_utf8, numbers and flags always are
        [[nodiscard]] bool is_valid_utf8() const;

    private:
        enum class kind { number, real, text, flag, blob, null };

        kind which;
        long long numeric = 0;
        double decimal = 0;
        std::string content;
    };

    struct table {
        std::string name; // ARMOR_PIECES and so on
        std::vector<std::string> columns;
        std::vector<std::vector<value>> rows;
    };

    struct database {
        // in insert order, so that a foreign key never points at a row that is not there yet
        std::vector<table> tables;
        // counts and anything that was left out, printed when the run ends
        std::vector<std::string> notes;

        const table& find(const std::string& name) const;
    };

    // every table of the model, in the order they have to be dropped, created and filled
    const std::vector<std::string>& table_names();

    database build(const game::data& from_game);

    // the tables that only the fights of the monsters fill, with the rows of those that fought
    std::vector<table> fight_tables(const std::vector<game::monster>& monsters);

    // the same for their ways, with the rows of those that somebody has followed; the numbers are those of the whole list
    std::vector<table> walk_tables(const std::vector<game::creature_route>& routes);
}

#endif //MHFU_ASS_DB_MODEL_H
