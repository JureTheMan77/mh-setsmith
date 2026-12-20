<p align="center"><img src="gui/icons/setsmith.svg" width="128" alt=""></p>

<h1 align="center">MH Setsmith</h1>

MH Setsmith finds the best armor sets for the skills you want in Monster Hunter Freedom Unite with the FUComplete patch. All game data comes from your own ISO of the game patched with FUComplete 1.4.0, no game files are in this repository.

![The search window with a found set opened](docs/images/window.png)

## Features

- By default the search uses every armor piece and every decoration in the game, whether you own it or not. Only the ten piercings from training quests, which have no recipe, start left out in the window.
- Skills can be grouped, so that a set needs only some of them, for example one of several sharpness skills.
- It follows the rules of the game: pieces for your sex and weapon class, the slots of your weapon, Torso Inc and at most six active skills.
- Rarity and the number of negative skills can be limited, and any piece, decoration or material can be left out.
- Extra Skills shows which skills could still be added to the search.
- Every set shows the decorations to slot, its cost in zenny and materials, and what upgrading the armor costs.
- With your save it shows what each hunter owns, and saved sets track the pieces you have collected.
- Searches can be saved and opened again, and changes to the skills and the left-out items can be undone and redone.

![The skills that could still be added to the search](docs/images/extra-skills.png)

![Saved sets with the pieces collected so far](docs/images/saved-sets.png)

## Getting started

`setsmith` is the window, and it is all you need. It keeps its files in a `data` folder beside itself and offers to import your ISO on the first start.

The command line programs are optional. They do the import and the search without the window:

```
setsmith-import --iso=<ISO> --db=setsmith.sqlite3
setsmith-search --db=setsmith.sqlite3 --desired-skill-thresholds="Attack Up (Medium),Sharpness +1"
```

`setsmith-search` writes the sets it finds to `solutions.txt` in the current folder, and `setsmith-search --help` lists the other options. Without `--db` both programs take the path from the `SETSMITH_DB` environment variable, and without that `setsmith.sqlite3` in the current folder.

> Most of the code was written by Claude, Anthropic's AI model, under my direction. The project started as a hand-written C++ program for practice, and it is still tested by hand.

## Building on Linux

It needs GCC 16 (C++26), CMake 4.1 and SQLite 3. The window needs Qt 6 (Widgets, Concurrent and Test), without Qt the command line programs still build.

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

Instructions for Windows will come with the first release.

## License

MIT, see [LICENSE](LICENSE). The window uses Qt under the LGPLv3 and links it dynamically.

MH Setsmith is not affiliated with Capcom. Monster Hunter and the names from the game belong to their owners. The idea comes from [MHFU-ASS](https://github.com/AthenaADP/MHFU-ASS) by AthenaADP (MIT), no code or data is taken from it.
