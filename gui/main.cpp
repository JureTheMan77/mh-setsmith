//
// The window program: imports the game from the player's ISO and, in later parts, searches for armor sets.
//

#include <QApplication>
#include <QSettings>

#include "app_files.h"
#include "contrast_style.h"
#include "main_window.h"
#include "program_icon.h"

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QApplication::setStyle(new contrast_style);
    QCoreApplication::setApplicationName("setsmith");
    QApplication::setWindowIcon(program_icon());
    QCoreApplication::setApplicationVersion("0.1");
    // portable: the game data, the saved searches and the settings stay beside the program
    const app_files files = app_files::beside(QCoreApplication::applicationDirPath());
    QSettings settings(to_qstring(files.get_settings()), QSettings::IniFormat);
    main_window window(files, settings);
    window.show();
    return QApplication::exec();
}
