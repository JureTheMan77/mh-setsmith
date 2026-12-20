#include "goal_state.h"

#include <algorithm>
#include <exception>
#include <utility>

#include <QDateTime>

#include "notices/text_of.h"

goal_state::goal_state(QObject* parent) : QObject(parent) {
}

void goal_state::set_file(std::optional<std::filesystem::path> new_file) {
    file = std::move(new_file);
    if (read()) {
        Q_EMIT listed();
    }
}

bool goal_state::read() {
    try {
        goals = file.has_value() ? user_data::goal_records::open(*file).load_goals() : std::vector<user_data::goal_set>();
    }
    catch (const std::exception& failure) {
        error = notices::text_of(failure, notices::notice_subject::saved_data);
        Q_EMIT failed(error);
        return false;
    }
    return true;
}

bool goal_state::write(const std::function_ref<void(user_data::goal_records&)> change, const bool lists) {
    if (!file.has_value()) {
        return false;
    }
    try {
        user_data::goal_records store = user_data::goal_records::open(*file);
        change(store);
    }
    catch (const std::exception& failure) {
        error = notices::text_of(failure, notices::notice_subject::saved_data, notices::file_use::write);
        Q_EMIT failed(error);
        return false;
    }
    // the change is in the file, a failed read is reported on its own and lists nothing
    if (read() && lists) {
        Q_EMIT listed();
    }
    return true;
}

std::optional<int> goal_state::add(const std::string& name, const user_data::goal_content& content) {
    std::optional<int> id;
    const std::string now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    if (!write([&](user_data::goal_records& store) { id = store.add_goal(now, name, content); }, true)) {
        return std::nullopt;
    }
    return id;
}

bool goal_state::rename(const int id, const std::string& name) {
    return write([&](user_data::goal_records& store) { store.rename_goal(id, name); });
}

bool goal_state::set_weapon(const int id, const std::string& weapon_name) {
    return write([&](user_data::goal_records& store) { store.set_goal_weapon(id, weapon_name); }, true);
}

bool goal_state::set_way(const int id, const user_data::named_row_way& way) {
    return write([&](user_data::goal_records& store) { store.set_goal_way(id, way); });
}

bool goal_state::set_bowgun_target(const int id, const std::string& weapon_name, const data_structures::bowgun_state& target) {
    return write([&](user_data::goal_records& store) { store.set_goal_bowgun_target(id, weapon_name, target); });
}

bool goal_state::remove(const int id) {
    const auto found = std::ranges::find(goals, id, &user_data::goal_set::get_id);
    if (found == goals.end()) {
        return false;
    }
    const user_data::goal_set goal = *found;
    if (!write([&](user_data::goal_records& store) { store.remove_goal(id); }, true)) {
        return false;
    }
    Q_EMIT removed(goal);
    return true;
}

bool goal_state::restore(const user_data::goal_set& goal) {
    return write([&](user_data::goal_records& store) { (void) store.add_goal(goal.get_saved_at(), goal.get_name(), goal.get_content()); }, true);
}

bool goal_state::contains(const user_data::goal_content& content) const {
    return std::ranges::any_of(goals, [&content](const user_data::goal_set& goal) { return goal.get_content().is_same_set(content); });
}
