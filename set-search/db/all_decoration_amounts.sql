-- materials of every decoration recipe with the item name and amount
select m.DECORATION_ID, m.VARIANT, m.ITEM_ID, i.NAME, m.AMOUNT
from DECORATION_MATERIALS m
         join ITEM i on i.ID = m.ITEM_ID
order by m.DECORATION_ID, m.VARIANT, m.ITEM_ID
