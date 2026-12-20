#!/bin/bash
# Runs inside the Linux build container: unpacks the source from stdin, builds the release with the image's
# SETSMITH_LTO and SETSMITH_NATIVE, as Qt and SQLite were built, and runs the tests when SETSMITH_ISO names the game's ISO.
set -euo pipefail

tar -x -C /src

cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release \
    -DSETSMITH_LTO="$SETSMITH_LTO" -DSETSMITH_NATIVE="$SETSMITH_NATIVE" \
    -DCMAKE_PREFIX_PATH=/opt/qt \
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
