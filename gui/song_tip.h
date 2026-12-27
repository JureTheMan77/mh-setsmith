//
// The tooltip of the notes of a hunting horn, the songs it can play
//

#ifndef SETSMITH_SONG_TIP_H
#define SETSMITH_SONG_TIP_H

#include <memory>

#include "game_icons.h"
#include "shown_gear.h"
#include "tip_window.h"

class song_tip : public tip_window {
    Q_OBJECT

public:
    song_tip(const shown_songs& songs, const std::shared_ptr<const game_icons>& icons, QWidget* parent);
};

#endif //SETSMITH_SONG_TIP_H
