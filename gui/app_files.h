//
// Where the window program keeps its files, and the conversions between Qt and std paths.
// The program is portable: everything lies in a folder data beside it.
//

#ifndef SETSMITH_APP_FILES_H
#define SETSMITH_APP_FILES_H
#include <filesystem>
#include <utility>

#include <QString>

// through UTF-16, so names outside ASCII survive on every system
[[nodiscard]] std::filesystem::path to_path(const QString& text);
[[nodiscard]] QString to_qstring(const std::filesystem::path& path);

// the folder data lies beside: the AppImage file's when the program lies in appdir, where that one is unpacked, else the program's own
[[nodiscard]] QString program_directory(const QString& appimage, const QString& appdir, const QString& application_directory);

class app_files {
private:
    // replaced as a whole by every import
    std::filesystem::path game_data;
    // the player's saved searches, never touched by an import
    std::filesystem::path user_data;
    // the remembered ISO and the time of the import
    std::filesystem::path settings;

public:
    app_files(std::filesystem::path game_data, std::filesystem::path user_data, std::filesystem::path settings)
        : game_data(std::move(game_data)), user_data(std::move(user_data)), settings(std::move(settings)) {
    }

    // all files in this directory, which is created when it does not exist
    [[nodiscard]] static app_files in(const QString& directory);
    // all files in the folder data beside the program
    [[nodiscard]] static app_files beside(const QString& program_directory);

    [[nodiscard]] const std::filesystem::path& get_game_data() const {
        return game_data;
    }

    [[nodiscard]] const std::filesystem::path& get_user_data() const {
        return user_data;
    }

    [[nodiscard]] const std::filesystem::path& get_settings() const {
        return settings;
    }
};

#endif //SETSMITH_APP_FILES_H
