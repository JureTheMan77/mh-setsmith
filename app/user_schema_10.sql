-- version 10: the monster the damage of a weapon is for, no row for no monster
CREATE TABLE CHOSEN_MONSTER (ID INTEGER PRIMARY KEY CHECK (ID = 1), NAME TEXT NOT NULL);
PRAGMA user_version = 10;
