-- every upgrade step of every armor piece, with the name of the sphere
select u.ARMOR_PIECE_ID, u.LEVEL, u.PRICE, u.ITEM_ID, i.NAME, u.AMOUNT, u.EXTENDED
from ARMOR_UPGRADES u
         join ITEM i on i.ID = u.ITEM_ID
order by u.ARMOR_PIECE_ID, u.LEVEL
