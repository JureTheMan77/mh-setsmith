-- The whole structure of the mhfu database, in the order the tables have to be created.
--
-- This file is the source of truth for the structure and the program runs it itself, which is why
-- every statement is written with IF NOT EXISTS. The program writes a fresh SQLite file on every run,
-- so the file always holds exactly what the game holds.
--
-- The dialect is SQLite since 2026-11-07, before that it was MariaDB. Every text column compares
-- without regard to case (COLLATE NOCASE), as the MariaDB collation utf8mb4_uca1400_ai_ci did, so
-- that Guts and guts are the same name. NOCASE folds only ASCII, so the searcher compares names in
-- C++ with string_tools::fold_case, and the program stops on a skill or threshold name that is not
-- valid UTF-8.
--
-- Three deviations from the structure as it stood before 2026-08-04, all of them deliberate:
--
--   * WEAPON gained RARITY, PRICE, ATTACK and DECORATION_SLOTS. The values were found in the
--     game on 2026-08-03 and the decoration slots of the weapon are what a set search needs.
--   * ARMOR_PIECES.NAME and DECORATIONS.NAME are NOT NULL. Both always have a name.
--   * the unique constraint on SKILL_THRESHOLDS.NAME was called XAK_SKILLS_NAME, which was a
--     copied name. It is called XAK_SKILL_THRESHOLDS_NAME here.
--
-- The foreign key of ARMOR_PIECES.TYPE points at ARMOR_PIECE_TYPES. In the old live database it was
-- recorded as pointing at SKILLS, which its own name contradicts and which only went unnoticed
-- because the five type ids also exist as skill ids.

-- The structure version the searcher requires, common/schema_version.h holds the same number.
-- Version 3 added WEAPON.CLASS and QUESTS, version 4 ICONS and DECORATIONS.COLOR, version 5 ARMOR_GAME_INDEXES,
-- ITEM.ICON, ITEM.COLOR, the item icons in ICONS, SAVE_KEYS and SAVE_CIPHER, version 6 DECORATIONS.PRICE,
-- version 7 WEAPON.DEFENCE, AFFINITY and ATTACK_FACTOR, WEAPON_ATTRIBUTES, WEAPON_SHARPNESS, WEAPON_BOWGUNS and WEAPON_SHOTS,
-- version 8 KEY_MATERIAL and RULE of the three tables of materials, version 11 what the damage against a monster needs,
-- version 12 the note and the monsters in ICONS, MONSTER.ICON, WEAPON_AMMO.FROM_SKILL and
-- the names of the rare species, the descriptions, COMBINATION and DECORATIONS.ITEM_ID, version 13 MONSTER_BODY and
-- how arrows and ammo fly, version 14 MONSTER_STANCE, MONSTER_BREAK, MONSTER_RANK and MOVE_HIT.TOP,
-- version 15 MONSTER_STATUS, MONSTER_RAGE, MONSTER_RANK.HEALTH, QUEST_FRAMES and the three columns STUN, version 16 MONSTER_ATTACK,
-- version 17 how much the speed of a shot is up to chance, version 18 how a shot falls and sways,
-- version 19 MONSTER_ATTACK.MIGHT, MONSTER_RANK.ATTACK and MONSTER_RAGE.ATTACK, version 20 MONSTER_FIGHT,
-- version 21 BOX_ORDER of the gear and what the reference tells of quests, monsters, zones and vendors.
-- version 22 QUEST_TARGET, VEGGIE_SPOT and the offers of the travelling merchant.
-- version 23 CREATURE.TYPE, version 24 QUESTS.CLEAR_BIT, version 25 QUESTS.MONSTERS, MAP.SIGN and CARD_PICTURE,
-- version 26 ROUTE, ROUTE_STEP, ROUTE_AREA, ROUTE_WAY and QUEST_MONSTER.ROUTE_ID, version 27 ROUTE_WALK,
-- version 28 ROUTE_WAY.CHANCE for TIMES, version 29 ROUTE_STOP and ROUTE_TURN,
-- version 30 ITEM.POKKE_POINTS, version 31 ROUTE.SLEEPS and the nests in ROUTE.
PRAGMA user_version = 31;


-- Armor piece types.
CREATE TABLE IF NOT EXISTS ARMOR_PIECE_TYPES
(
    ID   INTEGER NOT NULL,                -- Armor piece type id.
    TYPE TEXT    NOT NULL COLLATE NOCASE, -- Piece type name.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_ARMOR_PIECE_TYPES_TYPE UNIQUE (TYPE)
);


-- Skills.
CREATE TABLE IF NOT EXISTS SKILLS
(
    ID   INTEGER NOT NULL,                -- Skill id, which is the skill number of the game.
    NAME TEXT    NOT NULL COLLATE NOCASE, -- Name of skill, as the game prints it.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_SKILLS_NAME UNIQUE (NAME)
);


-- Skill thresholds. Torso Inc is the only made up row, the game has no threshold for it.
CREATE TABLE IF NOT EXISTS SKILL_THRESHOLDS
(
    ID       INTEGER NOT NULL,                -- Threshold id.
    SKILL_ID INTEGER NOT NULL,                -- Skill of threshold.
    VALUE    INTEGER NOT NULL,                -- Activation threshold. Negative ones are reached from the other side.
    NAME     TEXT    NOT NULL COLLATE NOCASE, -- Skill effect name at threshold.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_SKILL_THRESHOLDS_NAME UNIQUE (NAME),
    CONSTRAINT XFK_SKILL_THRESHOLDS_SID__SKILLS FOREIGN KEY (SKILL_ID) REFERENCES SKILLS (ID)
);


-- All armor pieces.
CREATE TABLE IF NOT EXISTS ARMOR_PIECES
(
    ID                 INTEGER NOT NULL,                -- Armor piece id.
    TYPE               INTEGER NOT NULL,                -- Armor piece type id.
    NAME               TEXT    NOT NULL COLLATE NOCASE, -- Armor piece name, as the game prints it.
    DEFENCE            INTEGER NOT NULL,                -- Defence value.
    FIRE_RESISTANCE    INTEGER NOT NULL,                -- Fire resistance value.
    THUNDER_RESISTANCE INTEGER NOT NULL,                -- Thunder resistance value.
    DRAGON_RESISTANCE  INTEGER NOT NULL,                -- Dragon resistance value.
    WATER_RESISTANCE   INTEGER NOT NULL,                -- Water resistance value.
    ICE_RESISTANCE     INTEGER NOT NULL,                -- Ice resistance value.
    MALE_EQUIP         BOOLEAN NOT NULL,                -- Can male equip this?
    FEMALE_EQUIP       BOOLEAN NOT NULL,                -- Can female equip this?
    BLADEMASTER        BOOLEAN NOT NULL,                -- Can blademasters equip this?
    GUNNER             BOOLEAN NOT NULL,                -- Can gunners equip this?
    RARITY             INTEGER NOT NULL,                -- Rarity value.
    DECORATION_SLOTS   INTEGER NOT NULL,                -- Number of decoration slots.
    PRICE              INTEGER NOT NULL,                -- Price in zenny as stored, the smithy charges half of it.
    DESCRIPTION        TEXT    NOT NULL,                -- What the game says of it.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_ARMOR_PIECES_TYPE_NAME UNIQUE (TYPE, NAME),
    CONSTRAINT XFK_ARMOR_PIECES_TYPE__ARMOR_PIECE_TYPES FOREIGN KEY (TYPE) REFERENCES ARMOR_PIECE_TYPES (ID)
);


-- Links armor pieces to skills. Contains skill points.
CREATE TABLE IF NOT EXISTS ARMOR_PIECE_SKILLS
(
    ID             INTEGER NOT NULL, -- Armor piece skill id.
    ARMOR_PIECE_ID INTEGER NOT NULL, -- Armor piece id.
    SKILL_ID       INTEGER NOT NULL, -- Skill id.
    SKILL_POINTS   INTEGER NOT NULL, -- Amount of skill points.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_ARMOR_PIECE_SKILLS_PIECE_SKILL UNIQUE (ARMOR_PIECE_ID, SKILL_ID),
    CONSTRAINT XFK_ARMOR_PIECE_SKILLS_PIECE__ARMOR_PIECES FOREIGN KEY (ARMOR_PIECE_ID) REFERENCES ARMOR_PIECES (ID),
    CONSTRAINT XFK_ARMOR_PIECE_SKILLS_SKILL__SKILLS FOREIGN KEY (SKILL_ID) REFERENCES SKILLS (ID)
);

CREATE INDEX IF NOT EXISTS XIE_ARMOR_PIECE_SKILLS_SKILL ON ARMOR_PIECE_SKILLS (SKILL_ID);


-- The number of every armor record of the game, which is how a save names a piece. The pieces merged
-- from two records, the Guild Guard ones for example, have two rows.
CREATE TABLE IF NOT EXISTS ARMOR_GAME_INDEXES
(
    TYPE           INTEGER NOT NULL, -- Armor piece type id.
    GAME_INDEX     INTEGER NOT NULL, -- Position in the name list of the type, a box entry of a save holds it plus one.
    ARMOR_PIECE_ID INTEGER NOT NULL, -- Armor piece id.
    BOX_ORDER      INTEGER NOT NULL, -- Where the item box of the game sorts it within the type.
    PRIMARY KEY (TYPE, GAME_INDEX),
    CONSTRAINT XFK_ARMOR_GAME_INDEXES_PIECE__ARMOR_PIECES FOREIGN KEY (ARMOR_PIECE_ID) REFERENCES ARMOR_PIECES (ID)
);


-- Every item in the game, materials included.
CREATE TABLE IF NOT EXISTS ITEM
(
    ID    INTEGER NOT NULL,                -- Item id, which is the position in the item list of the game.
    NAME  TEXT    NOT NULL COLLATE NOCASE,
    ICON  INTEGER NOT NULL,                -- Icon number of the game, drawn from ICONS row item_<ICON>.
    COLOR INTEGER NOT NULL,                -- Icon colour 0xRRGGBB.
    DESCRIPTION TEXT NOT NULL,             -- What the game says of it, empty for a filler.
    RARITY INTEGER NOT NULL,               -- 1 to 8, as the game shows it.
    CARRY INTEGER NOT NULL,                -- How many the hunter has with them at most.
    PRICE INTEGER NOT NULL,                -- Zenny, whether anyone sells it or not.
    SELL_PRICE INTEGER NOT NULL,           -- Zenny the shop pays.
    POKKE_POINTS INTEGER NOT NULL,         -- What one brought back from a quest gives (an account item), 0 for the others.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_ITEM_NAME UNIQUE (NAME)
);


-- Two items the hunter combines into a third.
CREATE TABLE IF NOT EXISTS COMBINATION
(
    ID        INTEGER NOT NULL, -- Position in the list of the game.
    FIRST_ID  INTEGER NOT NULL,
    SECOND_ID INTEGER NOT NULL,
    RESULT_ID INTEGER NOT NULL,
    CHANCE    INTEGER NOT NULL CHECK (CHANCE BETWEEN 1 AND 100), -- Percent, without books and skills.
    LEAST     INTEGER NOT NULL CHECK (LEAST > 0),                -- How many of the result.
    MOST      INTEGER NOT NULL CHECK (MOST >= LEAST),
    ALCHEMY   BOOLEAN NOT NULL,                                  -- Needs the skill Alchemy or its book.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_COMBINATION_PAIR UNIQUE (FIRST_ID, SECOND_ID),
    CONSTRAINT XFK_COMBINATION_FIRST__ITEM FOREIGN KEY (FIRST_ID) REFERENCES ITEM (ID),
    CONSTRAINT XFK_COMBINATION_SECOND__ITEM FOREIGN KEY (SECOND_ID) REFERENCES ITEM (ID),
    CONSTRAINT XFK_COMBINATION_RESULT__ITEM FOREIGN KEY (RESULT_ID) REFERENCES ITEM (ID)
);


-- All decorations.
CREATE TABLE IF NOT EXISTS DECORATIONS
(
    ID          INTEGER NOT NULL,                -- Decoration id.
    ITEM_ID     INTEGER NOT NULL,                -- The decoration as an item.
    NAME        TEXT    NOT NULL COLLATE NOCASE, -- Decoration name, as the game prints it.
    SLOT_SIZE   INTEGER NOT NULL,                -- Number of decoration slots it takes.
    COLOR       INTEGER NOT NULL,                -- Colour of its icon in the game, 0xRRGGBB.
    PRICE       INTEGER NOT NULL,                -- Price of its item, the smithy charges half of it to make one.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_DECORATIONS_NAME UNIQUE (NAME),
    CONSTRAINT XFK_DECORATIONS_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);


-- Links decorations to skills. Contains skill points.
CREATE TABLE IF NOT EXISTS DECORATION_SKILLS
(
    ID            INTEGER NOT NULL, -- Decoration skill id.
    DECORATION_ID INTEGER NOT NULL, -- Decoration id.
    SKILL_ID      INTEGER NOT NULL, -- Skill id.
    SKILL_POINTS  INTEGER NOT NULL, -- Amount of skill points.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_DECORATION_SKILLS_SKILL UNIQUE (DECORATION_ID, SKILL_ID),
    CONSTRAINT CKC_DECORATION_SKILLS_POINTS CHECK (SKILL_POINTS <> 0),
    CONSTRAINT XFK_DECORATION_SKILLS_DECORATION__DECORATIONS FOREIGN KEY (DECORATION_ID) REFERENCES DECORATIONS (ID),
    CONSTRAINT XFK_DECORATION_SKILLS_SKILL__SKILLS FOREIGN KEY (SKILL_ID) REFERENCES SKILLS (ID)
);

CREATE INDEX IF NOT EXISTS XIE_DECORATION_SKILLS_SKILL ON DECORATION_SKILLS (SKILL_ID);


-- Materials of one armor piece.
CREATE TABLE IF NOT EXISTS ARMOR_PIECE_MATERIALS
(
    ID             INTEGER NOT NULL,
    ARMOR_PIECE_ID INTEGER NOT NULL,
    ITEM_ID        INTEGER NOT NULL,
    AMOUNT         INTEGER NOT NULL,
    UPGRADE        BOOLEAN NOT NULL, -- False to forge the piece, true to upgrade it with a ticket.
    VARIANT        INTEGER NOT NULL, -- The recipe of the piece, from 0 in the order of the game's table.
    KEY_MATERIAL   BOOLEAN NOT NULL, -- The smithy shows the recipe once every key material was obtained.
    RULE           TEXT    NOT NULL, -- The same on every row of a recipe: keys by its key materials, always, last_quest after quest 3233.
    PRIMARY KEY (ID),
    CONSTRAINT XCK_ARMOR_PIECE_MATERIALS_RULE CHECK (RULE IN ('keys', 'always', 'last_quest')),
    CONSTRAINT XAK_ARMOR_PIECE_MATERIALS_PIECE_ITEM_VARIANT UNIQUE (ARMOR_PIECE_ID, ITEM_ID, VARIANT),
    CONSTRAINT XFK_ARMOR_PIECE_MATERIALS_PIECE__ARMOR_PIECES FOREIGN KEY (ARMOR_PIECE_ID) REFERENCES ARMOR_PIECES (ID),
    CONSTRAINT XFK_ARMOR_PIECE_MATERIALS_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);

CREATE INDEX IF NOT EXISTS XIE_ARMOR_PIECE_MATERIALS_ITEM ON ARMOR_PIECE_MATERIALS (ITEM_ID);


-- Materials of one decoration.
CREATE TABLE IF NOT EXISTS DECORATION_MATERIALS
(
    ID            INTEGER NOT NULL,
    DECORATION_ID INTEGER NOT NULL,
    ITEM_ID       INTEGER NOT NULL,
    AMOUNT        INTEGER NOT NULL,
    VARIANT       INTEGER NOT NULL, -- Zero for the first recipe, one for the second one the game also accepts.
    KEY_MATERIAL  BOOLEAN NOT NULL, -- The smithy shows the recipe once every key material was obtained.
    RULE          TEXT    NOT NULL, -- The same on every row of a recipe: keys by its key materials, always, last_quest after quest 3233.
    PRIMARY KEY (ID),
    CONSTRAINT XCK_DECORATION_MATERIALS_RULE CHECK (RULE IN ('keys', 'always', 'last_quest')),
    CONSTRAINT XAK_DECORATION_MATERIALS_DECORATION_ITEM_VARIANT UNIQUE (DECORATION_ID, ITEM_ID, VARIANT),
    CONSTRAINT XFK_DECORATION_MATERIALS_DECORATION__DECORATIONS FOREIGN KEY (DECORATION_ID) REFERENCES DECORATIONS (ID),
    CONSTRAINT XFK_DECORATION_MATERIALS_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);

CREATE INDEX IF NOT EXISTS XIE_DECORATION_MATERIALS_ITEM ON DECORATION_MATERIALS (ITEM_ID);


-- Every weapon in the game. Names repeat across classes, so RANGED and GAME_INDEX are the key.
CREATE TABLE IF NOT EXISTS WEAPON
(
    ID               INTEGER NOT NULL,
    GAME_INDEX       INTEGER NOT NULL,                -- Position in the weapon list of the game.
    RANGED           BOOLEAN NOT NULL,                -- False for blade weapons, true for bows and bowguns.
    NAME             TEXT    NOT NULL COLLATE NOCASE,
    RARITY           INTEGER NOT NULL,                -- Rarity value.
    PRICE            INTEGER NOT NULL,                -- Price in zenny.
    ATTACK           INTEGER NOT NULL,                -- Raw attack. The game shows it multiplied by a factor of the weapon class.
    DECORATION_SLOTS INTEGER NOT NULL,                -- Number of decoration slots. A set search has to add these to the slots of the armor.
    CLASS            INTEGER NOT NULL CHECK (CLASS BETWEEN 0 AND 10), -- 0 great sword, 1 heavy bowgun, 2 hammer, 3 lance, 4 sword and shield, 5 light bowgun, 6 dual blades, 7 long sword, 8 hunting horn, 9 gunlance, 10 bow.
    DEFENCE          INTEGER NOT NULL,                -- Defence the weapon adds.
    AFFINITY         INTEGER NOT NULL,                -- Percent, can be negative.
    ATTACK_FACTOR    INTEGER NOT NULL,                -- The game shows ATTACK * ATTACK_FACTOR / 100.
    DESCRIPTION      TEXT    NOT NULL,                -- What the game says of it.
    BOX_ORDER        INTEGER NOT NULL,                -- Where the item box of the game sorts it within the class.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_WEAPON_RANGED_GAME_INDEX UNIQUE (RANGED, GAME_INDEX)
);

CREATE INDEX IF NOT EXISTS XIE_WEAPON_NAME ON WEAPON (NAME);


-- The element or status of a weapon. Some dual blades have two, every other weapon at most one.
CREATE TABLE IF NOT EXISTS WEAPON_ATTRIBUTES
(
    WEAPON_ID INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL CHECK (POSITION IN (0, 1)),
    KIND      TEXT    NOT NULL CHECK (KIND IN ('fire', 'water', 'thunder', 'dragon', 'ice', 'poison', 'paralysis', 'sleep')),
    VALUE     INTEGER NOT NULL CHECK (VALUE > 0), -- The game shows ten times this.
    PRIMARY KEY (WEAPON_ID, POSITION),
    CONSTRAINT XFK_WEAPON_ATTRIBUTES_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID)
);


-- The sharpness of a blade weapon. The bar is cut at 150 + 50 * LEVEL, a colour ends at its number.
CREATE TABLE IF NOT EXISTS WEAPON_SHARPNESS
(
    WEAPON_ID INTEGER NOT NULL,
    LEVEL     INTEGER NOT NULL CHECK (LEVEL BETWEEN 0 AND 6),
    RED       INTEGER NOT NULL,
    ORANGE    INTEGER NOT NULL,
    YELLOW    INTEGER NOT NULL,
    GREEN     INTEGER NOT NULL,
    BLUE      INTEGER NOT NULL,
    WHITE     INTEGER NOT NULL,
    PURPLE    INTEGER NOT NULL,
    PRIMARY KEY (WEAPON_ID),
    CONSTRAINT XFK_WEAPON_SHARPNESS_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID)
);


-- What only bowguns have.
CREATE TABLE IF NOT EXISTS WEAPON_BOWGUNS
(
    WEAPON_ID INTEGER NOT NULL,
    RELOAD    INTEGER NOT NULL CHECK (RELOAD BETWEEN 0 AND 9), -- 0 slowest to 9 fastest.
    RECOIL    INTEGER NOT NULL CHECK (RECOIL BETWEEN 0 AND 6), -- 0 strongest to 6 weakest.
    STAGE_1   INTEGER NOT NULL,                                -- Raw attack added at Mod Level 1.
    STAGE_2   INTEGER NOT NULL,
    STAGE_3   INTEGER NOT NULL,
    STAGE_4   INTEGER NOT NULL,
    STAGE_5   INTEGER NOT NULL,
    SHOT_SPEED REAL   NOT NULL,                                -- AMMO.SPEED times this, at the last stage.
    SHOT_REACH REAL   NOT NULL,                                -- AMMO.RANGE_1 to 5 times this.
    SHOT_SPREAD REAL  NOT NULL,                                -- AMMO.SPEED_SPREAD times this.
    SHOT_FALL REAL    NOT NULL,                                -- AMMO.FALL_SPREAD times this.
    SHOT_SWAY REAL    NOT NULL,                                -- AMMO.SWAY times this.
    PRIMARY KEY (WEAPON_ID),
    CONSTRAINT XFK_WEAPON_BOWGUNS_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID)
);


-- The shot of a bow at each charge level.
CREATE TABLE IF NOT EXISTS WEAPON_SHOTS
(
    WEAPON_ID INTEGER NOT NULL,
    LEVEL     INTEGER NOT NULL CHECK (LEVEL BETWEEN 1 AND 4),
    KIND      INTEGER NOT NULL CHECK (KIND BETWEEN 0 AND 14), -- 0 to 4 Rapid 1 to 5, 5 to 9 Scatter 1 to 5, 10 to 14 Pierce 1 to 5.
    EXTRA     BOOLEAN NOT NULL,                               -- True for the level only Capacity Up gives.
    PRIMARY KEY (WEAPON_ID, LEVEL),
    CONSTRAINT XFK_WEAPON_SHOTS_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID)
);


-- One weapon upgrades into another. A weapon can have several parents.
CREATE TABLE IF NOT EXISTS WEAPON_UPGRADE
(
    ID      INTEGER NOT NULL,
    FROM_ID INTEGER NOT NULL,
    TO_ID   INTEGER NOT NULL,
    PRIMARY KEY (ID),
    CONSTRAINT XAK_WEAPON_UPGRADE_FROM_TO UNIQUE (FROM_ID, TO_ID),
    CONSTRAINT XFK_WEAPON_UPGRADE_FROM__WEAPON FOREIGN KEY (FROM_ID) REFERENCES WEAPON (ID),
    CONSTRAINT XFK_WEAPON_UPGRADE_TO__WEAPON FOREIGN KEY (TO_ID) REFERENCES WEAPON (ID)
);

CREATE INDEX IF NOT EXISTS XIE_WEAPON_UPGRADE_TO ON WEAPON_UPGRADE (TO_ID);


-- Materials of one weapon.
CREATE TABLE IF NOT EXISTS WEAPON_MATERIALS
(
    ID        INTEGER NOT NULL,
    WEAPON_ID INTEGER NOT NULL,
    ITEM_ID   INTEGER NOT NULL,
    AMOUNT    INTEGER NOT NULL,
    KIND      TEXT    NOT NULL COLLATE NOCASE, -- forge to make it from nothing, ticket for the ticket variant of that, upgrade to reach it from a weapon it upgrades from.
    KEY_MATERIAL BOOLEAN NOT NULL, -- As in ARMOR_PIECE_MATERIALS, false for an upgrade.
    RULE         TEXT, -- As in ARMOR_PIECE_MATERIALS, NULL for an upgrade.
    PRIMARY KEY (ID),
    CONSTRAINT XCK_WEAPON_MATERIALS_RULE CHECK ((KIND = 'upgrade') = (RULE IS NULL) AND (RULE IS NULL OR RULE IN ('keys', 'always', 'last_quest'))),
    CONSTRAINT XAK_WEAPON_MATERIALS_WEAPON_ITEM_KIND UNIQUE (WEAPON_ID, ITEM_ID, KIND),
    CONSTRAINT XFK_WEAPON_MATERIALS_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID),
    CONSTRAINT XFK_WEAPON_MATERIALS_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);

CREATE INDEX IF NOT EXISTS XIE_WEAPON_MATERIALS_ITEM ON WEAPON_MATERIALS (ITEM_ID);


-- Weapons of the recipes the smithy lists as ??????: the stone gives one of three by chance, for 1000z.
CREATE TABLE IF NOT EXISTS WEAPON_DRAWS
(
    ID        INTEGER NOT NULL,
    WEAPON_ID INTEGER NOT NULL,
    ITEM_ID   INTEGER NOT NULL,
    AMOUNT    INTEGER NOT NULL,
    CHANCE    INTEGER NOT NULL, -- Percent, 5, 25 or 70.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_WEAPON_DRAWS_WEAPON UNIQUE (WEAPON_ID),
    CONSTRAINT XCK_WEAPON_DRAWS_CHANCE CHECK (CHANCE BETWEEN 1 AND 100),
    CONSTRAINT XFK_WEAPON_DRAWS_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID),
    CONSTRAINT XFK_WEAPON_DRAWS_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);

CREATE INDEX IF NOT EXISTS XIE_WEAPON_DRAWS_ITEM ON WEAPON_DRAWS (ITEM_ID);


-- One upgrade step of an armor piece, computed from the thresholds and price classes of the game.
CREATE TABLE IF NOT EXISTS ARMOR_UPGRADES
(
    ID             INTEGER NOT NULL,
    ARMOR_PIECE_ID INTEGER NOT NULL,
    LEVEL          INTEGER NOT NULL, -- The level the step reaches, from 1. Each level adds 2 defence.
    PRICE          INTEGER NOT NULL, -- Price of the step in zenny.
    ITEM_ID        INTEGER NOT NULL, -- The armor sphere the step needs.
    AMOUNT         INTEGER NOT NULL,
    EXTENDED       BOOLEAN NOT NULL, -- Only after quest 3233, Absolute Zero.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_ARMOR_UPGRADES_PIECE_LEVEL UNIQUE (ARMOR_PIECE_ID, LEVEL),
    CONSTRAINT XFK_ARMOR_UPGRADES_PIECE__ARMOR_PIECES FOREIGN KEY (ARMOR_PIECE_ID) REFERENCES ARMOR_PIECES (ID),
    CONSTRAINT XFK_ARMOR_UPGRADES_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);


-- Armor the Felyne beside the smithy sells for the full price. Stages 1, 2 and 3 open with quests 10104, 10302 and 10501.
CREATE TABLE IF NOT EXISTS FELYNE_ARMOR
(
    ID             INTEGER NOT NULL,
    ARMOR_PIECE_ID INTEGER NOT NULL,
    STAGE          INTEGER NOT NULL, -- The offer of the game, 0 to 3, each one a separate list.
    FEMALE         BOOLEAN NOT NULL, -- False for the list a male hunter sees, true for the female one.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_FELYNE_ARMOR_PIECE_STAGE_FEMALE UNIQUE (ARMOR_PIECE_ID, STAGE, FEMALE),
    CONSTRAINT XFK_FELYNE_ARMOR_PIECE__ARMOR_PIECES FOREIGN KEY (ARMOR_PIECE_ID) REFERENCES ARMOR_PIECES (ID)
);


-- Weapons the Felyne beside the smithy sells for the full price.
CREATE TABLE IF NOT EXISTS FELYNE_WEAPONS
(
    ID        INTEGER NOT NULL,
    WEAPON_ID INTEGER NOT NULL,
    STAGE     INTEGER NOT NULL, -- The offer of the game, 0 to 3, each one a separate list.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_FELYNE_WEAPONS_WEAPON_STAGE UNIQUE (WEAPON_ID, STAGE),
    CONSTRAINT XFK_FELYNE_WEAPONS_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID)
);


-- Lists of which the game gives one item, every different one once.
CREATE TABLE IF NOT EXISTS CHANCE_LIST
(
    ID INTEGER NOT NULL,
    PRIMARY KEY (ID)
);


-- The chances of a list add up to 100. The same item can stand in it more than once.
CREATE TABLE IF NOT EXISTS CHANCE_LIST_ITEM
(
    LIST_ID  INTEGER NOT NULL,
    POSITION INTEGER NOT NULL,
    ITEM_ID  INTEGER NOT NULL,
    AMOUNT   INTEGER NOT NULL,
    CHANCE   INTEGER NOT NULL, -- In percent.
    PRIMARY KEY (LIST_ID, POSITION),
    CONSTRAINT XFK_CHANCE_LIST_ITEM_LIST__CHANCE_LIST FOREIGN KEY (LIST_ID) REFERENCES CHANCE_LIST (ID),
    CONSTRAINT XFK_CHANCE_LIST_ITEM_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);

CREATE INDEX IF NOT EXISTS XIE_CHANCE_LIST_ITEM_ITEM ON CHANCE_LIST_ITEM (ITEM_ID);


-- The pictures of the maps with the numbers of their areas, cut from the player's own copy of the game.
CREATE TABLE IF NOT EXISTS MAP_PICTURE
(
    ID     INTEGER NOT NULL,
    WIDTH  INTEGER NOT NULL,
    HEIGHT INTEGER NOT NULL,
    PIXELS BLOB    NOT NULL, -- RGBA, row after row.
    PRIMARY KEY (ID)
);


-- Where the quests are, by day and night two of them.
CREATE TABLE IF NOT EXISTS MAP
(
    ID         INTEGER NOT NULL, -- As the game counts them, 24 and 25 do not exist.
    NAME       TEXT    NOT NULL, -- The three of the Tower have the same one.
    PICTURE_ID INTEGER NOT NULL,
    SIGN       INTEGER NOT NULL, -- On the card of a quest, CARD_PICTURE zone_<SIGN>.
    PRIMARY KEY (ID),
    CONSTRAINT XFK_MAP_PICTURE__MAP_PICTURE FOREIGN KEY (PICTURE_ID) REFERENCES MAP_PICTURE (ID)
);


-- What the game draws on the card of a quest.
CREATE TABLE IF NOT EXISTS CARD_PICTURE
(
    NAME   TEXT    NOT NULL, -- parchment, zone_<MAP.SIGN> or a QUESTS.TYPE. A hunt has hunting and hunting_other by turns, an epic one the same.
    WIDTH  INTEGER NOT NULL,
    HEIGHT INTEGER NOT NULL,
    PIXELS BLOB    NOT NULL, -- RGBA, row after row.
    PRIMARY KEY (NAME)
);


-- The areas of a map.
CREATE TABLE IF NOT EXISTS MAP_AREA
(
    MAP_ID INTEGER NOT NULL,
    AREA   INTEGER NOT NULL, -- 0 is the camp.
    LABEL  INTEGER,          -- The number on the picture, 0 for the camp, nothing for the secret area.
    PRIMARY KEY (MAP_ID, AREA),
    CONSTRAINT XFK_MAP_AREA_MAP__MAP FOREIGN KEY (MAP_ID) REFERENCES MAP (ID)
);


-- Every quest of the game by its number, from the quest subfiles of DATA.BIN. 10104 is the fourth quest
-- of the village elder at 2 stars, common/felyne_quests.h names the three that open the Felyne stages.
CREATE TABLE IF NOT EXISTS QUESTS
(
    ID   INTEGER NOT NULL,                -- Quest number of the game.
    NAME TEXT    NOT NULL COLLATE NOCASE,
    GIVER TEXT   NOT NULL,                -- village, nekoht, guild, event, challenge, treasure or training.
    RANK TEXT    NOT NULL,                -- first, low, high, g, treasure or training, decides what the monsters and zones give.
    STARS INTEGER NOT NULL,               -- 9 to 11 of the guild are G1 to G3.
    MAP_ID INTEGER NOT NULL,
    GOAL TEXT    NOT NULL,                -- The texts keep the line breaks of the game.
    FAILURE TEXT NOT NULL,
    DESCRIPTION TEXT NOT NULL,
    CLIENT TEXT  NOT NULL,
    FEE INTEGER  NOT NULL,                -- Zenny, as the next two.
    REWARD INTEGER NOT NULL,
    PENALTY INTEGER NOT NULL,             -- For every faint.
    FRAMES INTEGER NOT NULL,              -- Until it is lost, 30 a second.
    REQUIREMENT TEXT,                     -- What the game asks of the hunter.
    TYPE TEXT    NOT NULL,                -- slaying, gathering, hunting, special, treasure or epic.
    CLEAR_BIT INTEGER,                    -- Of the save, set once the hunter cleared it. The game notes no event and no challenge.
    MONSTERS TEXT NOT NULL,               -- As the card of the quest names them, up to two lines.
    PRIMARY KEY (ID),
    CONSTRAINT XFK_QUESTS_MAP__MAP FOREIGN KEY (MAP_ID) REFERENCES MAP (ID)
);


-- What a quest gives at its end.
CREATE TABLE IF NOT EXISTS QUEST_REWARD
(
    QUEST_ID  INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL,
    KIND      TEXT    NOT NULL, -- main and extra always, slain when the target was killed, hunted, minutes and points as CONDITION says.
    CONDITION INTEGER,          -- At least so many hunted, within so many minutes or for at least so many points.
    LIST_ID   INTEGER NOT NULL,
    PRIMARY KEY (QUEST_ID, POSITION),
    CONSTRAINT XFK_QUEST_REWARD_QUEST__QUESTS FOREIGN KEY (QUEST_ID) REFERENCES QUESTS (ID),
    CONSTRAINT XFK_QUEST_REWARD_LIST__CHANCE_LIST FOREIGN KEY (LIST_ID) REFERENCES CHANCE_LIST (ID)
);

CREATE INDEX IF NOT EXISTS XIE_QUEST_REWARD_LIST ON QUEST_REWARD (LIST_ID);


-- What lies in the box at the camp.
CREATE TABLE IF NOT EXISTS QUEST_SUPPLY
(
    QUEST_ID INTEGER NOT NULL,
    POSITION INTEGER NOT NULL,
    ITEM_ID  INTEGER NOT NULL,
    AMOUNT   INTEGER NOT NULL,
    PRIMARY KEY (QUEST_ID, POSITION),
    CONSTRAINT XFK_QUEST_SUPPLY_QUEST__QUESTS FOREIGN KEY (QUEST_ID) REFERENCES QUESTS (ID),
    CONSTRAINT XFK_QUEST_SUPPLY_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);

CREATE INDEX IF NOT EXISTS XIE_QUEST_SUPPLY_ITEM ON QUEST_SUPPLY (ITEM_ID);


-- Everything a hunter meets, for the reference. The large ones are the monsters of MONSTER and a second Rajang that only gives other materials.
CREATE TABLE IF NOT EXISTS CREATURE
(
    ID    INTEGER NOT NULL, -- The number of the game, MONSTER.ID of a large one.
    NAME  TEXT    NOT NULL COLLATE NOCASE,
    ICON  INTEGER NOT NULL, -- As MONSTER.ICON.
    LARGE INTEGER NOT NULL,
    TYPE  TEXT    NOT NULL, -- As the monster list of the game calls it, "Flying Wyvern".
    PRIMARY KEY (ID),
    CONSTRAINT XAK_CREATURE_NAME UNIQUE (NAME)
);


-- What each part that can be hit lets through, in percent.
CREATE TABLE IF NOT EXISTS CREATURE_PART
(
    CREATURE_ID INTEGER NOT NULL,
    POSITION    INTEGER NOT NULL, -- As MONSTER_PART.POSITION.
    CUT         INTEGER NOT NULL,
    IMPACT      INTEGER NOT NULL,
    SHOT        INTEGER NOT NULL,
    FIRE        INTEGER NOT NULL,
    WATER       INTEGER NOT NULL,
    ICE         INTEGER NOT NULL,
    THUNDER     INTEGER NOT NULL,
    DRAGON      INTEGER NOT NULL,
    STUN        INTEGER NOT NULL,
    PRIMARY KEY (CREATURE_ID, POSITION),
    CONSTRAINT XFK_CREATURE_PART_CREATURE__CREATURE FOREIGN KEY (CREATURE_ID) REFERENCES CREATURE (ID)
);


-- What breaks on a creature.
CREATE TABLE IF NOT EXISTS CREATURE_BREAK
(
    CREATURE_ID INTEGER NOT NULL,
    POSITION    INTEGER NOT NULL,
    NUMBER      INTEGER,          -- CREATURE_REWARD.BREAK, nothing for a tail that only falls off.
    PART        INTEGER NOT NULL, -- CREATURE_PART.POSITION.
    TIMES       INTEGER NOT NULL, -- How often its health has to run out.
    BELOW       INTEGER,          -- Only with less than so many percent of the health of the creature.
    ALL_OF_THEM INTEGER NOT NULL, -- 1 when both claws or all legs have to.
    FALLS_OFF   INTEGER NOT NULL,
    PRIMARY KEY (CREATURE_ID, POSITION),
    CONSTRAINT XFK_CREATURE_BREAK_PART__CREATURE_PART FOREIGN KEY (CREATURE_ID, PART) REFERENCES CREATURE_PART (CREATURE_ID, POSITION)
);


-- What a hit has to be to count for a break, all of it at once.
CREATE TABLE IF NOT EXISTS CREATURE_BREAK_NEED
(
    CREATURE_ID INTEGER NOT NULL,
    POSITION    INTEGER NOT NULL,
    KIND        TEXT    NOT NULL, -- cut, impact, fire, water, thunder, ice or dragon.
    PRIMARY KEY (CREATURE_ID, POSITION, KIND),
    CONSTRAINT XFK_CREATURE_BREAK_NEED_BREAK__CREATURE_BREAK FOREIGN KEY (CREATURE_ID, POSITION) REFERENCES CREATURE_BREAK (CREATURE_ID, POSITION)
);


-- What builds up in a creature. A status without a row never comes.
CREATE TABLE IF NOT EXISTS CREATURE_STATUS
(
    CREATURE_ID  INTEGER NOT NULL,
    STATUS       TEXT    NOT NULL, -- poison, paralysis, sleep or stun.
    THRESHOLD    INTEGER NOT NULL,
    GROWTH       INTEGER NOT NULL, -- Of the threshold after each time.
    DRAIN        INTEGER NOT NULL, -- What built up falls by it every DRAIN_FRAMES, 30 a second.
    DRAIN_FRAMES INTEGER NOT NULL,
    PRIMARY KEY (CREATURE_ID, STATUS),
    CONSTRAINT XFK_CREATURE_STATUS_CREATURE__CREATURE FOREIGN KEY (CREATURE_ID) REFERENCES CREATURE (ID)
);


-- A way of a large creature through a map. The quests that ask for the same one share it.
CREATE TABLE IF NOT EXISTS ROUTE
(
    ID          INTEGER NOT NULL,
    CREATURE_ID INTEGER NOT NULL,
    MAP_ID      INTEGER NOT NULL,
    SLEEPS      INTEGER NOT NULL, -- 1 when it goes to sleep by itself with little health left.
    NEST_AREA   INTEGER,          -- Where it sleeps, NULL when it does so wherever it is.
    NEST_X      REAL,             -- On the picture of the map, as in GATHER_POINT.
    NEST_Y      REAL,
    PRIMARY KEY (ID),
    CONSTRAINT XFK_ROUTE_CREATURE__CREATURE FOREIGN KEY (CREATURE_ID) REFERENCES CREATURE (ID),
    CONSTRAINT XFK_ROUTE_MAP__MAP FOREIGN KEY (MAP_ID) REFERENCES MAP (ID)
);


-- The ways somebody has followed, half an hour of the code of the game without a hunter near. It comes with MONSTER_FIGHT, the others have no rows
-- in the other tables of a route.
CREATE TABLE IF NOT EXISTS ROUTE_WALK
(
    ROUTE_ID INTEGER NOT NULL,
    RETURNS  INTEGER NOT NULL, -- 1 when it begins again after the last step, 0 when it stays there.
    PRIMARY KEY (ROUTE_ID),
    CONSTRAINT XFK_ROUTE_WALK_ROUTE__ROUTE FOREIGN KEY (ROUTE_ID) REFERENCES ROUTE (ID)
);


-- The areas it usually goes through. Areas are those of MAP_AREA.
CREATE TABLE IF NOT EXISTS ROUTE_STEP
(
    ROUTE_ID INTEGER NOT NULL,
    POSITION INTEGER NOT NULL,
    AREA     INTEGER NOT NULL,
    PRIMARY KEY (ROUTE_ID, POSITION),
    CONSTRAINT XFK_ROUTE_STEP_ROUTE__ROUTE FOREIGN KEY (ROUTE_ID) REFERENCES ROUTE (ID)
);


CREATE TABLE IF NOT EXISTS ROUTE_AREA
(
    ROUTE_ID  INTEGER NOT NULL,
    AREA      INTEGER NOT NULL,
    SHARE     REAL    NOT NULL, -- Of its time, 0 for one it only came into in other walks.
    PICTURE_X REAL    NOT NULL, -- The middle of its stay, as in GATHER_POINT.
    PICTURE_Y REAL    NOT NULL,
    PRIMARY KEY (ROUTE_ID, AREA),
    CONSTRAINT XFK_ROUTE_AREA_ROUTE__ROUTE FOREIGN KEY (ROUTE_ID) REFERENCES ROUTE (ID)
);


-- All of its ways between two areas, also those it takes only sometimes, from the chances in its program.
CREATE TABLE IF NOT EXISTS ROUTE_WAY
(
    ROUTE_ID  INTEGER NOT NULL,
    FROM_AREA INTEGER NOT NULL,
    TO_AREA   INTEGER NOT NULL,
    CHANCE    REAL    NOT NULL, -- Those out of one area are 1 together.
    PRIMARY KEY (ROUTE_ID, FROM_AREA, TO_AREA),
    CONSTRAINT XFK_ROUTE_WAY_ROUTE__ROUTE FOREIGN KEY (ROUTE_ID) REFERENCES ROUTE (ID)
);


-- The same ways with what they depend on: one area may be several stops, where it goes next can depend on where it came from. It begins with stop 0.
CREATE TABLE IF NOT EXISTS ROUTE_STOP
(
    ROUTE_ID INTEGER NOT NULL,
    STOP     INTEGER NOT NULL,
    AREA     INTEGER NOT NULL,
    PRIMARY KEY (ROUTE_ID, STOP),
    CONSTRAINT XFK_ROUTE_STOP_ROUTE__ROUTE FOREIGN KEY (ROUTE_ID) REFERENCES ROUTE (ID)
);


-- None out of a stop where it stays.
CREATE TABLE IF NOT EXISTS ROUTE_TURN
(
    ROUTE_ID  INTEGER NOT NULL,
    FROM_STOP INTEGER NOT NULL,
    TO_STOP   INTEGER NOT NULL,
    CHANCE    REAL    NOT NULL, -- Those out of one stop are 1 together.
    PRIMARY KEY (ROUTE_ID, FROM_STOP, TO_STOP),
    CONSTRAINT XFK_ROUTE_TURN_FROM_STOP__ROUTE_STOP FOREIGN KEY (ROUTE_ID, FROM_STOP) REFERENCES ROUTE_STOP (ROUTE_ID, STOP),
    CONSTRAINT XFK_ROUTE_TURN_TO_STOP__ROUTE_STOP FOREIGN KEY (ROUTE_ID, TO_STOP) REFERENCES ROUTE_STOP (ROUTE_ID, STOP)
);


-- Who stands where in a quest. Some small ones are there only for a time.
CREATE TABLE IF NOT EXISTS QUEST_MONSTER
(
    QUEST_ID    INTEGER NOT NULL,
    POSITION    INTEGER NOT NULL,
    CREATURE_ID INTEGER NOT NULL,
    AREA        INTEGER NOT NULL, -- Of the map of the quest, 0 is the camp. Not always the number on the map.
    HEALTH      INTEGER NOT NULL,
    PICTURE_X   REAL    NOT NULL, -- Where it is on the picture of the map.
    PICTURE_Y   REAL    NOT NULL,
    ROUTE_ID    INTEGER, -- Of a large one, NULL on a map with one area.
    PRIMARY KEY (QUEST_ID, POSITION),
    CONSTRAINT XFK_QUEST_MONSTER_ROUTE__ROUTE FOREIGN KEY (ROUTE_ID) REFERENCES ROUTE (ID),
    CONSTRAINT XFK_QUEST_MONSTER_QUEST__QUESTS FOREIGN KEY (QUEST_ID) REFERENCES QUESTS (ID),
    CONSTRAINT XFK_QUEST_MONSTER_CREATURE__CREATURE FOREIGN KEY (CREATURE_ID) REFERENCES CREATURE (ID)
);

CREATE INDEX IF NOT EXISTS XIE_QUEST_MONSTER_CREATURE ON QUEST_MONSTER (CREATURE_ID);


-- What a quest wants slain or captured. Nothing for one that asks for items or only for the time.
CREATE TABLE IF NOT EXISTS QUEST_TARGET
(
    QUEST_ID    INTEGER NOT NULL,
    POSITION    INTEGER NOT NULL,
    CREATURE_ID INTEGER NOT NULL,
    COUNT       INTEGER NOT NULL,
    PRIMARY KEY (QUEST_ID, POSITION),
    CONSTRAINT XFK_QUEST_TARGET_QUEST__QUESTS FOREIGN KEY (QUEST_ID) REFERENCES QUESTS (ID),
    CONSTRAINT XFK_QUEST_TARGET_CREATURE__CREATURE FOREIGN KEY (CREATURE_ID) REFERENCES CREATURE (ID)
);


-- What is carved from a creature or picked up behind it, only in the ranks it is met in.
CREATE TABLE IF NOT EXISTS CARVE
(
    CREATURE_ID INTEGER NOT NULL,
    RANK        TEXT    NOT NULL, -- As QUESTS.RANK.
    PLACE       TEXT    NOT NULL, -- body, tail, back (while it lives), feigned (while it plays dead) or dropped.
    NUMBER      INTEGER NOT NULL, -- Of the things it drops, from 1. 0 for the only one.
    TIMES       INTEGER NOT NULL, -- From all places of a large body together.
    LIST_ID     INTEGER NOT NULL,
    PRIMARY KEY (CREATURE_ID, RANK, PLACE, NUMBER),
    CONSTRAINT XFK_CARVE_CREATURE__CREATURE FOREIGN KEY (CREATURE_ID) REFERENCES CREATURE (ID),
    CONSTRAINT XFK_CARVE_LIST__CHANCE_LIST FOREIGN KEY (LIST_ID) REFERENCES CHANCE_LIST (ID)
);

CREATE INDEX IF NOT EXISTS XIE_CARVE_LIST ON CARVE (LIST_ID);


-- What the end of a quest adds for a capture or a broken part.
CREATE TABLE IF NOT EXISTS CREATURE_REWARD
(
    CREATURE_ID INTEGER NOT NULL,
    RANK        TEXT    NOT NULL, -- As QUESTS.RANK.
    POSITION    INTEGER NOT NULL,
    BREAK       INTEGER,          -- The breaks of a creature by the number of the game, nothing for a capture.
    PART        INTEGER,          -- CREATURE_PART.POSITION, nothing for a capture.
    LIST_ID     INTEGER NOT NULL,
    PRIMARY KEY (CREATURE_ID, RANK, POSITION),
    CONSTRAINT XFK_CREATURE_REWARD_CREATURE__CREATURE FOREIGN KEY (CREATURE_ID) REFERENCES CREATURE (ID),
    CONSTRAINT XFK_CREATURE_REWARD_PART__CREATURE_PART FOREIGN KEY (CREATURE_ID, PART) REFERENCES CREATURE_PART (CREATURE_ID, POSITION),
    CONSTRAINT XFK_CREATURE_REWARD_LIST__CHANCE_LIST FOREIGN KEY (LIST_ID) REFERENCES CHANCE_LIST (ID)
);

CREATE INDEX IF NOT EXISTS XIE_CREATURE_REWARD_LIST ON CREATURE_REWARD (LIST_ID);


-- Where a hunter gathers, in any quest of the map.
CREATE TABLE IF NOT EXISTS GATHER_POINT
(
    ID     INTEGER NOT NULL,
    MAP_ID INTEGER NOT NULL,
    AREA   INTEGER NOT NULL, -- MAP_AREA.AREA, 0 is the camp.
    KIND   TEXT    NOT NULL, -- gather, mine or bugs.
    X      REAL    NOT NULL, -- On the picture of the map.
    Y      REAL    NOT NULL,
    PRIMARY KEY (ID),
    CONSTRAINT XFK_GATHER_POINT_MAP__MAP FOREIGN KEY (MAP_ID) REFERENCES MAP (ID)
);


-- What a point gives in most quests of the rank. The chances add up to less than 100 when it sometimes gives nothing.
CREATE TABLE IF NOT EXISTS GATHER_LIST
(
    POINT_ID INTEGER NOT NULL,
    RANK     TEXT    NOT NULL, -- As QUESTS.RANK, without a row the point is not there.
    LIST_ID  INTEGER NOT NULL,
    PRIMARY KEY (POINT_ID, RANK),
    CONSTRAINT XFK_GATHER_LIST_POINT__GATHER_POINT FOREIGN KEY (POINT_ID) REFERENCES GATHER_POINT (ID),
    CONSTRAINT XFK_GATHER_LIST_LIST__CHANCE_LIST FOREIGN KEY (LIST_ID) REFERENCES CHANCE_LIST (ID)
);


-- The points that give something else in a quest than in the others of its rank.
CREATE TABLE IF NOT EXISTS QUEST_GATHER
(
    QUEST_ID INTEGER NOT NULL,
    POINT_ID INTEGER NOT NULL,
    LIST_ID  INTEGER,          -- Nothing when the point is not there.
    PRIMARY KEY (QUEST_ID, POINT_ID),
    CONSTRAINT XFK_QUEST_GATHER_QUEST__QUESTS FOREIGN KEY (QUEST_ID) REFERENCES QUESTS (ID),
    CONSTRAINT XFK_QUEST_GATHER_POINT__GATHER_POINT FOREIGN KEY (POINT_ID) REFERENCES GATHER_POINT (ID),
    CONSTRAINT XFK_QUEST_GATHER_LIST__CHANCE_LIST FOREIGN KEY (LIST_ID) REFERENCES CHANCE_LIST (ID)
);



-- The large monsters, by the number the game gives a kind. A name the game gives to several has a number.
CREATE TABLE IF NOT EXISTS MONSTER
(
    ID   INTEGER NOT NULL,
    NAME TEXT    NOT NULL COLLATE NOCASE,
    ICON INTEGER NOT NULL, -- Its picture in the monster list of the game, drawn from ICONS row monster_<ICON>.
    PRIMARY KEY (ID),
    CONSTRAINT XAK_MONSTER_NAME UNIQUE (NAME)
);


-- What each part of a monster lets through, in percent.
CREATE TABLE IF NOT EXISTS MONSTER_PART
(
    MONSTER_ID INTEGER NOT NULL,
    POSITION   INTEGER NOT NULL,
    CUT        INTEGER NOT NULL,
    IMPACT     INTEGER NOT NULL,
    SHOT       INTEGER NOT NULL,
    FIRE       INTEGER NOT NULL,
    WATER      INTEGER NOT NULL,
    ICE        INTEGER NOT NULL,
    THUNDER    INTEGER NOT NULL,
    DRAGON     INTEGER NOT NULL,
    STUN       INTEGER NOT NULL,
    PRIMARY KEY (MONSTER_ID, POSITION),
    CONSTRAINT XFK_MONSTER_PART_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
);


-- What a shot can hit of a monster in its most usual pose, in the order the game tries it: a sphere from one point to another.
-- A part of MONSTER_PART without one is never hit.
CREATE TABLE IF NOT EXISTS MONSTER_BODY
(
    MONSTER_ID INTEGER NOT NULL,
    POSITION   INTEGER NOT NULL,
    PART       INTEGER NOT NULL, -- MONSTER_PART.POSITION, what it lets through.
    COUNTED    INTEGER NOT NULL, -- MONSTER_BREAK.PART, whose health the damage wears down. Some have no such row and never react.
    RADIUS     REAL    NOT NULL,
    FROM_X     REAL    NOT NULL, -- Y goes up.
    FROM_Y     REAL    NOT NULL,
    FROM_Z     REAL    NOT NULL,
    TO_X       REAL    NOT NULL,
    TO_Y       REAL    NOT NULL,
    TO_Z       REAL    NOT NULL,
    PRIMARY KEY (MONSTER_ID, POSITION),
    CONSTRAINT XFK_MONSTER_BODY_PART__MONSTER_PART FOREIGN KEY (MONSTER_ID, PART) REFERENCES MONSTER_PART (MONSTER_ID, POSITION)
);


-- How poison builds up in a monster and what it does. Times are frames, 30 in a second.
CREATE TABLE IF NOT EXISTS MONSTER_POISON
(
    MONSTER_ID   INTEGER NOT NULL,
    THRESHOLD    INTEGER NOT NULL, -- -1 when nothing poisons it.
    DRAIN_FRAMES INTEGER NOT NULL, -- What built up falls by DRAIN this often.
    DRAIN        INTEGER NOT NULL,
    TICK_DAMAGE  INTEGER NOT NULL,
    LENGTH       INTEGER NOT NULL,
    TICK_FRAMES  INTEGER NOT NULL,
    GROWTH       INTEGER NOT NULL, -- Of the threshold after each poisoning.
    PRIMARY KEY (MONSTER_ID),
    CONSTRAINT XFK_MONSTER_POISON_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
);


-- What stops a monster for a while and how it builds up. Times are frames, LENGTH and RAISED are measured. A status without a row never comes.
-- The threshold grows CODE_VALUE status.growths times, status.growths_hard times in the quests of MONSTER_RANK.HARD.
CREATE TABLE IF NOT EXISTS MONSTER_STATUS
(
    MONSTER_ID   INTEGER NOT NULL,
    STATUS       TEXT    NOT NULL CHECK (STATUS IN ('paralysis', 'stun', 'sleep')),
    THRESHOLD    INTEGER NOT NULL,
    DRAIN_FRAMES INTEGER NOT NULL, -- What built up falls by DRAIN this often.
    DRAIN        INTEGER NOT NULL,
    GROWTH       INTEGER NOT NULL, -- Of the threshold after each time.
    LENGTH       INTEGER NOT NULL, -- A sleeping monster wakes at the first hit.
    RAISED       REAL    NOT NULL, -- The part of LENGTH when raw damage counts CODE_VALUE status.raised times.
    PRIMARY KEY (MONSTER_ID, STATUS),
    CONSTRAINT XFK_MONSTER_STATUS_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
);


-- How the damage makes a monster angry. A monster without a row never is.
CREATE TABLE IF NOT EXISTS MONSTER_RAGE
(
    MONSTER_ID INTEGER NOT NULL,
    THRESHOLD  INTEGER NOT NULL,
    LENGTH     INTEGER NOT NULL, -- frames.
    DEFENCE    REAL    NOT NULL, -- the part of every hit that counts then, times MONSTER_RANK.DAMAGE.
    FACTOR_0   REAL    NOT NULL, -- of the damage that counts towards THRESHOLD, at full health.
    FACTOR_1   REAL    NOT NULL, -- above 90 percent of it, and so on in tens.
    FACTOR_2   REAL    NOT NULL,
    FACTOR_3   REAL    NOT NULL,
    FACTOR_4   REAL    NOT NULL,
    FACTOR_5   REAL    NOT NULL,
    FACTOR_6   REAL    NOT NULL,
    FACTOR_7   REAL    NOT NULL,
    FACTOR_8   REAL    NOT NULL,
    FACTOR_9   REAL    NOT NULL,
    FACTOR_10  REAL    NOT NULL,
    ATTACK     REAL    NOT NULL, -- times MONSTER_ATTACK.MIGHT then.
    PRIMARY KEY (MONSTER_ID),
    CONSTRAINT XFK_MONSTER_RAGE_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
);


-- Where the parts of a monster are in a fight and for how long. Heights are above the ground, NULL for a part that is not there or under the ground.
CREATE TABLE IF NOT EXISTS MONSTER_STANCE
(
    MONSTER_ID INTEGER NOT NULL,
    HARD       INTEGER NOT NULL CHECK (HARD IN (0, 1)), -- 1 for the quests that make it fight harder, without rows the fight is the usual one.
    PHASE      INTEGER NOT NULL CHECK (PHASE BETWEEN 0 AND 5), -- the usual fight, rage, a reaction, paralysed, stunned, asleep. No rows of rage for a monster that dies before.
    BROKEN     INTEGER NOT NULL, -- the part whose health just ran out in a reaction, -1 in the rest of the fight.
    POSITION   INTEGER NOT NULL,
    FRAMES     INTEGER NOT NULL,
    NEAR       INTEGER NOT NULL CHECK (NEAR IN (0, 1)), -- 1 when a hunter that runs after it can touch it.
    LOW_0      INTEGER, -- the lowest point of MONSTER_PART.POSITION 0 and so on.
    LOW_1      INTEGER,
    LOW_2      INTEGER,
    LOW_3      INTEGER,
    LOW_4      INTEGER,
    LOW_5      INTEGER,
    LOW_6      INTEGER,
    PRIMARY KEY (MONSTER_ID, HARD, PHASE, BROKEN, POSITION),
    CONSTRAINT XFK_MONSTER_STANCE_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
) WITHOUT ROWID;


-- What reaches the hunter in a fight, measured where it stands. No rows for a monster that attacks nobody.
CREATE TABLE IF NOT EXISTS MONSTER_ATTACK
(
    MONSTER_ID      INTEGER NOT NULL,
    HARD            INTEGER NOT NULL CHECK (HARD IN (0, 1)), -- as of MONSTER_STANCE.
    ENRAGED         INTEGER NOT NULL CHECK (ENRAGED IN (0, 1)),
    FAR             INTEGER NOT NULL CHECK (FAR IN (0, 1)), -- 1 for a hunter that shoots, the same for every part, the others run to the part.
    PART            INTEGER NOT NULL, -- MONSTER_PART.POSITION, some have no such row and cannot be hit.
    POSITION        INTEGER NOT NULL,
    KIND            INTEGER NOT NULL, -- 1 to 4 a blow, 5 to 7 wind, 19 and 20 a quake, 22 to 25 a roar, 26 to 30 a loud one.
    PUSH            INTEGER NOT NULL, -- against a shield.
    NEEDS_GUARD_INC INTEGER NOT NULL CHECK (NEEDS_GUARD_INC IN (0, 1)),
    FRAMES          INTEGER NOT NULL, -- from the first touch to the last.
    AWAY            INTEGER, -- to the nearest place it does not reach, NULL when that is too far.
    COUNT           REAL    NOT NULL, -- in five minutes.
    MIGHT           REAL    NOT NULL, -- the health it takes without defence, before the rank and the rage.
    PRIMARY KEY (MONSTER_ID, HARD, ENRAGED, FAR, PART, POSITION),
    CONSTRAINT XFK_MONSTER_ATTACK_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
) WITHOUT ROWID;


-- The parts that make a monster react when their health runs out.
CREATE TABLE IF NOT EXISTS MONSTER_BREAK
(
    MONSTER_ID INTEGER NOT NULL,
    PART       INTEGER NOT NULL, -- MONSTER_BODY.COUNTED, not a part of MONSTER_PART.
    HEALTH     INTEGER NOT NULL, -- before the rank.
    FRAMES     INTEGER NOT NULL, -- until it goes on.
    PRIMARY KEY (MONSTER_ID, PART),
    CONSTRAINT XFK_MONSTER_BREAK_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
);


-- The monsters whose fights were watched. The others have no rows in MONSTER_BODY, MONSTER_STATUS, MONSTER_STANCE,
-- MONSTER_ATTACK and MONSTER_BREAK.
CREATE TABLE IF NOT EXISTS MONSTER_FIGHT
(
    MONSTER_ID INTEGER NOT NULL,
    PRIMARY KEY (MONSTER_ID),
    CONSTRAINT XFK_MONSTER_FIGHT_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
);


-- The ranks a monster is hunted in, with the median of the quests.
CREATE TABLE IF NOT EXISTS MONSTER_RANK
(
    MONSTER_ID  INTEGER NOT NULL,
    RANK        INTEGER NOT NULL CHECK (RANK BETWEEN 1 AND 3), -- low, high, G.
    DAMAGE      REAL    NOT NULL, -- the part of every hit that counts.
    PART_HEALTH REAL    NOT NULL, -- times MONSTER_BREAK.HEALTH.
    HEALTH      INTEGER NOT NULL,
    QUEST_FRAMES INTEGER NOT NULL, -- until the quest is lost.
    HARD        INTEGER NOT NULL CHECK (HARD IN (0, 1)), -- which rows of MONSTER_STANCE.
    ATTACK      REAL    NOT NULL, -- times MONSTER_ATTACK.MIGHT.
    PRIMARY KEY (MONSTER_ID, RANK),
    CONSTRAINT XFK_MONSTER_RANK_MONSTER__MONSTER FOREIGN KEY (MONSTER_ID) REFERENCES MONSTER (ID)
);


-- The notes of the hunting horns by the number the game gives them.
CREATE TABLE IF NOT EXISTS NOTE
(
    ID     INTEGER NOT NULL,
    COLOUR INTEGER NOT NULL, -- 0xRRGGBB.
    PRIMARY KEY (ID)
);


-- The three notes of each hunting horn, in the order the game draws them.
CREATE TABLE IF NOT EXISTS WEAPON_NOTES
(
    WEAPON_ID INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL,
    NOTE_ID   INTEGER NOT NULL,
    PRIMARY KEY (WEAPON_ID, POSITION),
    CONSTRAINT XAK_WEAPON_NOTES_WEAPON_NOTE UNIQUE (WEAPON_ID, NOTE_ID),
    CONSTRAINT XFK_WEAPON_NOTES_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID),
    CONSTRAINT XFK_WEAPON_NOTES_NOTE__NOTE FOREIGN KEY (NOTE_ID) REFERENCES NOTE (ID)
);


-- The songs, by their place in the table of the game. Several songs can have the same effect.
CREATE TABLE IF NOT EXISTS SONG
(
    ID     INTEGER NOT NULL,
    EFFECT INTEGER NOT NULL, -- 0 Movement Speed Up, 1 and 2 Attack Up, 30 Element Attack Up are the ones the damage uses.
    NAME   TEXT    NOT NULL COLLATE NOCASE,
    PRIMARY KEY (ID)
);


-- The notes of a song as they are played.
CREATE TABLE IF NOT EXISTS SONG_NOTES
(
    SONG_ID  INTEGER NOT NULL,
    POSITION INTEGER NOT NULL,
    NOTE_ID  INTEGER NOT NULL,
    PRIMARY KEY (SONG_ID, POSITION),
    CONSTRAINT XFK_SONG_NOTES_SONG__SONG FOREIGN KEY (SONG_ID) REFERENCES SONG (ID),
    CONSTRAINT XFK_SONG_NOTES_NOTE__NOTE FOREIGN KEY (NOTE_ID) REFERENCES NOTE (ID)
);


-- The lengths of the hunter's animations. Two units pass in a frame, 60 in a second.
CREATE TABLE IF NOT EXISTS ANIMATION
(
    CLASS  INTEGER NOT NULL, -- of the weapon, as in WEAPON, or -1 for the ones every class has.
    NUMBER INTEGER NOT NULL,
    LENGTH INTEGER NOT NULL,
    PRIMARY KEY (CLASS, NUMBER)
);


-- The moves of the blade classes. Together with MOVE_NEXT they are a graph, the damage looks for its best circle.
-- idle, dodge, hop, guard and bounce are moves too. Every time is in units from the start of the move.
CREATE TABLE IF NOT EXISTS MOVE
(
    ID      INTEGER NOT NULL,
    CLASS   INTEGER NOT NULL,
    NAME    TEXT    NOT NULL,
    LABEL   TEXT    NOT NULL, -- as the window shows it, empty for idle and for charging.
    LENGTH  INTEGER NOT NULL,
    SPIRIT  INTEGER NOT NULL, -- what it takes from the gauge of a long sword.
    BOUNCES INTEGER NOT NULL, -- 0 when the move goes through even with too little sharpness.
    PRIMARY KEY (ID),
    UNIQUE (CLASS, NAME)
);


-- What a move does to a monster and when.
CREATE TABLE IF NOT EXISTS MOVE_HIT
(
    MOVE_ID  INTEGER NOT NULL,
    POSITION INTEGER NOT NULL,
    KIND     TEXT    NOT NULL CHECK (KIND IN ('blade', 'shell', 'wyvern', 'reload')),
    AT       INTEGER NOT NULL,
    POWER    INTEGER NOT NULL, -- in percent of the attack, 0 for all but the blade.
    FREEZE   INTEGER NOT NULL, -- frames a good hit holds the animation.
    SPIRIT   INTEGER NOT NULL, -- what it adds to the gauge.
    FACTOR   INTEGER NOT NULL, -- of the sharpness, in percent, above 100 for a charged slash.
    WELL_TIMED INTEGER NOT NULL CHECK (WELL_TIMED IN (0, 1)), -- 0 when the swing has no good part, a blunt blade does less then.
    STUN     INTEGER NOT NULL, -- before MONSTER_PART.STUN.
    TOP      INTEGER, -- how high above the ground it reaches, NULL for all but the blade.
    PRIMARY KEY (MOVE_ID, POSITION),
    CONSTRAINT XFK_MOVE_HIT_MOVE__MOVE FOREIGN KEY (MOVE_ID) REFERENCES MOVE (ID)
);


-- Which move can follow and from when. A hit counts when it comes before the next move.
CREATE TABLE IF NOT EXISTS MOVE_NEXT
(
    MOVE_ID     INTEGER NOT NULL,
    NEXT_ID     INTEGER NOT NULL,
    AT          INTEGER NOT NULL,
    CHARGE      INTEGER NOT NULL, -- frames of charging after AT, Focus makes them fewer.
    SPIRIT_FROM INTEGER NOT NULL, -- the gauge it needs, 0 to 100.
    SPIRIT_TO   INTEGER NOT NULL,
    PRIMARY KEY (MOVE_ID, NEXT_ID),
    CONSTRAINT XFK_MOVE_NEXT_MOVE__MOVE FOREIGN KEY (MOVE_ID) REFERENCES MOVE (ID),
    CONSTRAINT XFK_MOVE_NEXT_NEXT__MOVE FOREIGN KEY (NEXT_ID) REFERENCES MOVE (ID)
);


-- How the blade classes hit, in percent for each of the two damage types.
CREATE TABLE IF NOT EXISTS CLASS_FACTOR
(
    CLASS  INTEGER NOT NULL,
    CUT    INTEGER NOT NULL,
    IMPACT INTEGER NOT NULL,
    PRIMARY KEY (CLASS)
);


-- The shells of the Gunlances. ROW_ID / 3 is the row of WYVERN_FIRE, ROW_ID % 3 is Normal, Wide or Long.
CREATE TABLE IF NOT EXISTS SHELL
(
    ROW_ID INTEGER NOT NULL,
    POWER  INTEGER NOT NULL, -- the attack and the hide do not change it.
    FIRE   INTEGER NOT NULL,
    PRIMARY KEY (ROW_ID)
);


CREATE TABLE IF NOT EXISTS WYVERN_FIRE
(
    ROW_ID INTEGER NOT NULL,
    POWER  INTEGER NOT NULL,
    FIRE   INTEGER NOT NULL,
    PRIMARY KEY (ROW_ID)
);


CREATE TABLE IF NOT EXISTS WEAPON_SHELLS
(
    WEAPON_ID INTEGER NOT NULL,
    ROW_ID    INTEGER NOT NULL,
    PRIMARY KEY (WEAPON_ID),
    CONSTRAINT XFK_WEAPON_SHELLS_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID),
    CONSTRAINT XFK_WEAPON_SHELLS_ROW__SHELL FOREIGN KEY (ROW_ID) REFERENCES SHELL (ROW_ID)
);


-- The ammo of the bowguns that hurts a monster.
CREATE TABLE IF NOT EXISTS AMMO
(
    ID          INTEGER NOT NULL,
    NAME        TEXT    NOT NULL,
    POWER       INTEGER NOT NULL, -- percent of the attack for each hit.
    KIND        TEXT CHECK (KIND IN ('fire', 'water', 'thunder', 'dragon', 'ice', 'poison', 'paralysis', 'sleep')),
    VALUE       INTEGER NOT NULL,
    BY_ATTACK   INTEGER NOT NULL CHECK (BY_ATTACK IN (0, 1)), -- VALUE is percent of the attack.
    MOST_HITS   INTEGER NOT NULL,
    FLIGHT      TEXT    NOT NULL CHECK (FLIGHT IN ('ends', 'goes_through', 'bounces', 'bursts')), -- what happens to it when it hits, one that bursts swells every four frames instead.
    SPEED       REAL    NOT NULL, -- units in a frame, a monster is some hundred units long.
    SPEED_SPREAD REAL   NOT NULL, -- times a number from 0 to 1 by chance it is added to the speed.
    SLOWED      REAL    NOT NULL, -- the speed after a hit times this.
    RANGE_1     INTEGER NOT NULL, -- the last frame of each range, CODE_VALUE shot.distance.0 to 4 are the powers. It is gone after the last one.
    RANGE_2     INTEGER, -- NULL when the power never changes.
    RANGE_3     INTEGER,
    RANGE_4     INTEGER,
    RANGE_5     INTEGER,
    FALL        REAL    NOT NULL, -- in every frame this is added to the speed down, plus FALL_SPREAD times a number from 0 to 1.
    FALL_SPREAD REAL    NOT NULL,
    FALL_AFTER  INTEGER NOT NULL, -- the first frame it falls in.
    LIFT        REAL    NOT NULL, -- in every frame the speed along the ground times this times a number from 0 to 1 is added to the speed up.
    SWAY        REAL    NOT NULL, -- in some of the first frames this times a number from -0.5 to 0.5 is added to the speed to the side.
    CARRIED     INTEGER, -- NULL for as many as you like.
    RECOIL      INTEGER NOT NULL,
    RELOAD      INTEGER NOT NULL,
    BLAST_POWER INTEGER NOT NULL, -- of one explosion.
    BLAST_FIRE  INTEGER NOT NULL,
    BLASTS      INTEGER NOT NULL,
    BLAST_RADIUS REAL   NOT NULL,
    BLAST_STUN  INTEGER NOT NULL, -- of one explosion, before MONSTER_PART.STUN.
    PRIMARY KEY (ID)
);


CREATE TABLE IF NOT EXISTS WEAPON_AMMO
(
    WEAPON_ID  INTEGER NOT NULL,
    AMMO_ID    INTEGER NOT NULL,
    CLIP       INTEGER NOT NULL,
    FROM_SKILL INTEGER NOT NULL CHECK (FROM_SKILL IN (0, 1)), -- 1 when the bowgun loads it only with a skill that adds it.
    PRIMARY KEY (WEAPON_ID, AMMO_ID),
    CONSTRAINT XFK_WEAPON_AMMO_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID),
    CONSTRAINT XFK_WEAPON_AMMO_AMMO__AMMO FOREIGN KEY (AMMO_ID) REFERENCES AMMO (ID)
);


CREATE TABLE IF NOT EXISTS WEAPON_RAPID
(
    WEAPON_ID INTEGER NOT NULL,
    AMMO_ID   INTEGER NOT NULL,
    SHOTS     INTEGER NOT NULL,
    FACTOR    REAL    NOT NULL,
    PACE      INTEGER NOT NULL CHECK (PACE BETWEEN 0 AND 3), -- which moves rapid_* of class 5 it plays.
    PRIMARY KEY (WEAPON_ID, AMMO_ID),
    CONSTRAINT XFK_WEAPON_RAPID_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID),
    CONSTRAINT XFK_WEAPON_RAPID_AMMO__AMMO FOREIGN KEY (AMMO_ID) REFERENCES AMMO (ID)
);


-- The arrows of a shot, SHOT_KIND as in WEAPON_SHOTS.
CREATE TABLE IF NOT EXISTS ARROW
(
    SHOT_KIND INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL,
    POWER     INTEGER NOT NULL, -- percent of the attack for each hit.
    ANGLE     REAL    NOT NULL, -- degrees to the side.
    MOST_HITS INTEGER NOT NULL,
    FLIGHT    TEXT    NOT NULL CHECK (FLIGHT IN ('ends', 'goes_through')), -- as in AMMO, and so for the others.
    SPEED     REAL    NOT NULL, -- at full charge, CODE_VALUE bow.arrow_speed.0 to 3 are added.
    SPEED_SPREAD REAL NOT NULL, -- times CODE_VALUE bow.arrow_spread.0 to 3.
    SLOWED    REAL    NOT NULL,
    RANGE_1   INTEGER NOT NULL,
    RANGE_2   INTEGER NOT NULL,
    RANGE_3   INTEGER NOT NULL,
    RANGE_4   INTEGER NOT NULL,
    RANGE_5   INTEGER NOT NULL,
    FALL      REAL    NOT NULL, -- as in AMMO, CODE_VALUE bow.arrow_fall.0 to 3 are added.
    FALL_SPREAD REAL  NOT NULL, -- times CODE_VALUE bow.arrow_fall_spread.0 to 3.
    FALL_AFTER INTEGER NOT NULL,
    LIFT      REAL    NOT NULL, -- CODE_VALUE bow.arrow_lift.0 to 3 are added.
    SWAY      REAL    NOT NULL, -- times CODE_VALUE bow.arrow_sway.0 to 3.
    PRIMARY KEY (SHOT_KIND, POSITION)
);


CREATE TABLE IF NOT EXISTS ARROW_POISON
(
    SHOT_KIND INTEGER NOT NULL,
    VALUE     INTEGER NOT NULL, -- of one arrow, before the charge.
    PRIMARY KEY (SHOT_KIND)
);


CREATE TABLE IF NOT EXISTS WEAPON_COATING
(
    WEAPON_ID INTEGER NOT NULL,
    KIND      TEXT    NOT NULL CHECK (KIND IN ('power', 'poison', 'paralysis', 'sleep', 'close_range', 'paint')),
    IMPROVED  INTEGER NOT NULL CHECK (IMPROVED IN (0, 1)),
    PRIMARY KEY (WEAPON_ID, KIND),
    CONSTRAINT XFK_WEAPON_COATING_WEAPON__WEAPON FOREIGN KEY (WEAPON_ID) REFERENCES WEAPON (ID)
);


-- What a hunter has to finish before something is sold or given.
CREATE TABLE IF NOT EXISTS UNLOCK
(
    ID        INTEGER NOT NULL,
    ANY_QUEST INTEGER NOT NULL CHECK (ANY_QUEST IN (0, 1)), -- One of its quests is enough.
    PRIMARY KEY (ID)
);

CREATE TABLE IF NOT EXISTS UNLOCK_QUEST
(
    UNLOCK_ID INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL,
    QUEST_ID  INTEGER NOT NULL,
    PRIMARY KEY (UNLOCK_ID, POSITION),
    CONSTRAINT XFK_UNLOCK_QUEST_UNLOCK__UNLOCK FOREIGN KEY (UNLOCK_ID) REFERENCES UNLOCK (ID),
    CONSTRAINT XFK_UNLOCK_QUEST_QUEST__QUESTS FOREIGN KEY (QUEST_ID) REFERENCES QUESTS (ID)
);


CREATE TABLE IF NOT EXISTS SHOP_ITEM
(
    SHOP      TEXT    NOT NULL CHECK (SHOP IN ('village', 'guild', 'points')),
    POSITION  INTEGER NOT NULL,
    ITEM_ID   INTEGER NOT NULL,
    PRICE     INTEGER NOT NULL, -- Zenny, Pokke Points in points.
    UNLOCK_ID INTEGER,          -- Nothing for what is there from the start.
    PRIMARY KEY (SHOP, POSITION),
    CONSTRAINT XFK_SHOP_ITEM_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID),
    CONSTRAINT XFK_SHOP_ITEM_UNLOCK__UNLOCK FOREIGN KEY (UNLOCK_ID) REFERENCES UNLOCK (ID)
);

CREATE INDEX IF NOT EXISTS XIE_SHOP_ITEM_ITEM ON SHOP_ITEM (ITEM_ID);


-- The Peddling Granny has another offer after every quest, 1 to 4 equally often. With the downloaded extras 0 is one of them too.
CREATE TABLE IF NOT EXISTS TRAVELLER_ITEM
(
    OFFER    INTEGER NOT NULL CHECK (OFFER BETWEEN 0 AND 4),
    POSITION INTEGER NOT NULL,
    ITEM_ID  INTEGER NOT NULL,
    PRICE    INTEGER NOT NULL, -- Half of the usual one in 3 and 4.
    PRIMARY KEY (OFFER, POSITION),
    CONSTRAINT XFK_TRAVELLER_ITEM_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);


-- What the villagers give, after quests or for a deed.
CREATE TABLE IF NOT EXISTS GIFT
(
    POSITION    INTEGER NOT NULL,
    GIVER       TEXT    NOT NULL CHECK (GIVER IN ('chief', 'artisan', 'granny', 'trenya', 'nekoht', 'kitchen', 'comrade', 'manager')),
    ITEM_ID     INTEGER NOT NULL,
    AMOUNT      INTEGER NOT NULL,
    UNLOCK_ID   INTEGER,
    DEED        TEXT,    -- What the giver counts, see game::deed.
    DEED_NUMBER INTEGER, -- How many combinations, the monster, points, the cooks of ten meals, the level, how often or how much zenny.
    PRIMARY KEY (POSITION),
    CHECK ((UNLOCK_ID IS NULL) = (DEED IS NOT NULL) AND (DEED IS NULL) = (DEED_NUMBER IS NULL)),
    CONSTRAINT XFK_GIFT_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID),
    CONSTRAINT XFK_GIFT_UNLOCK__UNLOCK FOREIGN KEY (UNLOCK_ID) REFERENCES UNLOCK (ID)
);

CREATE INDEX IF NOT EXISTS XIE_GIFT_ITEM ON GIFT (ITEM_ID);


-- What the Pokke Farm gives. The last level that is reached counts.
CREATE TABLE IF NOT EXISTS FARM_ITEM
(
    PLACE     TEXT    NOT NULL CHECK (PLACE IN ('mine', 'bugs', 'net', 'field', 'field_red', 'field_green', 'field_yellow', 'cave')), -- The field by the seed.
    LEVEL     INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL,
    UNLOCK_ID INTEGER,
    ITEM_ID   INTEGER NOT NULL,
    AMOUNT    INTEGER NOT NULL,
    LEAST     REAL    NOT NULL, -- Percent, by the spot in the mine, the way the bugs are caught and whether it is the first thing in the cave.
    MOST      REAL    NOT NULL,
    PRIMARY KEY (PLACE, LEVEL, POSITION),
    CONSTRAINT XFK_FARM_ITEM_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID),
    CONSTRAINT XFK_FARM_ITEM_UNLOCK__UNLOCK FOREIGN KEY (UNLOCK_ID) REFERENCES UNLOCK (ID)
);

CREATE INDEX IF NOT EXISTS XIE_FARM_ITEM_ITEM ON FARM_ITEM (ITEM_ID);


-- Where the Felyne Trenya goes.
CREATE TABLE IF NOT EXISTS TRENYA_PLACE
(
    ID   INTEGER NOT NULL,
    NAME TEXT    NOT NULL,
    PRIMARY KEY (ID)
);

CREATE TABLE IF NOT EXISTS TRENYA_ITEM
(
    PLACE_ID INTEGER NOT NULL,
    COST     INTEGER NOT NULL, -- Pokke Points.
    ITEM_ID  INTEGER NOT NULL,
    AMOUNT   INTEGER NOT NULL,
    CHANCE   REAL    NOT NULL, -- Percent, for each of the things he brings.
    PRIMARY KEY (PLACE_ID, COST, ITEM_ID, AMOUNT),
    CONSTRAINT XFK_TRENYA_ITEM_PLACE__TRENYA_PLACE FOREIGN KEY (PLACE_ID) REFERENCES TRENYA_PLACE (ID),
    CONSTRAINT XFK_TRENYA_ITEM_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);

CREATE INDEX IF NOT EXISTS XIE_TRENYA_ITEM_ITEM ON TRENYA_ITEM (ITEM_ID);


-- The Veggie Elder of a map takes the first item of his list the hunter has.
CREATE TABLE IF NOT EXISTS VEGGIE_TRADE
(
    MAP_ID    INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL,
    GIVEN_ID  INTEGER NOT NULL,
    FIRST_ID  INTEGER NOT NULL,
    SECOND_ID INTEGER NOT NULL, -- One time in five, always with Felyne Negotiations.
    PRIMARY KEY (MAP_ID, POSITION),
    CONSTRAINT XFK_VEGGIE_TRADE_MAP__MAP FOREIGN KEY (MAP_ID) REFERENCES MAP (ID),
    CONSTRAINT XFK_VEGGIE_TRADE_GIVEN__ITEM FOREIGN KEY (GIVEN_ID) REFERENCES ITEM (ID),
    CONSTRAINT XFK_VEGGIE_TRADE_FIRST__ITEM FOREIGN KEY (FIRST_ID) REFERENCES ITEM (ID),
    CONSTRAINT XFK_VEGGIE_TRADE_SECOND__ITEM FOREIGN KEY (SECOND_ID) REFERENCES ITEM (ID)
);

-- The two places he may stand in, the game draws one of them.
CREATE TABLE IF NOT EXISTS VEGGIE_SPOT
(
    MAP_ID    INTEGER NOT NULL,
    POSITION  INTEGER NOT NULL,
    AREA      INTEGER NOT NULL,
    PICTURE_X REAL    NOT NULL, -- Where it is on the picture of the map.
    PICTURE_Y REAL    NOT NULL,
    PRIMARY KEY (MAP_ID, POSITION),
    CONSTRAINT XFK_VEGGIE_SPOT_AREA__MAP_AREA FOREIGN KEY (MAP_ID, AREA) REFERENCES MAP_AREA (MAP_ID, AREA)
);

-- What he gives to a hunter with nothing for him.
CREATE TABLE IF NOT EXISTS VEGGIE_GIFT
(
    POSITION INTEGER NOT NULL,
    ITEM_ID  INTEGER NOT NULL,
    CHANCE   INTEGER NOT NULL, -- Percent.
    PRIMARY KEY (POSITION),
    CONSTRAINT XFK_VEGGIE_GIFT_ITEM__ITEM FOREIGN KEY (ITEM_ID) REFERENCES ITEM (ID)
);


-- What the Felynes cook with.
CREATE TABLE IF NOT EXISTS INGREDIENT
(
    ID         INTEGER NOT NULL,
    NAME       TEXT    NOT NULL,
    KIND       TEXT    NOT NULL, -- meat, vegetable, fish, bran, fruit, milk or drink.
    COOKS      INTEGER NOT NULL, -- How many have to cook.
    COOK_LEVEL INTEGER NOT NULL, -- Of the first one.
    PRIMARY KEY (ID)
);

CREATE TABLE IF NOT EXISTS MEAL_PRICE
(
    COOKS INTEGER NOT NULL,
    PRICE INTEGER NOT NULL,
    PRIMARY KEY (COOKS)
);

-- What two kinds of food do, a pair that does nothing is not here.
CREATE TABLE IF NOT EXISTS MEAL
(
    COOKS       INTEGER NOT NULL,
    FIRST_KIND  TEXT    NOT NULL, -- As INGREDIENT.KIND, never after the second one.
    SECOND_KIND TEXT    NOT NULL,
    EFFECT      TEXT    NOT NULL, -- attack, defence, health, stamina or the element of a resistance.
    VALUE       INTEGER NOT NULL,
    PRIMARY KEY (COOKS, FIRST_KIND, SECOND_KIND, EFFECT)
);

-- What a Felyne of the kitchen can know.
CREATE TABLE IF NOT EXISTS FELYNE_SKILL
(
    ID          INTEGER NOT NULL,
    NAME        TEXT    NOT NULL,
    DESCRIPTION TEXT    NOT NULL, -- Empty where the guides of the game leave it out.
    PRIMARY KEY (ID)
);


-- Single numbers of the game's code the damage uses, <subject>.<field>.
CREATE TABLE IF NOT EXISTS CODE_VALUE
(
    NAME  TEXT NOT NULL,
    VALUE REAL NOT NULL,
    PRIMARY KEY (NAME)
);


-- The icons of the game the window draws, cut from the game's texture by setsmith-import. They come
-- from the player's own copy of the game and never go into the repository.
CREATE TABLE IF NOT EXISTS ICONS
(
    NAME   TEXT    NOT NULL,                       -- helmet to leggings, no_weapon, weapon_0 to weapon_10 by WEAPON.CLASS, decoration, item_<ITEM.ICON>, poison, sleep, paralysis, note, monster_<MONSTER.ICON>.
    SIZE   INTEGER NOT NULL CHECK (SIZE IN (16, 24, 36)), -- The game draws 24 by 24 and, below 21 pixels, 16 by 16, monsters 36 by 36. The three statuses and the note are 12 by 16 only.
    WIDTH  INTEGER NOT NULL,
    HEIGHT INTEGER NOT NULL,
    PIXELS BLOB    NOT NULL,                       -- RGBA, row after row, white and grey, the window gives the colour. The statuses and the monsters have their own.
    PRIMARY KEY (NAME, SIZE)
);


-- What unlocks a save of the game: the keys of the PSP save layer and the salt of the game, one row per
-- region, read from the EBOOT (japan) and FUComplete's PRELOAD.BIN (western). They come from the player's
-- own copy of the game and never go into the repository.
CREATE TABLE IF NOT EXISTS SAVE_KEYS
(
    REGION  TEXT NOT NULL CHECK (REGION IN ('japan', 'western')),
    PSP_KEY BLOB NOT NULL, -- 16 bytes.
    SALT    BLOB NOT NULL, -- 20 bytes.
    PRIMARY KEY (REGION)
);


-- The inner cipher of a save, one row, read from the EBOOT. Like SAVE_KEYS it never goes into the repository.
CREATE TABLE IF NOT EXISTS SAVE_CIPHER
(
    DECODE_TABLE      BLOB    NOT NULL, -- 256 bytes, a permutation.
    SEED_DEFAULT_LOW  INTEGER NOT NULL,
    SEED_DEFAULT_HIGH INTEGER NOT NULL,
    MULTIPLIER_LOW    INTEGER NOT NULL,
    MODULUS_LOW       INTEGER NOT NULL,
    MULTIPLIER_HIGH   INTEGER NOT NULL,
    MODULUS_HIGH      INTEGER NOT NULL
);
