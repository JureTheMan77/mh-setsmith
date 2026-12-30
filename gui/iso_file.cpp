#include "iso_file.h"

#include <QDateTime>
#include <QFileInfo>
#include <QSettings>

namespace {
    const QString PATH = "iso/path";
    const QString SIZE = "iso/size";
    const QString MODIFIED = "iso/modified";
}

iso_file iso_file::of(const QString& path) {
    const QFileInfo found(path);
    return {path, found.size(), found.lastModified().toSecsSinceEpoch()};
}

iso_file iso_file::from(const QSettings& settings) {
    return {settings.value(PATH).toString(), settings.value(SIZE, -1).toLongLong(), settings.value(MODIFIED, -1).toLongLong()};
}

void iso_file::remember(QSettings& settings) const {
    settings.setValue(PATH, path);
    settings.setValue(SIZE, size);
    settings.setValue(MODIFIED, modified);
}

bool iso_file::is_there() const {
    return !path.isEmpty() && QFileInfo(path).isFile() && of(path) == *this;
}
