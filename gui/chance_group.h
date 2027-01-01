//
// The things one way gives, each with its chance: a carve, a reward, a place of the farm
//

#ifndef SETSMITH_CHANCE_GROUP_H
#define SETSMITH_CHANCE_GROUP_H

#include <vector>

#include <QString>

#include "table_cell.h"

struct chance_line {
    table_cell thing;
    int amount = 1;
    QString chance;
    double least = 0;
    double most = 0; // the same as the least without a range
};

struct chance_group {
    QString name;
    std::vector<chance_line> lines;
};

#endif //SETSMITH_CHANCE_GROUP_H
