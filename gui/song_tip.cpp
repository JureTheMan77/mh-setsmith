#include "song_tip.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QStringList>
#include <QVBoxLayout>

#include "card_parts.h"
#include "notes_label.h"
#include "weapon_title.h"

using namespace Qt::Literals::StringLiterals;

song_tip::song_tip(const shown_songs& songs, const user_data::loaded_game* game, const std::shared_ptr<const game_icons>& icons, QWidget* parent) : tip_window(true, parent) {
    setObjectName("song_tip");
    QLabel* title = card_parts::text_label(qtTrId("damage.songs"), this);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    if (game != nullptr && songs.get_weapon()) {
        auto* weapon = new weapon_title(*game, icons, *songs.get_weapon(), this);
        head_row()->addWidget(weapon);
        rows()->addWidget(title);
        add_text_line(weapon->get_name());
    }
    else {
        head_row()->addWidget(title);
    }
    head_row()->addStretch(1);
    add_text_line(title->text());
    add_rule();
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(0, 1);
    for (const shown_song& song : songs.get_songs()) {
        const int row = grid->rowCount();
        grid->addWidget(card_parts::text_label(song.get_name(), this), row, 0);
        grid->addWidget(new notes_label(song.get_notes(), icons, this), row, 1, Qt::AlignLeft | Qt::AlignVCenter);
        QStringList notes;
        for (const QColor& note : song.get_notes()) {
            notes << note.name();
        }
        add_text_line(u"%1 | %2"_s.arg(song.get_name(), notes.join(' ')));
    }
    rows()->addLayout(grid);
}
