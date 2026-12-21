#include "app_files.h"

#include <QDir>
#include <QFileInfo>

std::filesystem::path to_path(const QString& text) {
    return {text.toStdU16String()};
}

QString to_qstring(const std::filesystem::path& path) {
    return QString::fromStdU16String(path.u16string());
}

QString program_directory(const QString& appimage, const QString& appdir, const QString& application_directory) {
    // a program that starts from an AppImage hands its variables on, so the names alone do not tell
    if (appimage.isEmpty() || appdir.isEmpty() || !application_directory.startsWith(appdir + "/")) {
        return application_directory;
    }
    // path, not absolutePath: the AppImage runtime gives an absolute path, and absolutePath would add a drive on Windows
    return QFileInfo(appimage).path();
}

app_files app_files::in(const QString& directory) {
    QDir().mkpath(directory);
    const std::filesystem::path base = to_path(directory);
    return {base / "game-data.sqlite3", base / "user-data.sqlite3", base / "settings.ini"};
}

app_files app_files::beside(const QString& program_directory) {
    return in(QDir(program_directory).filePath("data"));
}
