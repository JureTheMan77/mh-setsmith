select ds.DECORATION_ID, s.ID, ds.SKILL_POINTS
from DECORATION_SKILLS ds
         join SKILLS s
              on ds.SKILL_ID = s.ID
order by ds.DECORATION_ID, s.ID
