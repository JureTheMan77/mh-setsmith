#include "weapon_title.h"

#include <QHBoxLayout>
#include <QLabel>

#include "card_parts.h"
#include "ratio_label.h"
#include "thing_look.h"

weapon_title::weapon_title(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, const int weapon_id, QWidget* parent) : QWidget(parent) {
    const thing_look look(game, icons, user_data::gear_ref(user_data::gear_kind::weapon, weapon_id));
    name = look.get_name();
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    auto* icon = new ratio_label([look](const qreal ratio) { return look.draw(card_parts::PIECE_ICON, ratio); }, card_parts::PIECE_ICON, this);
    icon->setObjectName("tip_weapon_icon");
    row->addWidget(icon);
    QLabel* text = card_parts::text_label(name, this);
    QFont bold = text->font();
    bold.setBold(true);
    text->setFont(bold);
    row->addWidget(text);
}
