//
// The tooltip that adds up the damage of a weapon
//

#ifndef SETSMITH_DAMAGE_TIP_H
#define SETSMITH_DAMAGE_TIP_H

#include "shown_gear.h"
#include "tip_window.h"

class damage_tip : public tip_window {
    Q_OBJECT

public:
    damage_tip(const shown_damage& damage, QWidget* parent);
};

#endif //SETSMITH_DAMAGE_TIP_H
