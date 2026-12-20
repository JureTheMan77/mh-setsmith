#ifndef SETSMITH_BOWGUN_ATTACHMENT_BOXES_H
#define SETSMITH_BOWGUN_ATTACHMENT_BOXES_H

#include <utility>
#include <vector>

#include <QString>

#include "data_structures/bowgun_attachment.h"
#include "data_structures/weapon_class.h"

// the attachments a bowgun of this kind can take with their names, the first two exclude each other
[[nodiscard]] std::vector<std::pair<QString, data_structures::bowgun_attachment>> bowgun_attachment_boxes(data_structures::weapon_class kind);

#endif //SETSMITH_BOWGUN_ATTACHMENT_BOXES_H
