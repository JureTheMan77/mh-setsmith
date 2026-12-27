#include "named_item.h"

#include <QHBoxLayout>
#include <QLabel>

#include "card_parts.h"
#include "game_icons.h"
#include "thing_look.h"

namespace {
    constexpr int ICON = 16;
}

named_item::named_item(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, const std::string& item, QLabel* label, QWidget* parent) : QWidget(parent) {
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(5);
    if (const std::optional<int> id = game.find_item(item)) {
        const thing_look look(game, icons, *id);
        QLabel* icon = card_parts::pixmap_label([look](const qreal ratio) { return look.draw(ICON, ratio); }, QString(), ICON, this);
        icon->setObjectName("named_item_icon");
        icon->setProperty("item", look.get_name());
        row->addWidget(icon);
    }
    row->addWidget(label);
}
