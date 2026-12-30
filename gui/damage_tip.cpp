#include "damage_tip.h"

#include <optional>

#include <QGridLayout>
#include <QLabel>
#include <QStringList>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "damage/damage_parts.h"
#include "named_item.h"
#include "ratio_label.h"
#include "search_session/weapon_words.h"
#include "thing_look.h"
#include "tinted_label.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::damage_source;

    constexpr int WIDEST = 380;

    QString name_of(const damage_source source) {
        switch (source) {
            case damage_source::attack: return qtTrId("stat.attack");
            case damage_source::sharpness: return qtTrId("stat.sharpness");
            case damage_source::critical_hits: return qtTrId("damage.critical-hits");
            case damage_source::element: return qtTrId("stat.element");
            case damage_source::arrows: return qtTrId("damage.arrows");
            case damage_source::shells: return qtTrId("damage.shells");
            case damage_source::songs: return qtTrId("damage.songs");
            case damage_source::ammo: return qtTrId("damage.ammo");
            case damage_source::coatings: return qtTrId("stat.coatings");
            case damage_source::poison: return qtTrId("damage.poison");
            case damage_source::sleep: return qtTrId("damage.sleeping-monster");
        }
        return {};
    }

    QString name_of(const user_data::damage_part& part) {
        return part.get_name().empty() ? name_of(part.get_source()) : QString::fromStdString(part.get_name());
    }

    // what is shot, empty for the rest
    std::string item_of(const user_data::damage_part& part) {
        const std::optional<user_data::coating_kind> coating = user_data::coating_of(part.get_name());
        return coating ? user_data::coating_item(*coating) : part.get_name();
    }
}

damage_tip::damage_tip(const shown_damage& damage, const user_data::loaded_game* game, const std::shared_ptr<const game_icons>& icons, QWidget* parent) : tip_window(true, parent) {
    const std::vector<user_data::damage_part>& parts = damage.get_parts();
    setObjectName("damage_tip");
    const QString text = qtTrId("stat.simulated-dpm") + " " + QString::number(user_data::total_of(parts));
    QLabel* number = card_parts::text_label(text, this);
    QFont bold = number->font();
    bold.setBold(true);
    number->setFont(bold);
    if (game != nullptr && damage.get_weapon()) {
        const thing_look look(*game, icons, user_data::gear_ref(user_data::gear_kind::weapon, *damage.get_weapon()));
        auto* icon = new ratio_label([look](const qreal ratio) { return look.draw(card_parts::PIECE_ICON, ratio); }, card_parts::PIECE_ICON, this);
        icon->setObjectName("tip_weapon_icon");
        head_row()->addWidget(icon);
        QLabel* name = card_parts::text_label(look.get_name(), this);
        name->setFont(bold);
        head_row()->addWidget(name);
        rows()->addWidget(number);
        add_text_line(look.get_name());
    }
    else {
        head_row()->addWidget(number);
    }
    head_row()->addStretch(1);
    add_text_line(text);
    rows()->addWidget(new tinted_label(damage.get_about(), muted_colour, this));
    add_text_line(damage.get_about());
    if (!damage.get_part().isEmpty()) {
        rows()->addWidget(new tinted_label(damage.get_part(), muted_colour, this));
        add_text_line(damage.get_part());
    }
    if (!damage.get_chain().isEmpty()) {
        QLabel* chain = card_parts::text_label(damage.get_chain(), this);
        if (chain->sizeHint().width() > WIDEST) {
            chain->setWordWrap(true);
            chain->setFixedWidth(WIDEST);
        }
        rows()->addWidget(chain);
        add_text_line(damage.get_chain());
    }
    add_rule();
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(1, 1);
    for (const user_data::damage_part& part : parts) {
        const int row = grid->rowCount();
        QLabel* name = card_parts::text_label(name_of(part), this);
        const std::string item = item_of(part);
        grid->addWidget(game != nullptr && !item.empty() ? static_cast<QWidget*>(new named_item(*game, icons, item, name, this)) : name, row, 0);
        QStringList line(name_of(part));
        if (part.get_count() > 0) {
            line << u"×%1"_s.arg(part.get_count());
            grid->addWidget(new tinted_label(line.back(), muted_colour, this), row, 1, Qt::AlignRight | Qt::AlignVCenter);
        }
        // shot only for its status when there is none
        if (part.get_amount() != 0) {
            // the first one and every ammo are the start, the others change it
            const QString amount = &part == &parts.front() || part.get_source() == damage_source::ammo ? QString::number(part.get_amount()) : card_parts::signed_number(part.get_amount());
            QLabel* number = part.get_amount() < 0 ? new tinted_label(amount, bad_colour, this) : card_parts::text_label(amount, this);
            number->setObjectName("damage_amount");
            grid->addWidget(number, row, 2, Qt::AlignRight | Qt::AlignVCenter);
            line << amount;
        }
        add_text_line(line.join(u" | "_s));
    }
    rows()->addLayout(grid);
    if (!damage.get_notes().isEmpty()) {
        add_rule();
    }
    for (const QString& note : damage.get_notes()) {
        rows()->addWidget(new tinted_label(note, muted_colour, this));
        add_text_line(note);
    }
}
