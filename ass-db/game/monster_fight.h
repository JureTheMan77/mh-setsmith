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
#include "area_ground.h"
#include "monster.h"
#include "monster_files.h"
#include "monster_quests.h"
#include "move_reader.h"

namespace game {
    // above the feet of the hunter, in units of the game
    struct part_height {
        double low;
        double high;
    };

    struct monster_pose {
        int group; // of the action, 4 is a reaction to a hit
        int action;
        int state; // 2 in the air, 4 in the water
        bool fighting; // it has noticed the hunter
        bool near; // the hunter can touch it without a step
        std::array<std::optional<part_height>, 7> parts;
    };

    struct fight_setup {
        int kind;
        monster_place place;
        std::uint32_t seed;
        bool hard = false; // the quest makes some monsters fight in another way, all of G rank do
        const area_ground* ground = nullptr; // flat, dry and soft without it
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

        // gives a whole threshold of it in the next frame, a monster in the air falls first
        void give_status(status which);
        // from the moment it lies until it goes on
        [[nodiscard]] bool is_in_status(status which) const;
        // whether raw damage counts more now, a sleeping monster is another matter
        [[nodiscard]] bool is_raised() const;

        // it gets angry as soon as it can and stays so for its usual time
        void enrage();
        [[nodiscard]] bool is_angry() const;

    private:
        void replace_functions();
        void lay_ground(const area_ground& ground);
        // puts the hunter on the dry land nearest to the monster
        [[nodiscard]] bool land_hunter();
        void run_after_monster();
        // A hunter that only runs straight does not get to every ledge the monster jumps down from or digs out on. One with no way for long enough went round.
        void go_round(double moved, double distance);
        // the hunter walks along the walls, they leave only shallow water open, and never into an abyss
        void keep_on_land(double old_x, double old_z);
        // whether the hunter could stand there, its height comes with it
        [[nodiscard]] bool stands_at(double x, double y, double z);
        void place_hunter();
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
        double hunter_y = 0;
        double hunter_z = 0;
        int in_action = 0; // frames since the action changed
        int since_gap = 0; // frames in full without one between them
        bool had_gap = false;
        bool struck = false;
        bool hard;
        bool asked_for_hard = false;
        bool real_ground = false;
        int no_way = 0; // for so many frames
        bool skeleton_on = false; // its functions are replaced at first
    };
}

#endif //MHFU_ASS_DB_MONSTER_FIGHT_H
