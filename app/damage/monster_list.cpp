#include "monster_list.h"

#include <algorithm>
#include <ranges>

#include "fight_rows.h"

namespace user_data {
    monster_list monster_list::load(const std::filesystem::path& file) {
        common::sqlite_database database = common::sqlite_database::open_read_only(file);
        database.execute("BEGIN");
        return read(database);
    }

    monster_list monster_list::read(const common::sqlite_database& database) {
        return monster_list(read_monsters(database));
    }

    const target& monster_list::named(const std::optional<std::string>& name) const {
        const auto found = name ? std::ranges::find(monsters, *name, &target::get_name) : monsters.end();
        return found != monsters.end() ? *found : no_monster;
    }

    target monster_list::target_of(const hunted_monster& one) const {
        target found = named(one.get_name()).in_rank(one.get_rank());
        return one.has_attacks() ? found : found.without_attacks();
    }

    std::vector<std::string> monster_list::not_simulated() const {
        std::vector<std::string> out;
        for (const target& one : monsters | std::views::filter([](const target& any) { return !any.is_simulated(); })) {
            out.push_back(one.get_name());
        }
        return out;
    }
} // user_data
