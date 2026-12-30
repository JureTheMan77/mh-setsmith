# Builds, tests and packs the Linux release of setsmith: GCC 16 from gcc-toolset-16 on glibc 2.34,
# Qt 6.12.1 and SQLite 3.55.0 compiled from their official sources, and CMake 4.5.2.
# Run it through packaging/build-release.sh, which passes SETSMITH_LTO and SETSMITH_NATIVE.
FROM almalinux:9.9@sha256:02df05719ef287ebd0df0a1eedb9172a00bd70703aed7b25660e426b8e0d6047

# exact versions, so the build fails loudly when AlmaLinux withdraws one
# - the compiler and Ninja
# - what Qt is built with: xcb, xkbcommon, Wayland, OpenGL, fontconfig, freetype, glib and D-Bus (the desktop portal);
#   the libraries come along, the tests need them and the AppImage takes them or leaves them to the system
# - a font for the window tests on the offscreen platform
RUN dnf -y --enablerepo=crb install \
        gcc-toolset-16-gcc-c++-16.2.1-1.4.el9_9 \
        gcc-toolset-16-binutils-2.46-2.el9 \
        ninja-build-1.10.2-6.el9 \
        libxcb-devel-1.13.1-9.el9 \
        xcb-util-devel-0.4.0-19.el9 \
        xcb-util-cursor-devel-0.1.4-3.el9 \
        xcb-util-image-devel-0.4.0-19.el9 \
        xcb-util-keysyms-devel-0.4.0-17.el9 \
        xcb-util-renderutil-devel-0.3.9-20.el9 \
        xcb-util-wm-devel-0.4.1-22.el9 \
        libxkbcommon-devel-1.0.3-4.el9 \
        libxkbcommon-x11-devel-1.0.3-4.el9 \
        libX11-devel-1.8.12-1.el9_9.1 \
        wayland-devel-1.21.0-1.el9 \
        libglvnd-devel-1.3.4-1.el9 \
        fontconfig-devel-2.14.0-2.el9_1 \
        freetype-devel-2.10.4-10.el9_5 \
        glib2-devel-2.68.4-29.el9_9.2 \
        dbus-devel-1.12.20-10.el9_9.1 \
        zlib-devel-1.2.11-40.el9 \
        libzstd-devel-1.5.5-1.el9_9.1 \
        dejavu-sans-fonts-2.37-18.el9 \
    && dnf clean all

# only PATH from gcc-toolset's enable: the programs and the tests run on the system libstdc++, as on a player's machine
ENV PATH=/opt/rh/gcc-toolset-16/root/usr/bin:/opt/cmake/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    LANG=C.UTF-8 \
    HOME=/tmp

RUN curl -fsSL -o /tmp/cmake.tar.gz https://github.com/Kitware/CMake/releases/download/v4.5.2/cmake-4.5.2-linux-x86_64.tar.gz \
    && echo "0a00a79ae6bf9f829d9b88a9b1a770db7a5d6fc188cc18cdec698916ec9c257a  /tmp/cmake.tar.gz" | sha256sum -c - \
    && mkdir /opt/cmake \
    && tar -xzf /tmp/cmake.tar.gz -C /opt/cmake --strip-components=1 \
    && rm /tmp/cmake.tar.gz

# the same switches as the program's: -O3 always, LTO with SETSMITH_LTO, tuning for this CPU with SETSMITH_NATIVE
ARG SETSMITH_LTO=ON
ARG SETSMITH_NATIVE=OFF

# Qt 6.12.1 from the official sources; the bundled image, regex, shaping and number libraries as in Qt's own builds,
# no ICU (the program needs nothing that depends on it)
RUN mkdir -p /tmp/qt && cd /tmp/qt \
    && base=https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules \
    && for module in qtbase qtsvg qtwayland; do curl -fsSL -O "$base/$module-everywhere-src-6.12.1.tar.xz"; done \
    && printf '%s\n' \
        "cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53  qtbase-everywhere-src-6.12.1.tar.xz" \
        "6a7157a9a0556a129ae6582c7fbe57a0d6c0b83083cfcbd38d5d4a93b30c46e1  qtsvg-everywhere-src-6.12.1.tar.xz" \
        "226cafcfd3b8c009f178d157d0772f902f6ee693ee39d219aba50eef0473c143  qtwayland-everywhere-src-6.12.1.tar.xz" \
        | sha256sum -c - \
    && for module in qtbase qtsvg qtwayland; do tar -xJf "$module-everywhere-src-6.12.1.tar.xz"; done \
    && native= \
    && if [ "$SETSMITH_NATIVE" = ON ]; then native="-march=native -mtune=native"; fi \
    && cmake -S qtbase-everywhere-src-6.12.1 -B build-qtbase -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/qt \
        -DCMAKE_C_FLAGS="$native" -DCMAKE_CXX_FLAGS="$native" \
        -DFEATURE_optimize_full=ON -DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE="$SETSMITH_LTO" \
        -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TESTS=OFF \
        -DFEATURE_icu=OFF -DFEATURE_sql=OFF -DFEATURE_libudev=OFF -DFEATURE_xcb=ON -DFEATURE_system_xcb_xinput=OFF \
        -DFEATURE_system_jpeg=OFF -DFEATURE_system_png=OFF -DFEATURE_system_pcre2=OFF \
        -DFEATURE_system_harfbuzz=OFF -DFEATURE_system_doubleconversion=OFF \
    && cmake --build build-qtbase \
    && cmake --install build-qtbase \
    && for module in qtsvg qtwayland; do \
        cmake -S "$module-everywhere-src-6.12.1" -B "build-$module" -G Ninja \
            -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/qt \
            -DCMAKE_C_FLAGS="$native" -DCMAKE_CXX_FLAGS="$native" \
            -DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE="$SETSMITH_LTO" \
        && cmake --build "build-$module" \
        && cmake --install "build-$module" || exit 1; \
    done \
    && for module in qtbase qtsvg qtwayland; do \
        grep -q -- ' -O3' "build-$module/build.ninja" \
        || { echo "Qt $module is not built with -O3" >&2; exit 1; }; \
        if [ "$SETSMITH_LTO" = ON ]; then grep -q -- ' -flto' "build-$module/build.ninja" \
            || { echo "Qt $module is not built with LTO" >&2; exit 1; }; fi; \
    done \
    && { grep -Eq '^ *ICU \.+ no$' build-qtbase/config.summary || { echo "Qt is built with ICU" >&2; exit 1; }; } \
    && for plugin in platforms/libqxcb.so platforms/libqwayland.so wayland-shell-integration/libxdg-shell.so \
        wayland-decoration-client/libadwaita.so xcbglintegrations/libqxcb-glx-integration.so \
        platformthemes/libqxdgdesktopportal.so iconengines/libqsvgicon.so imageformats/libqsvg.so \
        platforminputcontexts/libcomposeplatforminputcontextplugin.so; do \
        test -f "/opt/qt/plugins/$plugin" || { echo "Qt has no plugin $plugin" >&2; exit 1; }; \
    done \
    && cp build-qtbase/config.summary /opt/qt/config-qtbase.summary \
    && for module in qtbase qtsvg qtwayland; do \
        mkdir -p "/opt/qt/licenses/$module" && cp "$module-everywhere-src-6.12.1/LICENSES/"* "/opt/qt/licenses/$module/"; \
    done \
    && cd / && rm -r /tmp/qt

# SQLite 3.55.0 from the official amalgamation, as a static library, with -O3 and SETSMITH_NATIVE but without LTO:
# reoptimized at the program's link, GCC warns about two places in SQLite (-Wstringop-overflow, -Wstringop-overread)
RUN mkdir -p /tmp/sqlite /opt/sqlite/include /opt/sqlite/lib && cd /tmp/sqlite \
    && curl -fsSL -o sqlite.zip https://www.sqlite.org/2026/sqlite-amalgamation-3550000.zip \
    && echo "c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782  sqlite.zip" | sha256sum -c - \
    && cmake -E tar xf sqlite.zip \
    && cp sqlite-amalgamation-3550000/sqlite3.h sqlite-amalgamation-3550000/sqlite3ext.h /opt/sqlite/include/ \
    && flags="-O3 -fPIC" \
    && if [ "$SETSMITH_NATIVE" = ON ]; then flags="$flags -march=native -mtune=native"; fi \
    && gcc $flags -c sqlite-amalgamation-3550000/sqlite3.c -o sqlite3.o \
    && ar rcs /opt/sqlite/lib/libsqlite3.a sqlite3.o \
    && cd / && rm -r /tmp/sqlite

# linuxdeploy gathers the libraries of the window and its Qt plugins, appimagetool packs them with a fixed type 2 runtime;
# both are AppImages, without FUSE they unpack themselves to run; appimagetool needs file
RUN dnf -y install file-5.39-19.el9 && dnf clean all \
    && mkdir /opt/appimage && cd /opt/appimage \
    && curl -fsSL -o linuxdeploy https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage \
    && curl -fsSL -o appimagetool https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    && curl -fsSL -o runtime-x86_64 https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
    && printf '%s\n' \
        "c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d  linuxdeploy" \
        "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  appimagetool" \
        "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  runtime-x86_64" \
        | sha256sum -c - \
    && chmod +x linuxdeploy appimagetool

# the licenses of the libraries the AppImage takes from the system: three packages keep theirs among the documents,
# which the image leaves out, and three have none, so it comes from their sources (libxkbcommon-x11 shares libxkbcommon's)
RUN dnf -y --setopt=tsflags= reinstall lz4-libs-1.9.3-5.el9 libXau-1.0.9-8.el9 libXext-1.3.4-8.el9 && dnf clean all \
    && mkdir -p /opt/licenses/system/libxcb /opt/licenses/system/xcb-util-keysyms /opt/licenses/system/libxkbcommon-x11 \
    && cd /opt/licenses/system \
    && curl -fsSL -o libxcb/COPYING https://gitlab.freedesktop.org/xorg/lib/libxcb/-/raw/1.13.1/COPYING \
    && curl -fsSL -o keysyms.c https://gitlab.freedesktop.org/xorg/lib/libxcb-keysyms/-/raw/0.4.0/keysyms/keysyms.c \
    && printf '%s\n' \
        "c5ffbfeaa501071ceeb97b7de2c0d703fdaa35de01c0fb6cbac1c28453a3e9fd  libxcb/COPYING" \
        "669bf7579f844223d492f35008905ff1fd7b3fbb71a96ad3b1f5556e7fc1632f  keysyms.c" \
        | sha256sum -c - \
    && sed -n '1,/\*\//p' keysyms.c > xcb-util-keysyms/COPYING && rm keysyms.c \
    && cp /usr/share/licenses/libxkbcommon/LICENSE libxkbcommon-x11/
ENV APPIMAGE_EXTRACT_AND_RUN=1

# the notices of the code of others in Qt, from the same sources but apart from Qt's own layer, which takes minutes
COPY qt-notices.py /opt/licenses/qt-notices.py
RUN mkdir -p /tmp/qt && cd /tmp/qt \
    && base=https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules \
    && for module in qtbase qtsvg qtwayland; do curl -fsSL -O "$base/$module-everywhere-src-6.12.1.tar.xz"; done \
    && printf '%s\n' \
        "cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53  qtbase-everywhere-src-6.12.1.tar.xz" \
        "6a7157a9a0556a129ae6582c7fbe57a0d6c0b83083cfcbd38d5d4a93b30c46e1  qtsvg-everywhere-src-6.12.1.tar.xz" \
        "226cafcfd3b8c009f178d157d0772f902f6ee693ee39d219aba50eef0473c143  qtwayland-everywhere-src-6.12.1.tar.xz" \
        | sha256sum -c - \
    && for module in qtbase qtsvg qtwayland; do \
        mkdir -p "/opt/licenses/qt/$module" \
        && python3 /opt/licenses/qt-notices.py "$module-everywhere-src-6.12.1.tar.xz" "/opt/licenses/qt/$module/NOTICES.txt" \
        || exit 1; \
    done \
    && cd / && rm -r /tmp/qt

# Qt's GTK 3 theme plugin from the same qtbase, built against the Qt above: on a GTK desktop the portal theme takes it
# as its base, for the colours and fonts of the GTK theme; it loads GTK from the system and does not load without it;
# apart from /opt/qt, which the Windows image copies, so that Qt for Windows is not built again
COPY qgtk3/CMakeLists.txt /tmp/qgtk3/CMakeLists.txt
RUN dnf -y --enablerepo=crb install gtk3-devel-3.24.31-11.el9 && dnf clean all \
    && cd /tmp/qgtk3 \
    && curl -fsSL -O https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qtbase-everywhere-src-6.12.1.tar.xz \
    && echo "cd837bb9fd631e20439a04eaa0c2f252f19ad92fdf5adf10229d0fbc2fab2d53  qtbase-everywhere-src-6.12.1.tar.xz" | sha256sum -c - \
    && tar -xJf qtbase-everywhere-src-6.12.1.tar.xz qtbase-everywhere-src-6.12.1/src/plugins/platformthemes/gtk3 \
    && native= \
    && if [ "$SETSMITH_NATIVE" = ON ]; then native="-march=native -mtune=native"; fi \
    && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/qt -DCMAKE_INSTALL_PREFIX=/opt/qgtk3 \
        -DCMAKE_CXX_FLAGS="$native" -DCMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE="$SETSMITH_LTO" \
        -DQT_GTK3_SOURCE=/tmp/qgtk3/qtbase-everywhere-src-6.12.1/src/plugins/platformthemes/gtk3 \
    && cmake --build build \
    && cmake --install build \
    && { grep -q -- ' -O3' build/build.ninja || { echo "the GTK plugin is not built with -O3" >&2; exit 1; }; } \
    && if [ "$SETSMITH_LTO" = ON ]; then grep -q -- ' -flto' build/build.ninja \
        || { echo "the GTK plugin is not built with LTO" >&2; exit 1; }; fi \
    && { test -f /opt/qgtk3/plugins/platformthemes/libqgtk3.so || { echo "the GTK plugin is not installed" >&2; exit 1; }; } \
    && cd / && rm -r /tmp/qgtk3

# lrelease, which compiles the texts of the window, from the sources of Qt's tools; it runs only during the build;
# apart from /opt/qt as the GTK plugin, and with the path to Qt in both images
RUN mkdir -p /tmp/qttools /opt/lrelease && cd /tmp/qttools \
    && curl -fsSL -O https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qttools-everywhere-src-6.12.1.tar.xz \
    && echo "0d3d1a7eba32d1477f36211fb527c2c75f60cb10f3ddc41fdb804fd94147b640  qttools-everywhere-src-6.12.1.tar.xz" | sha256sum -c - \
    && tar -xJf qttools-everywhere-src-6.12.1.tar.xz \
    && cmake -S qttools-everywhere-src-6.12.1 -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/qt \
        -DCMAKE_BUILD_RPATH="/opt/qt/lib;/opt/qt-host/lib" \
        -DFEATURE_assistant=OFF -DFEATURE_designer=OFF -DFEATURE_distancefieldgenerator=OFF -DFEATURE_kmap2qmap=OFF \
        -DFEATURE_pixeltool=OFF -DFEATURE_qdbus=OFF -DFEATURE_qdoc=OFF -DFEATURE_qev=OFF -DFEATURE_qtdiag=OFF \
        -DFEATURE_qtplugininfo=OFF \
    && cmake --build build --target lrelease \
    && cp build/bin/lrelease /opt/lrelease/ \
    && /opt/lrelease/lrelease -version \
    && cd / && rm -r /tmp/qttools

# the source comes in on stdin and the build tree stays in the container; both are written by the host's uid
RUN mkdir -m 1777 /src /build
ENV SETSMITH_LTO=$SETSMITH_LTO \
    SETSMITH_NATIVE=$SETSMITH_NATIVE
COPY build.sh /usr/local/bin/setsmith-build
