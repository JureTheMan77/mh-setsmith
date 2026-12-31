//
// Who sells, trades or gives something outside of the quests.
//

#ifndef MHFU_APP_VENDOR_H
#define MHFU_APP_VENDOR_H

#include <array>
#include <string_view>

namespace user_data {
    // in the order of the list
    enum class vendor { village_shop, guild_shop, traveller, points, trenya, farm, kitchen, hire, gifts };

    inline constexpr std::array VENDORS{vendor::village_shop, vendor::guild_shop, vendor::traveller, vendor::points, vendor::trenya, vendor::farm, vendor::kitchen, vendor::hire, vendor::gifts};

    // as the search finds it
    [[nodiscard]] constexpr std::string_view vendor_name(const vendor seller) {
        switch (seller) {
            case vendor::village_shop: return "Village Shop";
            case vendor::guild_shop: return "Guild Shop";
            case vendor::traveller: return "Travelling Merchant";
            case vendor::points: return "Pokke Points";
            case vendor::trenya: return "Trenya";
            case vendor::farm: return "Pokke Farm";
            case vendor::kitchen: return "Kitchen";
            case vendor::hire: return "Felynes for Hire";
            case vendor::gifts: return "Villagers' Gifts";
        }
        return {};
    }
} // user_data

#endif //MHFU_APP_VENDOR_H
