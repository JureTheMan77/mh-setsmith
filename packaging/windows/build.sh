#!/bin/bash
# Runs inside the Windows build container: unpacks the source from stdin, crosses the release with the image's
# SETSMITH_LTO and SETSMITH_NATIVE, and writes the zip to /dist and what the tests in Windows need to
# /dist/windows-tests.
set -euo pipefail

qt=/opt/qt-mingw
mingw=/usr/x86_64-w64-mingw32/sys-root/mingw/bin

tar -x -C /src

cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=/opt/mingw64.cmake -DQT_HOST_PATH=/opt/qt-host \
    -DSETSMITH_LTO="$SETSMITH_LTO" -DSETSMITH_NATIVE="$SETSMITH_NATIVE" \
    -DCMAKE_PREFIX_PATH=$qt \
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

version=$(sed -n 's/^project(setsmith VERSION \([0-9.]*\))$/\1/p' /src/CMakeLists.txt)
if [[ -z $version ]]; then
    echo "setsmith-build: CMakeLists.txt names no version" >&2
    exit 1
fi

# the folder of the zip: the programs, and the files of deploy-files.txt where Windows and Qt look for them
release=/tmp/setsmith-$version
mkdir -p "$release/licenses"
cp /build/gui/setsmith.exe /build/set-search/setsmith-search.exe /build/ass-db/setsmith-import.exe "$release/"
while IFS= read -r line; do
    case $line in
        '' | '#'*) continue ;;
        qt:bin/*) from=$qt/${line#qt:} to=${line#qt:bin/} ;;
        qt:plugins/*) from=$qt/${line#qt:} to=${line#qt:plugins/} ;;
        mingw:*) from=$mingw/${line#mingw:} to=${line#mingw:} ;;
        *)
            echo "setsmith-build: deploy-files.txt: unknown line: $line" >&2
            exit 1
            ;;
    esac
    if [[ ! -f $from ]]; then
        echo "setsmith-build: deploy-files.txt: no $from" >&2
        exit 1
    fi
    mkdir -p "$release/$(dirname "$to")"
    cp "$from" "$release/$to"
done < /usr/local/share/deploy-files.txt
find "$release" -type f \( -name '*.exe' -o -name '*.dll' \) -exec x86_64-w64-mingw32-strip --strip-unneeded {} +

# a DLL that Qt or MinGW gives has to be in the zip, every other one is of Windows
while IFS= read -r -d '' file; do
    while IFS= read -r name; do
        if [[ ! -e $release/$name && ( -e $qt/bin/$name || -e $mingw/$name ) ]]; then
            echo "setsmith-build: ${file#"$release"/} needs $name, which deploy-files.txt does not name" >&2
            exit 1
        fi
    done < <(x86_64-w64-mingw32-objdump -p "$file" | sed -n 's/^[[:space:]]*DLL Name: //p')
done < <(find "$release" -type f \( -name '*.exe' -o -name '*.dll' \) -print0)

# the licenses: the program's, packaging/licenses, the code of others in Qt, and MinGW-w64's
cp /src/LICENSE "$release/"
cp /src/packaging/licenses/*.txt "$release/licenses/"
cp -r $qt/licenses "$release/licenses/qt"
cp /opt/licenses/qt/qtbase/NOTICES.txt "$release/licenses/qt/qtbase/"
cp /opt/licenses/qt/qtsvg/NOTICES.txt "$release/licenses/qt/qtsvg/"
for package in crt winpthreads; do
    mkdir -p "$release/licenses/mingw-w64/$package"
    cp /usr/share/licenses/mingw64-$package/* "$release/licenses/mingw-w64/$package/"
done

zip=/dist/setsmith-$version-windows-x64.zip
rm -f "$zip"
(cd /tmp && zip -qr9X "$zip" "setsmith-$version")

# the tests, to run in Windows with the libraries of the zip
tests=/dist/windows-tests
rm -rf "$tests"
mkdir -p "$tests"
cp /build/set-search/mhfu_tests.exe /build/set-search/mhfu_known_sets.exe /build/app/mhfu_app_tests.exe \
    /build/set-search/mhfu_fight_data.exe /build/app/mhfu_damage_tests.exe \
    /build/gui/setsmith_gui_tests.exe /build/gui/setsmith_gui_game_tests.exe $qt/bin/Qt6Test.dll "$tests/"
cp /src/cmake/import_game_data.cmake /src/set-search/tests/both_signs.cmake "$tests/"
cp -r /opt/cmake-windows "$tests/cmake"
echo "setsmith-build: $(basename "$zip") and windows-tests/ are written"
