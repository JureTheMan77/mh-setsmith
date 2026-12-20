-- pieces from the training quests: no recipe and a price of 0
select distinct NAME
from ARMOR_PIECES p
where PRICE = 0
  and not exists (select 1 from ARMOR_PIECE_MATERIALS m where m.ARMOR_PIECE_ID = p.ID)
order by NAME
