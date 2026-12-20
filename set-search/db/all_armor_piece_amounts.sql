-- materials of every armor piece recipe, UPGRADE marks the ticket recipe, with the item name
select m.ARMOR_PIECE_ID, m.UPGRADE, m.VARIANT, m.ITEM_ID, i.NAME, m.AMOUNT
from ARMOR_PIECE_MATERIALS m
         join ITEM i on i.ID = m.ITEM_ID
order by m.ARMOR_PIECE_ID, m.UPGRADE, m.VARIANT, m.ITEM_ID
