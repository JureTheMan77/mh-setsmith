#!/bin/bash
# Runs inside a check container: starts the AppImage of /dist under X11, under Wayland and on a dark desktop, and the
# command line programs, and fails when a window, its data folder or a library is not where it belongs or the window is
# not as light or dark as the desktop. Writes to /check/$SYSTEM-*.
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

# the libraries of the AppImage project's list, GLib, GTK 3 where the system has it (for Qt's GTK theme plugin), the GL
# drivers libglvnd loads (GTK looks for GL at its start) and those that come with them, by the path of their file
{
    sed 's/#.*//; s/[[:space:]]//g; /^$/d' /usr/local/share/excludelist | sed 's|^|/lib/x86_64-linux-gnu/|'
    printf '/lib/x86_64-linux-gnu/%s\n' libglib-2.0.so.0 libgthread-2.0.so.0 libgtk-3.so.0
    printf '%s\n' /lib/x86_64-linux-gnu/libGLX_*.so.0 /lib/x86_64-linux-gnu/libEGL_*.so.0 /lib/x86_64-linux-gnu/dri/*.so
} | while IFS= read -r file; do
    if [[ -e $file ]]; then
        echo "$file"
        ldd "$file" | grep -oE '/[^ ]+' || true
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

# start <platform> [Qt's platform]: without FUSE in the container, the AppImage unpacks itself to run
start() {
    platform=$1
    rm -rf "$folder/data"
    QT_QPA_PLATFORM=${2:-$platform} "$folder/setsmith.AppImage" --appimage-extract-and-run \
        > "/check/$SYSTEM-$platform.log" 2>&1 &
    runtime=$!
}

# window_is <light|dark>, by a point of the window that has nothing but its background
window_is() {
    local picture=/check/$SYSTEM-$platform-$1.png percent
    import -window root "$picture"
    percent=$(convert "$picture" -crop 1x1+400+300 -colorspace Gray -format '%[fx:round(100*mean)]' info:)
    if [[ $1 == dark ]]; then
        ((percent > 0 && percent < 50))
    else
        ((percent >= 50))
    fi
}

# the checks all starts share, then the end of the program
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

# a dark desktop that turns light and dark again while the window is open
getent passwd "$(id -u)" > /dev/null || echo "player:x:$(id -u):$(id -g)::$HOME:/bin/sh" >> /etc/passwd
DBUS_SESSION_BUS_ADDRESS=$(dbus-daemon --session --fork --print-address)
export DBUS_SESSION_BUS_ADDRESS
python3 /usr/local/bin/portal.py > "/check/$SYSTEM-portal.log" 2>&1 &
portal=$!
platform=portal
wait_for "desktop portal" dbus-send --session --print-reply --dest=org.freedesktop.portal.Desktop \
    /org/freedesktop/portal/desktop org.freedesktop.portal.Settings.ReadAll array:string:org.freedesktop.appearance
XDG_CURRENT_DESKTOP=X-Cinnamon start scheme xcb
wait_for "dark window on a dark desktop" window_is dark
pid=$(window_process)
grep -q '/usr/plugins/platformthemes/libqxdgdesktopportal.so' "/proc/$pid/maps" || fail "scheme: no portal plugin of the AppImage"
if [[ -e /lib/x86_64-linux-gnu/libgtk-3.so.0 ]]; then
    grep -q '/usr/plugins/platformthemes/libqgtk3.so' "/proc/$pid/maps" || fail "scheme: no GTK theme plugin, though the system has GTK 3"
fi
kill -USR1 "$portal"
wait_for "light window after the desktop turned light" window_is light
kill -USR1 "$portal"
wait_for "dark window after the desktop turned dark again" window_is dark
check_running "$pid"
kill "$portal"
unset DBUS_SESSION_BUS_ADDRESS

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
