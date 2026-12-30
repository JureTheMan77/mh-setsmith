#include "bowgun_attachment_boxes.h"

std::vector<std::pair<QString, data_structures::bowgun_attachment>> bowgun_attachment_boxes(const data_structures::weapon_class kind) {
    if (kind == data_structures::weapon_class::light_bowgun) {
        return {{qtTrId("attachment.silencer"), data_structures::bowgun_attachment::silencer},
                {qtTrId("attachment.long-barrel"), data_structures::bowgun_attachment::long_barrel},
                {qtTrId("attachment.zoom-scope"), data_structures::bowgun_attachment::zoom_scope}};
    }
    return {{qtTrId("attachment.shield"), data_structures::bowgun_attachment::shield},
            {qtTrId("attachment.power-barrel"), data_structures::bowgun_attachment::power_barrel},
            {qtTrId("attachment.zoom-scope"), data_structures::bowgun_attachment::zoom_scope}};
}
