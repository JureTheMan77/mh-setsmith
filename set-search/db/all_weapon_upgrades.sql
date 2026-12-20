-- which weapon upgrades into which
select FROM_ID, TO_ID
from WEAPON_UPGRADE
order by TO_ID, FROM_ID
