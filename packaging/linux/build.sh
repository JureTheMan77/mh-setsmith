#!/bin/bash
# Runs inside the Linux build container: unpacks the source from stdin, builds the release with the image's
# SETSMITH_LTO and SETSMITH_NATIVE, runs the tests when SETSMITH_ISO names the game's ISO, and writes the AppImage and
# the archive of the command line programs to /dist.
set -euo pipefail

tar -x -C /src

cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release \
    -DSETSMITH_LTO="$SETSMITH_LTO" -DSETSMITH_NATIVE="$SETSMITH_NATIVE" \
    -DCMAKE_PREFIX_PATH=/opt/qt \
    -DSETSMITH_LRELEASE=/opt/lrelease/lrelease \
    -DSQLite3_INCLUDE_DIR=/opt/sqlite/include -DSQLite3_LIBRARY=/opt/sqlite/lib/libsqlite3.a \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON | tee /tmp/configure.log
if [[ $SETSMITH_LTO == ON ]] && ! grep -qx -- '-- LTO: on' /tmp/configure.log; then
    echo "setsmith-build: SETSMITH_LTO is on, but the build is without LTO" >&2
    exit 1
fi
if [[ $SETSMITH_NATIVE != ON ]] && grep -q -- '-march=native' /build/compile_commands.json; then
    echo "setsmith-build: a compile command tunes for the build machine (-march=native)" >&2
    exit 1
fi

cmake --build /build -j "$(nproc)" 2>&1 | tee /tmp/build.log
if grep -qi 'warning' /tmp/build.log; then
    echo "setsmith-build: the build gave warnings" >&2
    exit 1
fi

if [[ -n "${SETSMITH_ISO:-}" ]]; then
    ctest --test-dir /build -j "$(nproc)" --output-on-failure | tee /tmp/ctest.log
    if grep -q 'Skipped\|Not Run' /tmp/ctest.log; then
        echo "setsmith-build: with the ISO every test must run" >&2
        exit 1
    fi
fi

version=$(sed -n 's/^project(setsmith VERSION \([0-9.]*\))$/\1/p' /src/CMakeLists.txt)
if [[ -z $version ]]; then
    echo "setsmith-build: CMakeLists.txt names no version" >&2
    exit 1
fi
appimage=/dist/setsmith-$version-x86_64.AppImage
cli=/tmp/setsmith-cli-$version

# the AppImage: the window, the Qt plugins it loads by itself and the libraries of both, the base of the system stays out
appdir=/tmp/AppDir
plugins=(platforms/libqxcb.so platforms/libqwayland.so wayland-shell-integration wayland-decoration-client
         xcbglintegrations platformthemes/libqxdgdesktopportal.so iconengines/libqsvgicon.so imageformats/libqsvg.so
         platforminputcontexts)
# Qt's GTK theme plugin goes without its libraries: it loads GTK from the system, and on a system without it Qt skips it
copy_plugins() {
    local plugin
    for plugin in "${plugins[@]}"; do
        mkdir -p "$appdir/usr/plugins/$(dirname "$plugin")"
        cp -r "/opt/qt/plugins/$plugin" "$appdir/usr/plugins/$(dirname "$plugin")/"
    done
    cp /opt/qgtk3/plugins/platformthemes/libqgtk3.so "$appdir/usr/plugins/platformthemes/"
}
copy_plugins
deps=()
for plugin in "${plugins[@]}"; do
    deps+=(--deploy-deps-only "$appdir/usr/plugins/$plugin")
done
cp /src/gui/icons/setsmith-256.png /tmp/setsmith.png
# GLib comes from the system too: the system's GTK needs its own, a newer one than AlmaLinux's; linuxdeploy would still
# bring the PCRE of AlmaLinux's GLib
LD_LIBRARY_PATH=/opt/qt/lib /opt/appimage/linuxdeploy --appdir "$appdir" --executable /build/gui/setsmith \
    --desktop-file /src/packaging/linux/setsmith.desktop --icon-file /tmp/setsmith.png \
    --custom-apprun /src/packaging/linux/AppRun "${deps[@]}" \
    --exclude-library 'libglib-2.0.so*' --exclude-library 'libgthread-2.0.so*' --exclude-library 'libpcre.so*'
# linuxdeploy's patchelf 0.15.0 breaks the plugins when it lengthens their RUNPATH, which already finds usr/lib
copy_plugins
printf '[Paths]\nPrefix = ../\nPlugins = plugins\n' > "$appdir/usr/bin/qt.conf"
# the licenses: the program's, packaging/licenses, the code of others in Qt, the runtime's libraries and the system's
licenses=$appdir/usr/share/licenses/setsmith
mkdir -p "$licenses/system"
cp /src/LICENSE "$licenses/"
cp -r /src/packaging/licenses/. "$licenses/"
cp -r /opt/qt/licenses "$licenses/qt"
cp -r /opt/licenses/qt/. "$licenses/qt/"
for lib in "$appdir"/usr/lib/*; do
    name=$(basename "$lib")
    if [[ -e /opt/qt/lib/$name ]]; then
        continue
    fi
    package=$(rpm -qf --qf '%{NAME}' "/lib64/$name")
    version_of_package=$(rpm -q --qf '%{VERSION}' "$package")
    if ! grep -qE "(^|[ ,])$package ${version_of_package//./\\.}([ ,]|\$)" /src/packaging/licenses/THIRD-PARTY.txt; then
        echo "setsmith-build: THIRD-PARTY.txt does not name $package $version_of_package, which gives $name" >&2
        exit 1
    fi
    mkdir -p "$licenses/system/$package"
    while IFS= read -r file; do
        if [[ -f $file ]]; then
            cp "$file" "$licenses/system/$package/"
        fi
    done < <(rpm -qL "$package"; rpm -qd "$package" | grep -E '/(COPYING|LICEN[CS]E|Copyright)[^/]*$' || true)
    if [[ -d /opt/licenses/system/$package ]]; then
        cp /opt/licenses/system/"$package"/* "$licenses/system/$package/"
    fi
    if [[ -z $(ls -A "$licenses/system/$package") ]]; then
        echo "setsmith-build: no license of $package, which gives $name" >&2
        exit 1
    fi
done
ARCH=x86_64 /opt/appimage/appimagetool --runtime-file /opt/appimage/runtime-x86_64 "$appdir" "$appimage"

# the command line programs
mkdir -p "$cli/licenses"
cp /build/set-search/setsmith-search /build/ass-db/setsmith-import /src/LICENSE "$cli/"
cp /src/packaging/licenses/*.txt "$cli/licenses/"
tar -C /tmp --sort=name --owner=0 --group=0 --numeric-owner -czf "/dist/setsmith-cli-$version-linux-x86_64.tar.gz" "setsmith-cli-$version"

# every library and plugin of the AppImage must load with the libraries beside it
mkdir /tmp/check
(cd /tmp/check && "$appimage" --appimage-extract > /dev/null)
loaded=0
while IFS= read -r -d '' file; do
    if ! python3 -c 'import ctypes, sys; ctypes.CDLL(sys.argv[1])' "$file"; then
        echo "setsmith-build: ${file#/tmp/check/squashfs-root/} of the AppImage does not load" >&2
        exit 1
    fi
    loaded=$((loaded + 1))
done < <(find /tmp/check/squashfs-root/usr/lib /tmp/check/squashfs-root/usr/plugins -type f -name '*.so*' -print0)
if [[ $loaded -eq 0 ]]; then
    echo "setsmith-build: the AppImage has no libraries" >&2
    exit 1
fi
echo "setsmith-build: $loaded libraries and plugins of the AppImage load"

# Ubuntu 22.04 and Debian 12 have the libstdc++ of GCC 12: no file may ask for a newer symbol
while IFS= read -r -d '' file; do
    objdump -T "$file" 2>/dev/null || true
done < <(find /tmp/check/squashfs-root "$cli" -type f -print0) > /tmp/symbols.txt
for limit in GLIBC_2.34 GLIBCXX_3.4.30 CXXABI_1.3.13; do
    family=${limit%%_*}
    newest=$(grep -oE "\b${family}_[0-9][0-9.]*" /tmp/symbols.txt | sort -uV | tail -n 1 || true)
    if [[ -z $newest ]]; then
        echo "setsmith-build: no file of the release asks for $family" >&2
        exit 1
    fi
    if [[ $(printf '%s\n' "$newest" "$limit" | sort -V | tail -n 1) != "$limit" ]]; then
        echo "setsmith-build: a file of the release asks for $newest, newer than $limit" >&2
        exit 1
    fi
    echo "setsmith-build: newest $family symbol $newest, at most $limit"
done
