#include "material_item.h"

#include <functional>
#include <optional>
#include <utility>

#include <QHBoxLayout>
#include <QLabel>

#include "cost_text.h"
#include "game_icons.h"
#include "have_label.h"
#include "icons.h"
#include "ratio_label.h"
#include "shown_gear.h"

namespace {
    constexpr int ITEM_ICON = 16;
}

QWidget* material_item(const user_data::material_need& material, const std::shared_ptr<const user_data::loaded_game>& game, std::shared_ptr<const game_icons> icons,
                       const bool mark_covered, const std::optional<bool> is_key, count_changed on_count, QWidget* parent) {
    auto* item = new QWidget(parent);
    show_gear(item, material.get_item_id());
    auto* row = new QHBoxLayout(item);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(3);
    if (is_key.value_or(false)) {
        auto* mark = new ratio_label(&key_mark, ITEM_ICON, item);
        mark->setObjectName("key_mark");
        mark->setAccessibleName(qtTrId("cost.key-material"));
        mark->setFixedWidth(KEY_MARK_WIDTH);
        row->addWidget(mark);
    }
    else if (is_key) {
        // the names stay in line
        row->addSpacing(KEY_MARK_WIDTH + row->spacing());
    }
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
