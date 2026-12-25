-- the weapons the smithy draws for a stone
select d.WEAPON_ID, d.ITEM_ID, i.NAME, d.AMOUNT, d.CHANCE
from WEAPON_DRAWS d
join ITEM i on i.ID = d.ITEM_ID
order by d.WEAPON_ID
