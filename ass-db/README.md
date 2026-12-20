# setsmith-import

Builds the game data from **the game itself** (Monster Hunter Portable 2nd G, the Japanese release with the FUComplete patch). The program finds the ISO, reads all data from it and writes it into a new SQLite file with the structure of `db/schema.sql`. It replaces an existing file only when the whole run succeeds.

```
setsmith-import --db=setsmith.sqlite3  # writes the game data
setsmith-import --sql > game.sql         # only prints the statements, no file
setsmith-import --dump-pieces            # the values of every armor piece as TSV, for checking
```

| flag | meaning |
|---|---|
| `--iso=<path>` | the ISO of the game, else `SETSMITH_ISO`, else it is looked for in `ass-db/`, in the root of the repository, in `set-search/` and in the current folder |
| `--db=<path>` | the data file, else `SETSMITH_DB`, else `setsmith.sqlite3` in the current folder |
| `--sql` | print the statements instead of running them |
| `--dump-pieces` | print the values of the armor pieces and stop |

A value can also follow as the next argument (`--db setsmith.sqlite3`).

Every run first drops the tables and creates them again, so after a run the data is exactly what the game holds. The rows go in one transaction, a failed run leaves no half-written data.

The schema is built into the program (`#embed` in `sql/statements.cpp`), so the importer runs from any folder and reads no file beside the source.

## Layout

| folder | what is in it |
|---|---|
| `iso/` | ISO 9660 and the text archive of `DATA.BIN` |
| `game/` | records of `EBOOT.BIN`: armor, weapons, decorations, skill thresholds, recipes, upgrades |
| `model/` | tables with the IDs the program gives out itself |
| `sql/` | the statements and writing the SQLite file |
| `db/schema.sql` | **the source of truth for the structure**, the program runs it itself |

The IDs come from the program, not from `AUTO_INCREMENT`, so every foreign key is a plain number and not a query by name. Two runs give the same statements. The ID of a skill is its number in the game, the ID of a threshold is the index of its name in the text archive of the game.

## Where each value comes from

Everything comes from the game:

- names of pieces, decorations, skills, thresholds, items and weapons
- defense, resistances, slots, rarity, class, sex and skills of the pieces
- slot size, both skills and points of the decorations
- price, rarity, attack and slots of the weapons
- values and order of the skill thresholds
- every recipe and the upgrade tree of the weapons

The game keeps no HR or ER for recipes. A smithy recipe opens when the hunter gets its key material, so the data has no rank.

**The model has no translations since 2026-08-09.** The FUComplete patch only replaces the Japanese text with English and adds no other language; this was checked in the game and, before that, by going through all 6602 subfiles of `DATA.BIN`. The translations into de, es, fr, it and teamhgg were the only part of the data that did not come from the game and that the game could not confirm, so the tables `LANGUAGES`, `ARMOR_PIECE_NAMES`, `DECORATION_NAMES`, `SKILL_NAMES`, `SKILL_THRESHOLD_NAMES` and `ITEM_NAMES` were removed.

The offsets and record shapes are in the comments of `game/`, found by comparing the ISO against known values.

## Names

**The names of the game are the canonical and only names in the data.** Until 4 August the main names were those of the old TeamHGG translation the data files used. Until 9 August they stayed in the data as the translation `teamhgg`, and a query mapped an old name to the new one. **That way is gone.** The search refuses an old name with an error and the list of unknown names, so a rename cannot slip through unnoticed.

## The db folder

`db/schema.sql` is the only source of truth for the structure and the only file the program reads.
