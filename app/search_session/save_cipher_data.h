//
// What unlocks a save of the game, as setsmith-import read it from the player's copy of the game.
//

#ifndef MHFU_APP_SAVE_CIPHER_DATA_H
#define MHFU_APP_SAVE_CIPHER_DATA_H

#include <string>
#include <utility>

namespace user_data {
    class save_cipher_data {
    private:
        //// these fields cannot be changed
        std::string decode_table;
        int seed_default_low = 0;
        int seed_default_high = 0;
        int multiplier_low = 0;
        int modulus_low = 0;
        int multiplier_high = 0;
        int modulus_high = 0;
        std::string japan_key;
        std::string japan_salt;
        std::string western_key;
        std::string western_salt;
        ////

    public:
        save_cipher_data() = default;

        save_cipher_data(std::string decode_table, const int seed_default_low, const int seed_default_high, const int multiplier_low, const int modulus_low,
                         const int multiplier_high, const int modulus_high, std::string japan_key, std::string japan_salt, std::string western_key, std::string western_salt)
            : decode_table(std::move(decode_table)), seed_default_low(seed_default_low), seed_default_high(seed_default_high), multiplier_low(multiplier_low),
              modulus_low(modulus_low), multiplier_high(multiplier_high), modulus_high(modulus_high), japan_key(std::move(japan_key)), japan_salt(std::move(japan_salt)),
              western_key(std::move(western_key)), western_salt(std::move(western_salt)) {
        }

        [[nodiscard]] const std::string& get_decode_table() const {
            return decode_table;
        }

        [[nodiscard]] int get_seed_default_low() const {
            return seed_default_low;
        }

        [[nodiscard]] int get_seed_default_high() const {
            return seed_default_high;
        }

        [[nodiscard]] int get_multiplier_low() const {
            return multiplier_low;
        }

        [[nodiscard]] int get_modulus_low() const {
            return modulus_low;
        }

        [[nodiscard]] int get_multiplier_high() const {
            return multiplier_high;
        }

        [[nodiscard]] int get_modulus_high() const {
            return modulus_high;
        }

        [[nodiscard]] const std::string& get_japan_key() const {
            return japan_key;
        }

        [[nodiscard]] const std::string& get_japan_salt() const {
            return japan_salt;
        }

        [[nodiscard]] const std::string& get_western_key() const {
            return western_key;
        }

        [[nodiscard]] const std::string& get_western_salt() const {
            return western_salt;
        }
    };
} // user_data

#endif //MHFU_APP_SAVE_CIPHER_DATA_H
