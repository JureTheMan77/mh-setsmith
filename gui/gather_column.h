//
// What one rank or quest gives to gather, a column of the table
//

#ifndef SETSMITH_GATHER_COLUMN_H
#define SETSMITH_GATHER_COLUMN_H

#include <vector>

#include <QString>

#include "reference/gather_share.h"

struct gather_column {
    QString name; // empty when it is the only one and the heading tells
    std::vector<user_data::gather_share> shares;
};

#endif //SETSMITH_GATHER_COLUMN_H
