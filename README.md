<p align="center"><img src="gui/icons/setsmith.svg" width="128" alt=""></p>

<h1 align="center">MH Setsmith</h1>

MH Setsmith finds the best armor sets for the skills you want in Monster Hunter Freedom Unite with the FUComplete patch. All game data comes from your own ISO of the game patched with FUComplete 1.4.0, no game files are in this repository.

![The search window with a found set opened](docs/images/window.png)

## Features

- By default the search uses every armor piece and every decoration in the game, whether you own it or not. Only the ten piercings from training quests, which have no recipe, start left out in the window.
- Skills can be grouped, so that a set needs only some of them, for example one of several sharpness skills.
- It follows the rules of the game: pieces for your sex and weapon class, the slots of your weapon, Torso Inc and at most six active skills.
- Rarity and the number of negative skills can be limited, and any piece, decoration or material can be left out.
- Extra Skills shows which skills could still be added to the search, and the best set with each of them.
- Weapons can be compared by the simulated damage per minute of a whole fight with a monster you choose, with the best chain of attacks, sharpening, reloading, statuses, rage, the songs of a hunting horn and the time to dodge and block the attacks counted in.
- With a weapon, every set shows its attack, element or status, affinity and sharpness, shots or reload with the skills of the set, and the weapon can be changed for any other that fits.
- Every set shows the decorations to slot, its cost in zenny and materials, and what upgrading the armor costs.
- Pointing at gear shows its values, recipes and the game's own description, pointing at a material shows what it combines into and what it is needed for.
- With your save it shows what each hunter owns, and saved sets track the pieces you have collected.
- Searches can be saved and opened again, and changes to the skills and the left-out items can be undone and redone.

![The skills that could still be added to the search](docs/images/extra-skills.png)

![Saved sets with the pieces collected so far](docs/images/saved-sets.png)

## Download

The releases are on the [releases page](https://github.com/JureTheMan77/mh-setsmith/releases).

**Linux** (64-bit, glibc 2.34 or newer, for example Ubuntu 22.04 or Debian 12): put `setsmith-<version>-x86_64.AppImage` into a folder of its own, make it executable and start it.

```
chmod +x setsmith-*-x86_64.AppImage
./setsmith-*-x86_64.AppImage
```

On a system without FUSE, start it with `--appimage-extract-and-run`. The command line programs are in `setsmith-cli-<version>-linux-x86_64.tar.gz`.

**Windows** (64-bit, tested on Windows 11): unpack `setsmith-<version>-windows-x64.zip` and start `setsmith.exe`. The programs are not signed, so SmartScreen may stop the first start, `More info` and then `Run anyway` continue it. The command line programs are in the same folder.

The window keeps its files in the `data` folder, which it makes beside the AppImage or beside `setsmith.exe`.

## Getting started

`setsmith` is the window, and it is all you need. It keeps its files in a `data` folder beside itself and offers to import your ISO on the first start. After that you can search at once. `Simulated DPM` needs the fights of each monster, which it simulates in the background for a few minutes. Pick a monster and it goes first.

The command line programs are optional. They do the import and the search without the window:

```
setsmith-import --iso=<ISO> --db=setsmith.sqlite3
setsmith-search --db=setsmith.sqlite3 --desired-skill-thresholds="Attack Up (Medium),Sharpness +1"
```

`setsmith-search` writes the sets it finds to `solutions.txt` in the current folder, and `setsmith-search --help` lists the other options. Without `--db` both programs take the path from the `SETSMITH_DB` environment variable, and without that `setsmith.sqlite3` in the current folder.

> Most of the code was written by Claude, Anthropic's AI model, under my direction. The project started as a hand-written C++ program for practice, and it is still tested by hand.

## Building on Linux

It needs GCC 16 (C++26), CMake 4.1 and SQLite 3. The window needs Qt 6 (Widgets, Concurrent and Test) and its `lrelease`, which is in `qt6-tools` on Arch and in `dev-qt/qttools` with `USE=linguist` on Gentoo. Without them the command line programs still build.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

| Option | Default | What it does |
|---|---|---|
| `SETSMITH_NATIVE` | `OFF` | adds `-march=native -mtune=native`, the programs then run only on processors like the one that built them |
| `SETSMITH_LTO` | `ON` | link time optimization in every build type except `Debug` |

The tests read your ISO:

```
SETSMITH_ISO=<ISO> ctest --test-dir build -j
```

Without `SETSMITH_ISO` the tests that need game data are skipped and the others still run.

### The texts of the window

All of them are in `gui/texts/setsmith_en.ts`, without the names and terms of the game. To change some without building the program, edit a copy of that file, run `lrelease setsmith_en.ts` (before Qt 6.12 with `-idbased`) and put the `setsmith_en.qm` it writes beside the program. A text that is not in it stays as it is.

## Building a release

The releases are built in containers, so all it needs is Docker on 64-bit Linux:

```
SETSMITH_ISO=<ISO> packaging/build-release.sh
```

It builds the program from the last commit, together with Qt and SQLite from their official sources, and writes the AppImage, the archive of the command line programs and the Windows zip to `dist/`. With `linux` or `windows` after it, it builds only that release. Only with `SETSMITH_ISO` does it also run the tests, on Linux.

Two more scripts check the finished files:

- `packaging/check-appimage.sh` starts the AppImage on Ubuntu 22.04 and Debian 12, under X11 and Wayland, and on a desktop that turns from dark to light and back.
- `packaging/test-windows.sh <folder for Windows> <ISO>` runs the tests and the window in Windows 11 in a container ([dockur/windows](https://github.com/dockur/windows)). It needs KVM and about 30 GB of free space in the folder, and the first run downloads Windows from Microsoft. The license for that Windows is up to you. It gets half of the processor threads, `SETSMITH_WINDOWS_CORES=<number>` sets another number.

## License

MIT, see [LICENSE](LICENSE). The window uses Qt under the LGPLv3 and links it dynamically.

MH Setsmith is not affiliated with Capcom. Monster Hunter and the names from the game belong to their owners. The idea comes from [MHFU-ASS](https://github.com/AthenaADP/MHFU-ASS) by AthenaADP (MIT), no code or data is taken from it.
