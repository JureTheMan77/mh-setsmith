//
// Created for the skill names the code has to know by name
//

#ifndef MHFU_SET_SEARCH_SKILL_NAMES_H
#define MHFU_SET_SEARCH_SKILL_NAMES_H
#include <string>

namespace data_structures {
    /**
     * SKILLS.NAME is a key, these skills change how a set is built or what it is worth
     * a rename in the database has to be followed here, which is why the constants sit together
     */
    namespace skill_names {
        // multiplies the skill points of the plate, invented by the generator because the game has no such skill
        const std::string TORSO_INC = "Torso Inc";
        // adds or subtracts flat defence during a quest, the amount is in the name of the reached threshold
        const std::string DEFENCE = "Defense";
        // add or subtract resistance, the amount is in the name of the reached threshold, All Resist to every element
        const std::string ALL_RESIST = "All Resist";
        const std::string FIRE_RES = "Fire Res";
        const std::string WATER_RES = "Water Res";
        const std::string THUNDER_RES = "ThunderRes";
        const std::string ICE_RES = "Ice Res";
        const std::string DRAGON_RES = "Dragon Res";
    }
} // data_structures

#endif //MHFU_SET_SEARCH_SKILL_NAMES_H
