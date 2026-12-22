-- version 7: the money of the hunter, read from the save with the owned list; no row while it is not known
CREATE TABLE OWNED_MONEY (ID INTEGER PRIMARY KEY CHECK (ID = 1), MONEY INTEGER NOT NULL);
PRAGMA user_version = 7;
