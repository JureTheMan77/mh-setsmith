#include "bowgun_attachment_boxes.h"

std::vector<std::pair<QString, data_structures::bowgun_attachment>> bowgun_attachment_boxes(const data_structures::weapon_class kind) {
    if (kind == data_structures::weapon_class::light_bowgun) {
        return {{"Silencer", data_structures::bowgun_attachment::silencer}, {"Long Barrel", data_structures::bowgun_attachment::long_barrel},
                {"Zoom Scope", data_structures::bowgun_attachment::zoom_scope}};
    }
    return {{"Shield", data_structures::bowgun_attachment::shield}, {"Power Barrel", data_structures::bowgun_attachment::power_barrel},
            {"Zoom Scope", data_structures::bowgun_attachment::zoom_scope}};
}
