-- every weapon, the name is compared in C++ with fold_case
select ID, NAME, RANGED, PRICE, DECORATION_SLOTS, CLASS
from WEAPON
order by ID
