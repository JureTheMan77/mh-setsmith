//
// A column of a table that orders its rows
//

#ifndef SETSMITH_SORT_KEY_H
#define SETSMITH_SORT_KEY_H

#include <QString>

struct sort_key {
    QString column; // its head, the same table has other columns in another rank
    bool descending = false;

    bool operator==(const sort_key&) const = default;
};

#endif //SETSMITH_SORT_KEY_H
