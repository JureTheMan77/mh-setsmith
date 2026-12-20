#include "material_item.h"

#include <functional>
#include <optional>
#include <utility>

#include <QHBoxLayout>
#include <QLabel>

#include "cost_text.h"
#include "game_icons.h"
#include "ratio_label.h"

namespace {
    constexpr int ITEM_ICON = 16;
}

QWidget* material_item(const user_data::material_need& material, const std::shared_ptr<const user_data::loaded_game>& game, std::shared_ptr<const game_icons> icons,
                       const bool mark_covered, QWidget* parent) {
    auto* item = new QWidget(parent);
    auto* row = new QHBoxLayout(item);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(3);
    if (const std::optional<std::pair<int, int>> look = game->item_look(material.get_item_id())) {
        const QColor colour = QColor::fromRgb(static_cast<QRgb>(look->second));
        row->addWidget(new ratio_label(std::bind_front(&game_icons::item, std::move(icons), look->first, colour, ITEM_ICON), ITEM_ICON, item));
    }
    auto* text = new QLabel(need_text(material, mark_covered), item);
    text->setTextFormat(Qt::PlainText);
    if (mark_covered && material.is_covered()) {
        text->setProperty("covered", true);
    }
    row->addWidget(text);
    return item;
}
