#!/bin/bash
# Runs inside a check container: starts the AppImage of /dist under X11 and under Wayland and the command line programs,
# and fails when a window, its data folder or a library is not where it belongs. Writes to /check/$SYSTEM-*.
set -euo pipefail

fail() {
    echo "setsmith-check: $SYSTEM: $*" >&2
    exit 1
}

version=${VERSION:?}
folder="/tmp/MH čšž"
export HOME=/tmp/home XDG_RUNTIME_DIR=/tmp/runtime
mkdir -p "$folder" "$HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
cp "/dist/setsmith-$version-x86_64.AppImage" "$folder/setsmith.AppImage"

# the libraries of the AppImage project's list and those that come with them, by the path of their file
sed 's/#.*//; s/[[:space:]]//g; /^$/d' /usr/local/share/excludelist | while IFS= read -r name; do
    if [[ -e /lib/x86_64-linux-gnu/$name ]]; then
        echo "/lib/x86_64-linux-gnu/$name"
        ldd "/lib/x86_64-linux-gnu/$name" | grep -oE '/[^ ]+' || true
    fi
done | xargs -n 1 realpath | sort -u > /tmp/system-libraries

# wait_for <what> <command...>: up to 30 s for the command to succeed
wait_for() {
    local what=$1
    shift
    for _ in $(seq 150); do
        if "$@" > /dev/null 2>&1; then
            return
        fi
        sleep 0.2
    done
    tail -n 20 "/check/$SYSTEM-$platform.log" >&2
    fail "$platform: no $what"
}

# the process of the window itself, not of the AppImage runtime that waits for it
window_process() {
    local exe
    for exe in /proc/[0-9]*/exe; do
        if [[ $(readlink "$exe") == */usr/bin/setsmith ]]; then
            exe=${exe#/proc/}
            echo "${exe%/exe}"
            return
        fi
    done
    return 1
}

# start <platform>: without FUSE in the container, the AppImage unpacks itself to run
start() {
    platform=$1
    rm -rf "$folder/data"
    QT_QPA_PLATFORM=$platform "$folder/setsmith.AppImage" --appimage-extract-and-run \
        > "/check/$SYSTEM-$platform.log" 2>&1 &
    runtime=$!
}

# the checks both platforms share, then the end of the program
check_running() {
    local pid=$1 root foreign system
    [[ -d $folder/data ]] || fail "$platform: no data folder beside the AppImage"
    root=$(readlink "/proc/$pid/exe")
    root=${root%/usr/bin/setsmith}
    [[ -z $(find "$root" -type d -name data) ]] || fail "$platform: a data folder in the unpacked AppImage"

    # a library comes from the AppImage or belongs to the system
    grep -oE '/[^ ]*\.so[.0-9]*$' "/proc/$pid/maps" | sort -u > "/check/$SYSTEM-$platform-libraries.txt"
    foreign=$(grep -vF "$root/" "/check/$SYSTEM-$platform-libraries.txt" | grep -vxFf /tmp/system-libraries || true)
    [[ -z $foreign ]] || fail "$platform: from the system, but not on the AppImage list:" $foreign

    kill "$pid"
    wait "$runtime" || true
    system=$(grep -vcF "$root/" "/check/$SYSTEM-$platform-libraries.txt" || true)
    echo "setsmith-check: $SYSTEM: $platform: window, data folder and $(wc -l < "/check/$SYSTEM-$platform-libraries.txt") libraries ($system of the system)"
}

export DISPLAY=:99
Xvfb "$DISPLAY" -screen 0 1600x1000x24 -nolisten tcp > "/check/$SYSTEM-xvfb.log" 2>&1 &
platform=xcb
wait_for "X server" xwininfo -root
start xcb
wait_for "window" sh -c 'xwininfo -root -tree | grep -F "\"MH Setsmith\""'
sleep 1
import -window root "/check/$SYSTEM-x11.png"
check_running "$(window_process)"

weston --backend=headless-backend.so --socket=setsmith-check --width=1600 --height=1000 > "/check/$SYSTEM-weston.log" 2>&1 &
export WAYLAND_DISPLAY=setsmith-check WAYLAND_DEBUG=1
platform=wayland
wait_for "compositor" test -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY"
start wayland
log=/check/$SYSTEM-wayland.log
wait_for "window title" grep -qF 'set_title("MH Setsmith")' "$log"
wait_for "app id of the desktop entry" grep -qF 'set_app_id("setsmith")' "$log"
wait_for "content in the window" grep -qE 'wl_surface@[0-9]+\.attach\(wl_buffer' "$log"
sleep 1
pid=$(window_process)
grep -q '/usr/plugins/wayland-decoration-client/.*\.so' "/proc/$pid/maps" || fail "wayland: no window decorations of the AppImage"
check_running "$pid"

tar -C /tmp -xzf "/dist/setsmith-cli-$version-linux-x86_64.tar.gz"
for program in setsmith-search setsmith-import; do
    "/tmp/setsmith-cli-$version/$program" --help > "/check/$SYSTEM-$program.txt" 2>&1 || fail "$program --help fails"
    grep -q '^Usage: ' "/check/$SYSTEM-$program.txt" || fail "$program --help prints no usage"
done
echo "setsmith-check: $SYSTEM: the command line programs start"
