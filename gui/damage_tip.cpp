#include "damage_tip.h"

#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "damage/damage_parts.h"
#include "tinted_label.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::damage_source;

    QString name_of(const damage_source source) {
        switch (source) {
            case damage_source::attack: return "Attack";
            case damage_source::sharpness: return "Sharpness";
            case damage_source::critical_hits: return "Critical hits";
            case damage_source::element: return "Element";
            case damage_source::arrows: return "Arrows";
            case damage_source::shells: return "Shells";
            case damage_source::songs: return "Songs";
            case damage_source::ammo: return "Ammo";
            case damage_source::coatings: return "Coatings";
            case damage_source::poison: return "Poison";
        }
        return {};
    }
}

damage_tip::damage_tip(const std::vector<user_data::damage_part>& parts, const QString& about, QWidget* parent) : tip_window(true, parent) {
    setObjectName("damage_tip");
    const QString text = u"Damage %1"_s.arg(user_data::total_of(parts));
    QLabel* title = card_parts::text_label(text, this);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    head_row()->addWidget(title);
    head_row()->addStretch(1);
    add_text_line(text);
    rows()->addWidget(new tinted_label(about, muted_colour, this));
    add_text_line(about);
    add_rule();
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(1, 1);
    for (const user_data::damage_part& part : parts) {
        const int row = grid->rowCount();
        grid->addWidget(card_parts::text_label(name_of(part.get_source()), this), row, 0);
        // the first one is the start, the others change it
        const QString amount = &part == &parts.front() ? QString::number(part.get_amount()) : card_parts::signed_number(part.get_amount());
        QLabel* number = part.get_amount() < 0 ? new tinted_label(amount, bad_colour, this) : card_parts::text_label(amount, this);
        number->setObjectName("damage_amount");
        grid->addWidget(number, row, 1, Qt::AlignRight | Qt::AlignVCenter);
        add_text_line(u"%1 | %2"_s.arg(name_of(part.get_source()), amount));
    }
    rows()->addLayout(grid);
}
