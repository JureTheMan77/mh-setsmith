#!/bin/bash
# Tests the Windows release in dist/ in Windows 11, which dockur/windows installs and runs in a container (needs KVM).
#   packaging/test-windows.sh <folder for Windows> <ISO of the game>
# The first run downloads Windows 11 from Microsoft, about 8 GB, and installs it into the folder; the next ones start it
# again. Windows sees the release and the ISO as shared folders, runs packaging/windows/run-tests.ps1 and switches off.
# Windows gets half of the threads of this computer, SETSMITH_WINDOWS_CORES=<number> sets another number.
# The results and a picture of the window go to dist/windows-check/results/, the screen is at http://127.0.0.1:8006.
set -euo pipefail

fail() {
    echo "test-windows.sh: $*" >&2
    exit 1
}

if [[ $# -ne 2 ]]; then
    echo "usage: $0 <folder for Windows> <ISO of the game>" >&2
    exit 2
fi
root=$(cd "$(dirname "$0")/.." && pwd)
windows=$(realpath "$1")
iso=$(realpath "$2")
version=$(sed -n 's/^project(setsmith VERSION \([0-9.]*\))$/\1/p' "$root/CMakeLists.txt")
zip=setsmith-$version-windows-x64.zip
check=$root/dist/windows-check
container=setsmith-windows

threads=$(nproc)
cores=$((threads < 4 ? 2 : threads / 2))
if [[ -n ${SETSMITH_WINDOWS_CORES:-} ]]; then
    cores=$SETSMITH_WINDOWS_CORES
    [[ $cores =~ ^[1-9][0-9]{0,4}$ ]] && ((cores >= 2 && cores <= threads)) || fail "SETSMITH_WINDOWS_CORES is '$cores', not a number from 2 to $threads"
fi
[[ -d $windows ]] || fail "no folder $windows"
[[ -f $iso ]] || fail "no file $iso"
[[ -r /dev/kvm && -w /dev/kvm ]] || fail "no access to /dev/kvm"
[[ -f $root/dist/$zip && -d $root/dist/windows-tests ]] || fail "no Windows release in dist/, run packaging/build-release.sh windows"
[[ -z $(docker ps -q --filter "name=^$container$") ]] || fail "the container $container is already running"

# the shared folder: the unpacked zip under a name with a space and letters outside ASCII, and the tests
rm -rf "$check"
mkdir -p "$check/results"
docker run --rm --user "$(id -u):$(id -g)" -v "$root/dist:/dist" setsmith-build-windows \
    bash -c "cd /dist/windows-check && cmake -E tar xf '/dist/$zip'"
mv "$check/setsmith-$version" "$check/setsmith $version čšž"
cp -r "$root/dist/windows-tests" "$check/windows-tests"
cp "$root/packaging/windows/run-tests.ps1" "$check/windows-tests/"

docker run -d --rm --name "$container" --stop-timeout 120 \
    --device=/dev/kvm --device=/dev/net/tun --cap-add NET_ADMIN -p 127.0.0.1:8006:8006 \
    -e VERSION=11 -e RAM_SIZE=8G -e CPU_CORES="$cores" \
    -v "$windows:/storage" -v "$check:/shared" -v "$iso:/shared2/game.iso:ro" -v "$root/packaging/windows/oem:/oem:ro" \
    dockurr/windows:6.06@sha256:16fd7c39a3e48bb946d29c59dc6015942e5b900a1fa5d7e5552053bfc48ee2ea > /dev/null
trap 'docker stop "$container" > /dev/null 2>&1 || true' EXIT
docker logs -f "$container" > "$check/windows.log" 2>&1 &
echo "test-windows.sh: Windows is running on $cores cores, its screen is at http://127.0.0.1:8006"

timeout 2h docker wait "$container" > /dev/null || fail "Windows did not switch off in two hours, see $check/windows.log"
[[ -f $check/results/summary.txt ]] || fail "Windows left no results, see $check/windows.log"
cat "$check/results/summary.txt"
[[ -f $check/results/exit-code.txt ]] || fail "the tests in Windows did not end"
exit "$(tr -dc 0-9 < "$check/results/exit-code.txt")"
