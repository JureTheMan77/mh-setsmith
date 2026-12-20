//
// what the smithy can attach to a bowgun, silencer and long barrel on a light one, shield and power barrel on a heavy one
//

#ifndef MHFU_SET_SEARCH_BOWGUN_ATTACHMENT_H
#define MHFU_SET_SEARCH_BOWGUN_ATTACHMENT_H

namespace data_structures {
    enum class bowgun_attachment {
        silencer,
        long_barrel,
        power_barrel,
        shield,
        zoom_scope // without it the bowgun has the fixed scope
    };
} // data_structures

#endif //MHFU_SET_SEARCH_BOWGUN_ATTACHMENT_H
