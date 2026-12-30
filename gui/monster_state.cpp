#include "monster_state.h"

#include <exception>
#include <utility>

#include "notices/text_of.h"
#include "user_data/chosen_monster.h"

monster_state::monster_state(QObject* parent) : QObject(parent) {
}

void monster_state::set_file(std::optional<std::filesystem::path> new_file) {
    file = std::move(new_file);
    user_data::hunted_monster kept;
    try {
        kept = file ? user_data::chosen_monster::open(*file).load() : user_data::hunted_monster();
    }
    catch (const std::exception& failure) {
        Q_EMIT failed(notices::text_of(failure, notices::notice_subject::saved_data));
    }
    if (kept != hunted) {
        hunted = std::move(kept);
        Q_EMIT changed();
    }
}

void monster_state::set_monsters(std::shared_ptr<const user_data::monster_list> list) {
    const auto known = [this] {
        const user_data::target& one = monsters->named(hunted.get_name());
        return std::pair(one.get_name(), one.is_simulated());
    };
    const auto before = known();
    monsters = std::move(list);
    // the fights of another one change no damage that is shown
    if (known() != before) {
        Q_EMIT changed();
    }
}

void monster_state::set_fight_line(const QString& line) {
    if (line != fight_line) {
        fight_line = line;
        Q_EMIT fight_line_changed();
    }
}

void monster_state::change(user_data::hunted_monster wanted) {
    if (wanted == hunted) {
        return;
    }
    hunted = std::move(wanted);
    if (file) {
        try {
            user_data::chosen_monster::open(*file).save(hunted);
        }
        catch (const std::exception& failure) {
            Q_EMIT failed(notices::text_of(failure, notices::notice_subject::saved_data, notices::file_use::write));
        }
    }
    Q_EMIT changed();
}

void monster_state::choose(const std::optional<std::string>& monster) {
    change({monster, hunted.get_rank(), hunted.uses_close_coating(), hunted.has_attacks()});
}

void monster_state::choose_rank(const user_data::hunt_rank rank) {
    change({hunted.get_name(), rank, hunted.uses_close_coating(), hunted.has_attacks()});
}

void monster_state::choose_close_coating(const bool used) {
    change({hunted.get_name(), hunted.get_rank(), used, hunted.has_attacks()});
}

void monster_state::choose_attacks(const bool attacks) {
    change({hunted.get_name(), hunted.get_rank(), hunted.uses_close_coating(), attacks});
}
