//
// The monster the damage is for, one for the whole program: Choose Weapon changes it, the cards follow
//

#ifndef SETSMITH_MONSTER_STATE_H
#define SETSMITH_MONSTER_STATE_H

#include <filesystem>
#include <optional>
#include <string>

#include <QObject>

#include "notices/notice_text.h"

class monster_state : public QObject {
    Q_OBJECT

private:
    std::optional<std::filesystem::path> file;
    std::optional<std::string> name;

public:
    explicit monster_state(QObject* parent = nullptr);

    // reads the choice, without a file it lasts as long as this
    void set_file(std::optional<std::filesystem::path> new_file);

    // nothing for no monster; the game data may not have it
    [[nodiscard]] const std::optional<std::string>& get_name() const {
        return name;
    }

    // holds even when it cannot be written
    void choose(const std::optional<std::string>& monster);

Q_SIGNALS:
    void changed();
    void failed(const notices::notice_text& text);
};

#endif //SETSMITH_MONSTER_STATE_H
