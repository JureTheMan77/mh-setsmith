# Builds Qt's GTK 3 theme plugin from the qtbase sources against the Qt of the image, so that Qt need not be built
# again with GTK. The AppImage takes the plugin but not GTK: it loads where the system has GTK 3.
#   cmake -S . -B build -DCMAKE_PREFIX_PATH=/opt/qt -DQT_GTK3_SOURCE=<qtbase>/src/plugins/platformthemes/gtk3
cmake_minimum_required(VERSION 3.22)
project(qgtk3 LANGUAGES CXX)

# the private headers tie the plugin to this build of Qt, which is the one the AppImage carries
set(QT_NO_PRIVATE_MODULE_WARNING ON)

find_package(Qt6 6.12.1 EXACT REQUIRED COMPONENTS Core CorePrivate Gui GuiPrivate DBus)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)
find_package(X11 REQUIRED)
set(CMAKE_AUTOMOC ON)

# the sources and settings of src/plugins/platformthemes/gtk3/CMakeLists.txt in qtbase
qt_add_plugin(qgtk3 SHARED PLUGIN_TYPE platformthemes CLASS_NAME QGtk3ThemePlugin)
target_sources(qgtk3 PRIVATE
    ${QT_GTK3_SOURCE}/main.cpp
    ${QT_GTK3_SOURCE}/qgtk3dialoghelpers.cpp ${QT_GTK3_SOURCE}/qgtk3dialoghelpers.h
    ${QT_GTK3_SOURCE}/qgtk3theme.cpp ${QT_GTK3_SOURCE}/qgtk3theme.h
    ${QT_GTK3_SOURCE}/qgtk3interface.cpp ${QT_GTK3_SOURCE}/qgtk3interface_p.h
    ${QT_GTK3_SOURCE}/qgtk3storage.cpp ${QT_GTK3_SOURCE}/qgtk3storage_p.h
    ${QT_GTK3_SOURCE}/qgtk3json.cpp ${QT_GTK3_SOURCE}/qgtk3json_p.h)
target_compile_definitions(qgtk3 PRIVATE GDK_VERSION_MIN_REQUIRED=GDK_VERSION_3_6)
target_link_libraries(qgtk3 PRIVATE PkgConfig::GTK3 Qt6::Core Qt6::CorePrivate Qt6::Gui Qt6::GuiPrivate Qt6::DBus X11::X11)
# Qt beside the plugins, as the RUNPATH of Qt's own plugins in the AppImage
set_target_properties(qgtk3 PROPERTIES INSTALL_RPATH "\$ORIGIN/../../lib")
install(TARGETS qgtk3 LIBRARY DESTINATION plugins/platformthemes)
