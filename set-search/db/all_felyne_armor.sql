-- armor the Felyne sells, by the sex of the list and the stage
select ARMOR_PIECE_ID, FEMALE, STAGE
from FELYNE_ARMOR
order by ARMOR_PIECE_ID, FEMALE, STAGE
