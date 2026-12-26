#include "owned_state.h"

#include <algorithm>

#include <exception>
#include <utility>

#include "monster_state.h"
#include "notices/text_of.h"

owned_state::owned_state(QObject* parent) : QObject(parent), monster(new monster_state(this)) {
    connect(monster, &monster_state::failed, this, &owned_state::failed);
}

void owned_state::set_file(std::optional<std::filesystem::path> new_file) {
    file = std::move(new_file);
    monster->set_file(file);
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
    locked.clear();
    Q_EMIT changed();
    return true;
}

bool owned_state::is_locked(const std::shared_ptr<const user_data::loaded_game>& game, const exclusion_kind kind, const std::string& name,
                            const search_logic::hunter_sex sex) {
    if (!owned.get_progress().has_value()) {
        return false;
    }
    if (locked_game != game) {
        locked.clear();
        locked_game = game;
    }
    auto known = locked.find(sex);
    if (known == locked.end()) {
        known = locked.emplace(sex, user_data::find_out_of_reach(*game, owned, sex)).first;
    }
    return std::ranges::binary_search(kind == exclusion_kind::piece ? known->second.get_pieces() : known->second.get_decorations(), name);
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

bool owned_state::set_material(const std::string& name, const int count) {
    return write([&](user_data::owned_records& store) { store.set_material(name, count); });
}

bool owned_state::set_money(const int money) {
    return write([&](user_data::owned_records& store) { store.set_money(money); });
}

bool owned_state::set_decoration(const std::string& name, const int count) {
    const auto found = std::ranges::find(owned.get_decorations(), name, &user_data::owned_decoration::get_name);
    const int attached = found != owned.get_decorations().end() ? found->get_attached() : 0;
    return write([&](user_data::owned_records& store) { store.set_decoration(name, std::max(0, count - attached), attached); });
}
