#include "usual_hits.h"

#include <map>

namespace user_data {
    namespace {
        // found by flying every shot at every monster takes too long for a program that starts, a test holds them against the game
        // by AMMO.ID, from the commonest kind of bowgun
        const std::map<int, double> hits_of_ammo = {
            {2, 1.57},                          // Normal S Lv3
            {3, 2.23}, {4, 2.78}, {5, 3.29},    // Pierce S
            {6, 2.97}, {7, 3.88}, {8, 4.00},    // Pellet S
            {16, 2.50}, {17, 2.50}, {18, 2.50}, // Water S, Thunder S and Freeze S
            {19, 5.00},                         // Dragon S
        };

        // by ARROW.SHOT_KIND, at the third charge: Scatter from 5, Pierce from 10
        const std::map<int, double> shares_of_arrows = {
            {5, 0.997}, {6, 0.945}, {7, 0.922}, {8, 0.865}, {9, 0.877}, {10, 0.884}, {11, 0.783}, {12, 0.708}, {13, 0.777}, {14, 0.837},
        };

        double value_or_one(const std::map<int, double>& values, const int key) {
            const auto found = values.find(key);
            return found != values.end() ? found->second : 1;
        }
    }

    double usual_hits_of(const ammo& one) {
        return value_or_one(hits_of_ammo, one.get_id());
    }

    double usual_share_of_arrows(const int shot_kind) {
        return value_or_one(shares_of_arrows, shot_kind);
    }
} // user_data
