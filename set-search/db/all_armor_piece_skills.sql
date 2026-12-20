select aps.ARMOR_PIECE_ID, s.ID, aps.SKILL_POINTS
from ARMOR_PIECE_SKILLS aps
         join SKILLS s
              on aps.SKILL_ID = s.ID
order by aps.ARMOR_PIECE_ID, s.ID
