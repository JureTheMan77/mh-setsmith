//
// The goals of the user file, shared by the saved sets, the goal cards and the Save set buttons.
//

#ifndef SETSMITH_GOAL_STATE_H
#define SETSMITH_GOAL_STATE_H

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <QObject>
#include <QString>

#include "data_structures/bowgun_state.h"
#include "notices/notice_text.h"
#include "user_data/goal_content.h"
#include "user_data/goal_set.h"
#include "user_data/named_row_way.h"
#include "user_data/goal_records.h"

class goal_state : public QObject {
    Q_OBJECT

private:
    std::optional<std::filesystem::path> file;
    std::vector<user_data::goal_set> goals;
    notices::notice_text error{"", ""};

    // reads the goals again; false after a failure
    bool read();
    // a change of the file, read back at once, lists tells whether it changes the list of goals; false when the change failed or without a file
    bool write(std::function_ref<void(user_data::goal_records&)> change, bool lists = false);

public:
    explicit goal_state(QObject* parent = nullptr);

    // reads the goals, without a file there are none
    void set_file(std::optional<std::filesystem::path> new_file);

    // newest first
    [[nodiscard]] const std::vector<user_data::goal_set>& get() const {
        return goals;
    }

    // saved now, the id of the new goal
    std::optional<int> add(const std::string& name, const user_data::goal_content& content);
    bool rename(int id, const std::string& name);
    // the weapon name, empty for no weapon
    bool set_weapon(int id, const std::string& weapon_name);
    bool set_way(int id, const user_data::named_row_way& way);
    bool set_bowgun_target(int id, const std::string& weapon_name, const data_structures::bowgun_state& target);
    // tells removed with the whole goal when it is gone
    bool remove(int id);
    // writes a removed goal again with its name, time and content
    bool restore(const user_data::goal_set& goal);
    // the text of the last failure
    [[nodiscard]] const notices::notice_text& last_error() const {
        return error;
    }

    [[nodiscard]] bool has_file() const {
        return file.has_value();
    }

    // a goal with the same set and weapon
    [[nodiscard]] bool contains(const user_data::goal_content& content) const;

Q_SIGNALS:
    // the list of goals changed: read, added, removed or a weapon changed
    void listed();
    void failed(const notices::notice_text& text);
    void removed(const user_data::goal_set& goal);
};

#endif //SETSMITH_GOAL_STATE_H
