# Fedora's MinGW-w64 GCC for 64-bit Windows, with msvcrt.dll, POSIX threads and SEH exceptions, as Qt's own MinGW builds
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)
# the archiver with the LTO plugin: with make, CMake puts the objects of a program into an archive before linking
set(CMAKE_AR x86_64-w64-mingw32-gcc-ar)

# headers, libraries and packages for Windows only, programs of the build machine only
set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32/sys-root/mingw /opt/qt-mingw)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
