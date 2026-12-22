#!/bin/bash
# Checks the Linux release in dist/ on Ubuntu 22.04 and Debian 12, each without and with GTK 3, in containers and side by
# side: the window under X11 and Wayland, its data folder, where its libraries come from, the light and dark scheme of
# the desktop, and the command line programs.
#   packaging/check-appimage.sh
# Logs and a picture of the window from each system go to dist/check/.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
version=$(sed -n 's/^project(setsmith VERSION \([0-9.]*\))$/\1/p' "$root/CMakeLists.txt")
declare -A bases=(
    [ubuntu]=ubuntu:22.04@sha256:f8094bc50f643efc04935a4bc01e4050c7e117cfaefc6653c8215aa876f7762f
    [debian]=debian:12@sha256:b67460dbc208490b4a9bc304fbf64bdbba683ac535343686e2fe5639eeffd9e6
)

# check <system>[-gtk]: with -gtk the system has GTK 3, which Qt's GTK theme plugin of the AppImage takes
check() {
    local system=$1 gtk=no
    if [[ $system == *-gtk ]]; then
        gtk=yes
    fi
    docker build -q -t "setsmith-check-$system" --build-arg BASE="${bases[${system%-gtk}]}" --build-arg GTK="$gtk" \
        "$root/packaging/check" > /dev/null
    docker run --rm --init --user "$(id -u):$(id -g)" -e SYSTEM="$system" -e VERSION="$version" \
        -v "$root/dist:/dist:ro" -v "$root/dist/check:/check" "setsmith-check-$system"
}

mkdir -p "$root/dist/check"
running=()
for system in ubuntu debian ubuntu-gtk debian-gtk; do
    check "$system" &
    running+=($!)
done
failed=0
for process in "${running[@]}"; do
    wait "$process" || failed=1
done
exit "$failed"
