#include "money_label.h"

#include <cmath>

#include <QSpinBox>

#include "cost_text.h"
#include "save_game/hunter_block.h"

money_label::money_label(const double scale, QWidget* parent) : edit_label(QString(), parent) {
    setAccessibleName(qtTrId("hunter.money"));
    QFont scaled = font();
    scaled.setBold(true);
    if (scaled.pointSizeF() > 0) {
        scaled.setPointSizeF(scaled.pointSizeF() * scale);
    }
    else {
        scaled.setPixelSize(static_cast<int>(std::lround(scaled.pixelSize() * scale)));
    }
    setFont(scaled);
    set_money(std::nullopt);
    keep_room_for_box();
}

void money_label::set_money(const std::optional<int> new_money) {
    money = new_money;
    setText(money.has_value() ? money_text(static_cast<std::uint64_t>(*money)) : QStringLiteral("—"));
}

QSpinBox* money_label::new_box(QWidget* parent) const {
    auto* made = new QSpinBox(parent);
    made->setObjectName("money_box");
    made->setAccessibleName(qtTrId("hunter.money"));
    made->setFont(font());
    made->setRange(0, save_game::HIGHEST_MONEY);
    made->setGroupSeparatorShown(true);
    made->setSuffix("z");
    made->setValue(money.value_or(0));
    made->adjustSize();
    return made;
}

QString money_label::before_number() const {
    return {};
}

QString money_label::number() const {
    return text();
}

void money_label::take(const int typed, const bool by_key) {
    // a box over unknown money shows 0, only Enter makes that the money
    if (typed != money.value_or(by_key ? -1 : 0)) {
        Q_EMIT money_changed(typed);
    }
}
