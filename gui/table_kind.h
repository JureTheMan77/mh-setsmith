//
// The tables of the reference that can be sorted, those of one kind are sorted the same way
//

#ifndef SETSMITH_TABLE_KIND_H
#define SETSMITH_TABLE_KIND_H

#include <map>

#include "table_order.h"

enum class table_kind { gathering, changes, point, sought, veggie_trades, sources, vendor_sources, combined, uses, monster_quests, zone_quests, shop, offers, trenya };

using table_orders = std::map<table_kind, table_order>;

#endif //SETSMITH_TABLE_KIND_H
