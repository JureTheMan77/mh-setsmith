-- version 13: whether the attacks of the monster take the hunter time
ALTER TABLE CHOSEN_MONSTER ADD COLUMN ATTACKS INTEGER NOT NULL DEFAULT 1 CHECK (ATTACKS IN (0, 1));
PRAGMA user_version = 13;
