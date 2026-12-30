//
// The texts of the window, which the code names by an id: qtTrId("results.no-sets-yet").
// They are written in texts/setsmith_en.ts and built into the program; setsmith_en.qm beside the program changes them.
//

#ifndef SETSMITH_WINDOW_TEXTS_H
#define SETSMITH_WINDOW_TEXTS_H

#include <QString>
#include <QTranslator>

// in use as long as it lives, over the ones made before it
class window_texts {
private:
    QTranslator built_in;
    QTranslator from_file;
    bool file_broken = false;

public:
    static constexpr const char* FILE_NAME = "setsmith_en.qm";

    // needs the application; without a folder only the texts of the program
    explicit window_texts(const QString& folder = {});

    // the folder has the file, but Qt cannot read it
    [[nodiscard]] bool is_file_broken() const {
        return file_broken;
    }
};

#endif //SETSMITH_WINDOW_TEXTS_H
