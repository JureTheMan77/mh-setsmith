#include "owned_state.h"

#include <exception>
#include <utility>

#include "notices/text_of.h"

owned_state::owned_state(QObject* parent) : QObject(parent) {
}

void owned_state::set_file(std::optional<std::filesystem::path> new_file) {
    file = std::move(new_file);
    (void) reload();
}

bool owned_state::reload() {
    try {
        owned = file.has_value() ? user_data::owned_records::open(*file).load_owned() : user_data::owned_list({}, {}, {}, {});
    }
    catch (const std::exception& failure) {
        Q_EMIT failed(notices::text_of(failure, notices::notice_subject::saved_data));
        return false;
    }
    Q_EMIT changed();
    return true;
}

bool owned_state::write(const std::function_ref<void(user_data::owned_records&)> change) {
    if (!file.has_value()) {
        return false;
    }
    try {
        user_data::owned_records store = user_data::owned_records::open(*file);
        change(store);
    }
    catch (const std::exception& failure) {
        Q_EMIT failed(notices::text_of(failure, notices::notice_subject::saved_data, notices::file_use::write));
        return false;
    }
    return reload();
}

bool owned_state::set_armor(const int type, const std::string& name, const bool is_owned) {
    return write([&](user_data::owned_records& store) { store.set_armor(type, name, is_owned ? std::optional<int>(0) : std::nullopt); });
}

bool owned_state::set_weapon(const bool ranged, const std::string& name, const bool is_owned, const bool bowgun) {
    using bowgun_state = std::optional<data_structures::bowgun_state>;
    return write([&](user_data::owned_records& store) {
        store.set_weapon(ranged, name, is_owned ? std::optional<bowgun_state>(bowgun ? bowgun_state(data_structures::bowgun_state()) : std::nullopt) : std::nullopt);
    });
}
