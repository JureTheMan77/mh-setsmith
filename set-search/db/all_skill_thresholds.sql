-- ascending by value within a skill, the search relies on it
select st.SKILL_ID, st.ID, st.NAME, st.VALUE
from SKILL_THRESHOLDS st
         join SKILLS s
              on st.SKILL_ID = s.ID
order by st.SKILL_ID, st.VALUE
