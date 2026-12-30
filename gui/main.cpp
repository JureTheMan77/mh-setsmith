//
// The window program: imports the game from the player's ISO and, in later parts, searches for armor sets.
//

#include <QApplication>
#include <QFileInfo>
#include <QSettings>

#include "app_files.h"
#include "contrast_style.h"
#include "desktop_palette.h"
#include "main_window.h"
#include "program_icon.h"
#include "window_texts.h"

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QApplication::setStyle(new contrast_style);
#ifdef Q_OS_LINUX
    const desktop_palette palette;
#endif
    QCoreApplication::setApplicationName("setsmith");
    // the name of setsmith.desktop, where Wayland desktops look for the icon of the window
    QGuiApplication::setDesktopFileName("setsmith");
    QApplication::setWindowIcon(program_icon());
    QCoreApplication::setApplicationVersion(SETSMITH_VERSION);
    // portable: the game data, the saved searches and the settings stay beside the program, or beside the AppImage it runs from
    const QString appdir = QFileInfo(qEnvironmentVariable("APPDIR")).canonicalFilePath();
    const QString folder = program_directory(qEnvironmentVariable("APPIMAGE"), appdir, QCoreApplication::applicationDirPath());
    const window_texts texts(folder);
    const app_files files = app_files::beside(folder);
    QSettings settings(to_qstring(files.get_settings()), QSettings::IniFormat);
    main_window window(files, settings);
    if (texts.is_file_broken()) {
        window.tell_broken_texts();
    }
    window.show();
    return QApplication::exec();
}
