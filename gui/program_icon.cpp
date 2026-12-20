//
// The program's icon from pictures built into the program, so it needs no files beside it.
//

#include "program_icon.h"

#include <span>

#include <QPixmap>

namespace {
    constexpr unsigned char icon_16[] = {
#embed "icons/setsmith-16.png"
    };
    constexpr unsigned char icon_24[] = {
#embed "icons/setsmith-24.png"
    };
    constexpr unsigned char icon_32[] = {
#embed "icons/setsmith-32.png"
    };
    constexpr unsigned char icon_48[] = {
#embed "icons/setsmith-48.png"
    };
    constexpr unsigned char icon_64[] = {
#embed "icons/setsmith-64.png"
    };
    constexpr unsigned char icon_128[] = {
#embed "icons/setsmith-128.png"
    };
    constexpr unsigned char icon_256[] = {
#embed "icons/setsmith-256.png"
    };
}

QIcon program_icon() {
    QIcon icon;
    for (const std::span<const unsigned char> png : {std::span<const unsigned char>(icon_16), std::span<const unsigned char>(icon_24),
                                                     std::span<const unsigned char>(icon_32), std::span<const unsigned char>(icon_48),
                                                     std::span<const unsigned char>(icon_64), std::span<const unsigned char>(icon_128),
                                                     std::span<const unsigned char>(icon_256)}) {
        QPixmap picture;
        // a picture that does not load stays null, and QIcon leaves a null pixmap out
        picture.loadFromData(png.data(), static_cast<uint>(png.size()), "PNG");
        icon.addPixmap(picture);
    }
    return icon;
}
