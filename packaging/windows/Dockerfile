# Builds and packs the Windows release of setsmith: Fedora's MinGW GCC 16 crosses to 64-bit Windows,
# Qt 6.12.1 and SQLite 3.55.0 are compiled from their official sources, with CMake 4.5.2.
# Run it through packaging/build-release.sh, which passes SETSMITH_LTO and SETSMITH_NATIVE
# and builds the Linux image first: Qt's tools that run on the build machine come from there.
FROM fedora:44@sha256:15da97ed9aa94dd3d92c3925eb89520f6c80e07ea7ee24cba848d1f8b6912b3e

# exact versions, so the build fails loudly when Fedora withdraws one
# - the compiler for Windows, Ninja for Qt and make for the program: with Ninja, CMake prepares the C++ module std,
#   whose sources Fedora's MinGW names by a wrong path
# - what Qt's configuration (perl, python3) and Qt's own tools (glib2, libzstd, the C++ runtime) need
RUN dnf -y install \
        mingw64-gcc-c++-16.2.1-3.fc44 \
        mingw64-binutils-2.46.0-1.fc44 \
        mingw64-crt-13.0.0-3.fc44 \
        mingw64-headers-13.0.0-3.fc44 \
        mingw64-winpthreads-13.0.0-4.fc44 \
        ninja-build-1.13.2-2.fc44 \
        make-4.4.1-12.fc44 \
        perl-interpreter-5.42.3-525.fc44 \
        python3-3.14.11-1.fc44 \
        glib2-2.88.4-1.fc44 \
        libzstd-1.6.0-1.fc44 \
        xz-5.8.2-2.fc44 \
        zip-3.0-45.fc44 \
    && dnf clean all

ENV PATH=/opt/cmake/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    LANG=C.UTF-8 \
    HOME=/tmp

RUN curl -fsSL -o /tmp/cmake.tar.gz https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz \
    && echo "0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a  /tmp/cmake.tar.gz" | sha256sum -c - \
    && mkdir /opt/cmake \
    && tar -xzf /tmp/cmake.tar.gz -C /opt/cmake --strip-components=1 \
    && rm /tmp/cmake.tar.gz

COPY mingw64.cmake /opt/mingw64.cmake

# SQLite 3.55.0 from the official amalgamation, as a static library, with -O3 and SETSMITH_NATIVE but without LTO,
# as for Linux
ARG SETSMITH_NATIVE=OFF
RUN mkdir -p /tmp/sqlite /opt/sqlite/include /opt/sqlite/lib && cd /tmp/sqlite \
    && curl -fsSL -o sqlite.zip https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip \
    && echo "c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782  sqlite.zip" | sha256sum -c - \
    && cmake -E tar xf sqlite.zip \
    && cp sqlite-amalgamation-3550000/sqlite3.h sqlite-amalgamation-3550000/sqlite3ext.h /opt/sqlite/include/ \
    && flags=-O3 \
    && if [ "$SETSMITH_NATIVE" = ON ]; then flags="$flags -march=native -mtune=native"; fi \
    && x86_64-w64-mingw32-gcc $flags -c sqlite-amalgamation-3550000/sqlite3.c -o sqlite3.o \
    && x86_64-w64-mingw32-ar rcs /opt/sqlite/lib/libsqlite3.a sqlite3.o \
    && cd / && rm -r /tmp/sqlite

# Qt 6.12.1 from the official sources with the switches of the Linux image, moc, rcc and uic come from that image's Qt.
# Without LTO: against GCC bug 49001, qsimd_p.h defines assembler macros in every file that includes it, and LTO puts
# several such files into one, where the assembler finds each macro defined twice
COPY --from=setsmith-build-linux /opt/qt /opt/qt-host
RUN mkdir -p /tmp/qt && cd /tmp/qt \
    && base=https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules \
    && for module in qtbase qtsvg; do curl -fsSL -O "$base/$module-everywhere-src-6.12.1.tar.xz"; done \
    && printf '%s\n' \
        "cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53  qtbase-everywhere-src-6.12.1.tar.xz" \
        "6a7157a9a0556a129ae6582c7fbe57a0d6c0b83083cfcbd38d5d4a93b30c46e1  qtsvg-everywhere-src-6.12.1.tar.xz" \
        | sha256sum -c - \
    && for module in qtbase qtsvg; do tar -xJf "$module-everywhere-src-6.12.1.tar.xz"; done \
    && native= \
    && if [ "$SETSMITH_NATIVE" = ON ]; then native="-march=native -mtune=native"; fi \
    && cmake -S qtbase-everywhere-src-6.12.1 -B build-qtbase -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE=/opt/mingw64.cmake -DQT_HOST_PATH=/opt/qt-host \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/qt-mingw \
        -DCMAKE_C_FLAGS="$native" -DCMAKE_CXX_FLAGS="$native" \
        -DFEATURE_optimize_full=ON \
        -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TESTS=OFF \
        -DFEATURE_icu=OFF -DFEATURE_sql=OFF \
        -DFEATURE_system_jpeg=OFF -DFEATURE_system_png=OFF -DFEATURE_system_pcre2=OFF -DFEATURE_system_zlib=OFF \
        -DFEATURE_system_freetype=OFF -DFEATURE_system_harfbuzz=OFF -DFEATURE_system_doubleconversion=OFF \
    && cmake --build build-qtbase \
    && cmake --install build-qtbase \
    && cmake -S qtsvg-everywhere-src-6.12.1 -B build-qtsvg -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE=/opt/mingw64.cmake -DQT_HOST_PATH=/opt/qt-host \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/qt-mingw \
        -DCMAKE_C_FLAGS="$native" -DCMAKE_CXX_FLAGS="$native" \
    && cmake --build build-qtsvg \
    && cmake --install build-qtsvg \
    && for module in qtbase qtsvg; do \
        grep -q -- ' -O3' "build-$module/build.ninja" \
        || { echo "Qt $module is not built with -O3" >&2; exit 1; }; \
    done \
    && { grep -Eq '^ *ICU \.+ no$' build-qtbase/config.summary || { echo "Qt is built with ICU" >&2; exit 1; }; } \
    && for plugin in platforms/qwindows.dll styles/qmodernwindowsstyle.dll iconengines/qsvgicon.dll \
        imageformats/qsvg.dll; do \
        test -f "/opt/qt-mingw/plugins/$plugin" || { echo "Qt has no plugin $plugin" >&2; exit 1; }; \
    done \
    && cp build-qtbase/config.summary /opt/qt-mingw/config-qtbase.summary \
    && for module in qtbase qtsvg; do \
        mkdir -p "/opt/qt-mingw/licenses/$module" && cp "$module-everywhere-src-6.12.1/LICENSES/"* "/opt/qt-mingw/licenses/$module/"; \
    done \
    && cd / && rm -r /tmp/qt

# CMake for Windows runs two of the tests there (cmake -P), the setsmith release does not hold it
RUN curl -fsSL -o /tmp/cmake-windows.zip https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-windows-x86_64.zip \
    && echo "146cb18047db605762c0ac1297fc52236d6d03ac0b866a40bbd680534d96d01d  /tmp/cmake-windows.zip" | sha256sum -c - \
    && cd /opt && cmake -E tar xf /tmp/cmake-windows.zip && mv cmake-4.5.2-windows-x86_64 cmake-windows \
    && rm -r cmake-windows/doc cmake-windows/man /tmp/cmake-windows.zip

# the notices of the code of others in Qt, which the Linux image gathers from the same sources
COPY --from=setsmith-build-linux /opt/licenses/qt /opt/licenses/qt

# the compiler of the texts, from the Linux image like the other tools of Qt
COPY --from=setsmith-build-linux /opt/lrelease /opt/lrelease
RUN /opt/lrelease/lrelease -version

# the source comes in on stdin and the build tree stays in the container; both are written by the host's uid
RUN mkdir -m 1777 /src /build
ARG SETSMITH_LTO=ON
ENV SETSMITH_LTO=$SETSMITH_LTO \
    SETSMITH_NATIVE=$SETSMITH_NATIVE
COPY deploy-files.txt /usr/local/share/deploy-files.txt
COPY build.sh /usr/local/bin/setsmith-build
