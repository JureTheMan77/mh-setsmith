-- every armor piece with what decides who may wear it, the search picks the candidates in C++
select ID,
       TYPE,
       NAME,
       DEFENCE,
       FIRE_RESISTANCE,
       THUNDER_RESISTANCE,
       DRAGON_RESISTANCE,
       WATER_RESISTANCE,
       ICE_RESISTANCE,
       DECORATION_SLOTS,
       MALE_EQUIP,
       FEMALE_EQUIP,
       BLADEMASTER,
       GUNNER,
       RARITY
from ARMOR_PIECES
order by ID
