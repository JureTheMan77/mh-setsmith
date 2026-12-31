//
// Everybody who sells, trades or gives something outside of the quests.
//

#ifndef MHFU_ASS_DB_VENDORS_H
#define MHFU_ASS_DB_VENDORS_H

#include <string>
#include <vector>

#include "chance_list.h"
#include "farm_reader.h"
#include "gift_reader.h"
#include "kitchen_reader.h"
#include "shop_reader.h"
#include "trenya_reader.h"
#include "veggie_reader.h"

namespace game {
    struct vendors {
        std::vector<shop_item> shops;
        std::vector<offered_item> offers;
        std::vector<std::string> trenya_places; // by trenya_item::place
        std::vector<trenya_item> trenya;
        std::vector<farm_item> farm;
        std::vector<veggie_trade> veggie_trades;
        std::vector<veggie_spot> veggie_spots;
        chance_list veggie_gifts;
        std::vector<gift> gifts;
        kitchen cooks;
    };
}

#endif //MHFU_ASS_DB_VENDORS_H
