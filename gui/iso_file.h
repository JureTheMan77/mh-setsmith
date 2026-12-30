//
// The ISO of the last import, by its path, size and time: another file at the same path is another ISO.
//

#ifndef SETSMITH_ISO_FILE_H
#define SETSMITH_ISO_FILE_H

#include <utility>

#include <QString>
#include <QtTypes>

class QSettings;

class iso_file {
private:
    //// these fields cannot be changed
    QString path;
    qint64 size;
    qint64 modified; // in seconds, not every disk keeps more
    ////

    iso_file(QString path, const qint64 size, const qint64 modified) : path(std::move(path)), size(size), modified(modified) {
    }

public:
    // as it is now, reads the disk
    [[nodiscard]] static iso_file of(const QString& path);
    // the remembered one, without a path when there was none
    [[nodiscard]] static iso_file from(const QSettings& settings);

    void remember(QSettings& settings) const;

    [[nodiscard]] const QString& get_path() const {
        return path;
    }

    // still the same file. Reads the disk, which may be far away, so not for the thread of the window.
    [[nodiscard]] bool is_there() const;

    // the same ISO, wherever it is
    [[nodiscard]] bool has_content_of(const iso_file& other) const {
        return size == other.size && modified == other.modified;
    }

    bool operator==(const iso_file&) const = default;
};

#endif //SETSMITH_ISO_FILE_H
