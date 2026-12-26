//
// The tooltip that adds up the damage of a weapon
//

#ifndef SETSMITH_DAMAGE_TIP_H
#define SETSMITH_DAMAGE_TIP_H

#include <vector>

#include "search_session/damage_part.h"
#include "tip_window.h"

class damage_tip : public tip_window {
    Q_OBJECT

public:
    // about says what the number counts
    damage_tip(const std::vector<user_data::damage_part>& parts, const QString& about, QWidget* parent);
};

#endif //SETSMITH_DAMAGE_TIP_H
