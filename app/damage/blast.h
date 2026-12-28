//
// The explosions of one shot, the hide of the monster does not matter to their power.
//

#ifndef MHFU_APP_BLAST_H
#define MHFU_APP_BLAST_H

namespace user_data {
    class blast {
    private:
        //// these fields cannot be changed
        int power;
        int fire;
        int count;
        double radius;
        int stun;
        ////

    public:
        blast(const int power, const int fire, const int count, const double radius, const int stun = 0) : power(power), fire(fire), count(count), radius(radius), stun(stun) {
        }

        // of one of them
        [[nodiscard]] int get_power() const {
            return power;
        }

        [[nodiscard]] int get_fire() const {
            return fire;
        }

        // 0 for ammo that does not explode
        [[nodiscard]] int get_count() const {
            return count;
        }

        // of one of them before the part takes its share
        [[nodiscard]] int get_stun() const {
            return stun;
        }

        [[nodiscard]] double get_radius() const {
            return radius;
        }
    };
} // user_data

#endif //MHFU_APP_BLAST_H
