-- version 12: whether the hunter goes near enough for Close Range Coating
ALTER TABLE CHOSEN_MONSTER ADD COLUMN CLOSE_COATING INTEGER NOT NULL DEFAULT 0 CHECK (CLOSE_COATING IN (0, 1));
PRAGMA user_version = 12;
