#!/bin/bash
# Builds the setsmith release in containers, from the committed source (HEAD), into dist/.
#   packaging/build-release.sh [linux|windows|all]    (default: all)
# With SETSMITH_ISO set to the game's ISO, the Linux container also runs the tests on it.
# SETSMITH_LTO (default ON) and SETSMITH_NATIVE (default OFF, and OFF for a release) go to Qt, SQLite and the program alike.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
target=${1:-all}
lto=${SETSMITH_LTO:-ON}
native=${SETSMITH_NATIVE:-OFF}
for value in "$lto" "$native"; do
    if [[ $value != ON && $value != OFF ]]; then
        echo "build-release.sh: SETSMITH_LTO and SETSMITH_NATIVE are ON or OFF" >&2
        exit 2
    fi
done
case "$target" in
    linux | windows | all) ;;
    *)
        echo "usage: $0 [linux|windows|all]" >&2
        exit 2
        ;;
esac

mkdir -p "$root/dist"

build_linux() {
    docker build -t setsmith-build-linux --build-arg SETSMITH_LTO="$lto" --build-arg SETSMITH_NATIVE="$native" \
        "$root/packaging/linux"
    local game=()
    if [[ -n "${SETSMITH_ISO:-}" ]]; then
        game=(-v "$SETSMITH_ISO:/game/game.iso:ro" -e SETSMITH_ISO=/game/game.iso)
    fi
    git -C "$root" archive HEAD | docker run --rm -i --user "$(id -u):$(id -g)" \
        -v "$root/dist:/dist" "${game[@]}" setsmith-build-linux setsmith-build
}

build_windows() {
    echo "build-release.sh: the Windows build is not written yet" >&2
    exit 1
}

if [[ $target == linux || $target == all ]]; then
    build_linux
fi
if [[ $target == windows || $target == all ]]; then
    build_windows
fi
