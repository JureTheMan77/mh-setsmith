-- materials of every weapon by the way it is made, with the item name
select m.WEAPON_ID, m.KIND, m.ITEM_ID, i.NAME, m.AMOUNT
from WEAPON_MATERIALS m
         join ITEM i on i.ID = m.ITEM_ID
order by m.WEAPON_ID, m.KIND, m.ITEM_ID
