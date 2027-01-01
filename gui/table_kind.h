//
// The tables of the reference that can be sorted, those of one kind are sorted the same way
//

#ifndef SETSMITH_TABLE_KIND_H
#define SETSMITH_TABLE_KIND_H

#include <map>

#include "table_order.h"

enum class table_kind { gathering, changes, point, sought, sought_trades, veggie_trades, veggie_gifts, sources, vendor_sources, draws, made, combined, uses, gains, parts, monster_quests, zone_quests, rewards, supplies, shop, offers, trenya, farm };

using table_orders = std::map<table_kind, table_order>;

#endif //SETSMITH_TABLE_KIND_H
