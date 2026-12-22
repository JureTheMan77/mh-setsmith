#include "material_item.h"

#include <functional>
#include <optional>
#include <utility>

#include <QHBoxLayout>
#include <QLabel>

#include "cost_text.h"
#include "game_icons.h"
#include "have_label.h"
#include "ratio_label.h"

namespace {
    constexpr int ITEM_ICON = 16;
}

QWidget* material_item(const user_data::material_need& material, const std::shared_ptr<const user_data::loaded_game>& game, std::shared_ptr<const game_icons> icons,
                       const bool mark_covered, count_changed on_count, QWidget* parent) {
    auto* item = new QWidget(parent);
    auto* row = new QHBoxLayout(item);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(3);
    if (const std::optional<std::pair<int, int>> look = game->item_look(material.get_item_id())) {
        const QColor colour = QColor::fromRgb(static_cast<QRgb>(look->second));
        row->addWidget(new ratio_label(std::bind_front(&game_icons::item, std::move(icons), look->first, colour, ITEM_ICON), ITEM_ICON, item));
    }
    QLabel* text = nullptr;
    if (on_count) {
        auto* have = new have_label(need_text(material, mark_covered), QString::fromStdString(material.get_name()) + " ", material.get_have(), material.get_need(), 0, item);
        QObject::connect(have, &have_label::have_changed, have, [on_count = std::move(on_count), name = material.get_name()](const int count) { on_count(name, count); });
        text = have;
    }
    else {
        text = new QLabel(need_text(material, mark_covered), item);
        text->setTextFormat(Qt::PlainText);
    }
    if (mark_covered && material.is_covered()) {
        text->setProperty("covered", true);
    }
    row->addWidget(text);
    return item;
}
