//
// The monster the damage is for, its rank and how it is fought, one for the whole program: Choose Weapon changes it, the cards follow
//

#ifndef SETSMITH_MONSTER_STATE_H
#define SETSMITH_MONSTER_STATE_H

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include <QObject>
#include <QString>

#include "damage/monster_list.h"
#include "notices/notice_text.h"
#include "user_data/hunted_monster.h"

class monster_state : public QObject {
    Q_OBJECT

private:
    std::optional<std::filesystem::path> file;
    user_data::hunted_monster hunted;
    std::shared_ptr<const user_data::monster_list> monsters = std::make_shared<const user_data::monster_list>();
    QString fight_line;

    void change(user_data::hunted_monster wanted);

public:
    explicit monster_state(QObject* parent = nullptr);

    // reads the choice, without a file it lasts as long as this
    void set_file(std::optional<std::filesystem::path> new_file);

    // the game data may not have it
    [[nodiscard]] const user_data::hunted_monster& get() const {
        return hunted;
    }

    // of the game data, again after the fights of each monster
    void set_monsters(std::shared_ptr<const user_data::monster_list> list);

    // what the damage is counted against, target::none() without a monster; there is no damage before it is simulated
    [[nodiscard]] user_data::target get_target() const {
        return monsters->target_of(hunted);
    }

    // why there is no damage yet, empty when nothing is missing
    void set_fight_line(const QString& line);

    [[nodiscard]] const QString& get_fight_line() const {
        return fight_line;
    }

    // nothing for no monster, the rest stays; holds even when it cannot be written
    void choose(const std::optional<std::string>& monster);
    void choose_rank(user_data::hunt_rank rank);
    void choose_close_coating(bool used);
    void choose_attacks(bool attacks);

Q_SIGNALS:
    void changed();
    void fight_line_changed();
    void failed(const notices::notice_text& text);
};

#endif //SETSMITH_MONSTER_STATE_H
