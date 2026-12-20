//
// The saved searches of the user file for the window: the list, saving, renaming, deleting and bringing back.
//

#ifndef SETSMITH_SAVED_SEARCH_STATE_H
#define SETSMITH_SAVED_SEARCH_STATE_H

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <QObject>

#include "notices/notice_text.h"
#include "user_data/saved_search.h"
#include "user_data/search_summary.h"
#include "user_data/saved_searches.h"

class saved_search_state : public QObject {
    Q_OBJECT

private:
    std::optional<std::filesystem::path> file;
    std::vector<user_data::search_summary> searches;
    notices::notice_text error{"", ""};

    // reads the list again; false after a failure
    bool read();
    // a change of the file, the list read back at once; false when the change failed or without a file; tell sends failed
    bool write(std::function_ref<void(user_data::saved_searches&)> change, bool tell = true);

public:
    explicit saved_search_state(QObject* parent = nullptr);

    // reads the list, without a file there are no searches
    void set_file(std::optional<std::filesystem::path> new_file);

    // newest first
    [[nodiscard]] const std::vector<user_data::search_summary>& get() const {
        return searches;
    }

    // saved now, the id of the new search; a failure is not told, Save is the window's and it shows last_error
    std::optional<int> save(const std::string& name, const user_data::search_conditions& conditions, const std::vector<user_data::saved_set>& sets);
    // nothing when it is gone or cannot be read; a failure is told
    [[nodiscard]] std::optional<user_data::saved_search> load(int id);
    bool rename(int id, const std::string& name);
    // tells removed with the whole search when it is gone
    bool remove(int id);
    // writes a removed search again with its name, time, conditions and sets
    bool restore(const user_data::saved_search& search);

    [[nodiscard]] const notices::notice_text& last_error() const {
        return error;
    }

    [[nodiscard]] bool has_file() const {
        return file.has_value();
    }

Q_SIGNALS:
    void listed();
    void failed(const notices::notice_text& text);
    void removed(const user_data::saved_search& search);
};

#endif //SETSMITH_SAVED_SEARCH_STATE_H
