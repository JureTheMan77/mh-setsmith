-- version 8: the sex of the hunter beside the money, read from the same save; NULL while it is not known, 0 male, 1 female
ALTER TABLE OWNED_MONEY RENAME TO OWNED_HUNTER;
ALTER TABLE OWNED_HUNTER ADD COLUMN SEX INTEGER CHECK (SEX IN (0, 1));
PRAGMA user_version = 8;
