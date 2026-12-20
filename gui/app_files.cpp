#include "app_files.h"

#include <QDir>

std::filesystem::path to_path(const QString& text) {
    return {text.toStdU16String()};
}

QString to_qstring(const std::filesystem::path& path) {
    return QString::fromStdU16String(path.u16string());
}

app_files app_files::in(const QString& directory) {
    QDir().mkpath(directory);
    const std::filesystem::path base = to_path(directory);
    return {base / "game-data.sqlite3", base / "user-data.sqlite3", base / "settings.ini"};
}

app_files app_files::beside(const QString& program_directory) {
    return in(QDir(program_directory).filePath("data"));
}
