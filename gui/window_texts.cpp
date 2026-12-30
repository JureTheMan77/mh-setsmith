#include "window_texts.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace {
    // lrelease makes it from texts/setsmith_en.ts as the program is built
    constexpr unsigned char texts[] = {
#embed "setsmith_en.qm"
    };
}

window_texts::window_texts(const QString& folder) {
    if (built_in.load(texts, sizeof texts)) {
        QCoreApplication::installTranslator(&built_in);
    }
    if (folder.isEmpty()) {
        return;
    }
    const QString path = QDir(folder).filePath(FILE_NAME);
    if (!QFileInfo::exists(path)) {
        return;
    }
    // the last one installed is asked first
    file_broken = !from_file.load(path) || !QCoreApplication::installTranslator(&from_file);
}
