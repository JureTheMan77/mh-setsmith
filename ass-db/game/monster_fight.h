//
// Five minutes with a monster: the code of the game moves it, a hunter that only runs after it stands in for the player.
//

#ifndef MHFU_ASS_DB_MONSTER_FIGHT_H
#define MHFU_ASS_DB_MONSTER_FIGHT_H

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "../allegrex/machine.h"
#include "monster_files.h"
#include "monster_quests.h"
#include "move_reader.h"

namespace game {
    // above the ground, in units of the game
    struct part_height {
        double low;
        double high;
    };

    struct monster_pose {
        int group; // of the action, 4 is a reaction to a hit
        int action;
        int state; // 2 in the air
        bool fighting; // it has noticed the hunter
        bool near; // the hunter can touch it without a step
        std::array<std::optional<part_height>, 7> parts;
    };

    struct fight_setup {
        int kind;
        monster_place place;
        std::uint32_t seed;
        bool hard = false; // the quest makes some monsters fight in another way, all of G rank do
    };

    // Frames in full before a pose is the one the game shows. Only Vespoid Queen is up to four units off then, the others are exact.
    constexpr int frames_to_settle = 15;

    // Every function throws runtime_error when the code of the game does what it should not.
    class monster_fight {
    public:
        monster_fight(const code_modules& modules, const monster_files& files, const fight_setup& setup);
        // the replaced functions know where it is
        monster_fight(const monster_fight&) = delete;
        monster_fight& operator=(const monster_fight&) = delete;

        // One frame, thirty of them are a second. In full it moves the skeleton too, which takes ten times as long and changes nothing else.
        void step();
        void step_in_full();
        // where the parts are, only after enough frames in full: the game blends every pose with the ones before
        [[nodiscard]] monster_pose pose();
        // the pose so many frames later, by the shortest way
        [[nodiscard]] monster_pose look_after(int frames);

        // the group and the number of the action, group * 256 + number
        [[nodiscard]] int get_action() const;

        [[nodiscard]] bool is_fighting() const;
        // whether it is in the area where the fight began, some leave after a few minutes and go on without the hunter
        [[nodiscard]] bool is_here() const;
        // whether the monster has asked so far in the fight if the quest is hard
        [[nodiscard]] bool minds_the_quest() const;

        // Empties the health of a part in the next frame. The monster only notices it on the ground and between reactions.
        void break_part(int part);
        [[nodiscard]] bool can_be_broken() const;
        [[nodiscard]] bool is_reacting() const;
        [[nodiscard]] int get_part_count() const;

    private:
        void replace_functions();
        void move_hunter();
        void run_frame(bool in_full);
        void set_skeleton(bool on);
        template <class T>
        [[nodiscard]] T field(std::uint32_t offset) const {
            return machine.read<T>(monster + offset);
        }

        allegrex::machine machine;
        std::vector<sphere_record> spheres;
        std::uint32_t monster = 0;
        std::uint32_t free_memory = 0;
        std::uint32_t random;
        std::uint16_t first_area;
        double hunter_x = 0;
        double hunter_z = 0;
        int in_action = 0; // frames since the action changed
        int since_gap = 0; // frames in full without one between them
        bool had_gap = false;
        bool struck = false;
        bool hard;
        bool asked_for_hard = false;
        bool skeleton_on = false; // its functions are replaced at first
    };
}

#endif //MHFU_ASS_DB_MONSTER_FIGHT_H
