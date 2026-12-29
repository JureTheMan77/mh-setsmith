//
// The monster the damage is for, its rank and how it is fought, one for the whole program: Choose Weapon changes it, the cards follow
//

#ifndef SETSMITH_MONSTER_STATE_H
#define SETSMITH_MONSTER_STATE_H

#include <filesystem>
#include <optional>
#include <string>

#include <QObject>

#include "notices/notice_text.h"
#include "user_data/hunted_monster.h"

class monster_state : public QObject {
    Q_OBJECT

private:
    std::optional<std::filesystem::path> file;
    user_data::hunted_monster hunted;

    void change(user_data::hunted_monster wanted);

public:
    explicit monster_state(QObject* parent = nullptr);

    // reads the choice, without a file it lasts as long as this
    void set_file(std::optional<std::filesystem::path> new_file);

    // the game data may not have it
    [[nodiscard]] const user_data::hunted_monster& get() const {
        return hunted;
    }

    // nothing for no monster, the rest stays; holds even when it cannot be written
    void choose(const std::optional<std::string>& monster);
    void choose_rank(user_data::hunt_rank rank);
    void choose_close_coating(bool used);
    void choose_attacks(bool attacks);

Q_SIGNALS:
    void changed();
    void failed(const notices::notice_text& text);
};

#endif //SETSMITH_MONSTER_STATE_H
