#include "monster_state.h"

#include <exception>
#include <utility>

#include "notices/text_of.h"
#include "user_data/chosen_monster.h"

monster_state::monster_state(QObject* parent) : QObject(parent) {
}

void monster_state::set_file(std::optional<std::filesystem::path> new_file) {
    file = std::move(new_file);
    std::optional<std::string> kept;
    try {
        kept = file ? user_data::chosen_monster::open(*file).load() : std::nullopt;
    }
    catch (const std::exception& failure) {
        Q_EMIT failed(notices::text_of(failure, notices::notice_subject::saved_data));
    }
    if (kept != name) {
        name = kept;
        Q_EMIT changed();
    }
}

void monster_state::choose(const std::optional<std::string>& monster) {
    if (monster == name) {
        return;
    }
    name = monster;
    if (file) {
        try {
            user_data::chosen_monster::open(*file).save(name);
        }
        catch (const std::exception& failure) {
            Q_EMIT failed(notices::text_of(failure, notices::notice_subject::saved_data, notices::file_use::write));
        }
    }
    Q_EMIT changed();
}
