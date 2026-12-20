#include "saved_search_state.h"

#include <exception>
#include <utility>

#include <QDateTime>

#include "notices/text_of.h"

saved_search_state::saved_search_state(QObject* parent) : QObject(parent) {
}

void saved_search_state::set_file(std::optional<std::filesystem::path> new_file) {
    file = std::move(new_file);
    if (read()) {
        Q_EMIT listed();
    }
}

bool saved_search_state::read() {
    try {
        searches = file.has_value() ? user_data::saved_searches::open(*file).list() : std::vector<user_data::search_summary>();
    }
    catch (const std::exception& failure) {
        error = notices::text_of(failure, notices::notice_subject::saved_data);
        Q_EMIT failed(error);
        return false;
    }
    return true;
}

bool saved_search_state::write(const std::function_ref<void(user_data::saved_searches&)> change, const bool tell) {
    if (!file.has_value()) {
        return false;
    }
    try {
        user_data::saved_searches store = user_data::saved_searches::open(*file);
        change(store);
    }
    catch (const std::exception& failure) {
        error = notices::text_of(failure, notices::notice_subject::saved_data, notices::file_use::write);
        if (tell) {
            Q_EMIT failed(error);
        }
        return false;
    }
    // the change is in the file, a failed read is reported on its own and lists nothing
    if (read()) {
        Q_EMIT listed();
    }
    return true;
}

std::optional<int> saved_search_state::save(const std::string& name, const user_data::search_conditions& conditions, const std::vector<user_data::saved_set>& sets) {
    std::optional<int> id;
    const std::string now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate).toStdString();
    if (!write([&](user_data::saved_searches& store) { id = store.save(now, name, conditions, sets); }, false)) {
        return std::nullopt;
    }
    return id;
}

std::optional<user_data::saved_search> saved_search_state::load(const int id) {
    if (!file.has_value()) {
        return std::nullopt;
    }
    try {
        return user_data::saved_searches::open(*file).load(id);
    }
    catch (const std::exception& failure) {
        error = notices::text_of(failure, notices::notice_subject::saved_data);
        Q_EMIT failed(error);
        return std::nullopt;
    }
}

bool saved_search_state::rename(const int id, const std::string& name) {
    return write([&](user_data::saved_searches& store) { store.rename(id, name); });
}

bool saved_search_state::remove(const int id) {
    const std::optional<user_data::saved_search> search = load(id);
    if (!search.has_value() || !write([&](user_data::saved_searches& store) { store.remove(id); })) {
        return false;
    }
    Q_EMIT removed(*search);
    return true;
}

bool saved_search_state::restore(const user_data::saved_search& search) {
    return write([&](user_data::saved_searches& store) { (void) store.save(search.get_saved_at(), search.get_name(), search.get_conditions(), search.get_sets()); });
}
