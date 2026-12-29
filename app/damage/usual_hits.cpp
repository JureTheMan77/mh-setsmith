#include "usual_hits.h"

#include <map>

namespace user_data {
    namespace {
        // found by flying every shot at every monster takes too long for a program that starts, a test holds them against the game
        // by AMMO.ID
        const std::map<int, double> hits_of_ammo = {
            {2, 1.57},                          // Normal S Lv3
            {3, 2.23}, {4, 2.78}, {5, 3.17},    // Pierce S
            {6, 2.97}, {7, 3.63}, {8, 4.00},    // Pellet S
            {16, 2.47}, {17, 2.47}, {18, 2.47}, // Water S, Thunder S and Freeze S
            {19, 5.00},                         // Dragon S
        };

        // by ARROW.SHOT_KIND: Scatter from 5, Pierce from 10
        const std::map<int, double> shares_of_arrows = {
            {6, 0.941}, {7, 0.902}, {8, 0.859}, {9, 0.857}, {10, 0.813}, {11, 0.752}, {12, 0.689}, {13, 0.758}, {14, 0.794},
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
