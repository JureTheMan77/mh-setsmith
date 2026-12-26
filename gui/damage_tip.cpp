#include "damage_tip.h"

#include <array>
#include <cstddef>
#include <cstdlib>

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "ratio_label.h"
#include "damage/weapon_damage.h"
#include "sharpness_drawing.h"
#include "tinted_label.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::damage_source;

    constexpr int CHIP = 10;
    constexpr std::array COLOUR_NAMES = {"red", "orange", "yellow", "green", "blue", "white", "purple"};

    QString name_of(const damage_source source) {
        switch (source) {
            case damage_source::attack: return "Attack";
            case damage_source::sharpness: return "Sharpness";
            case damage_source::critical_hits: return "Critical hits";
            case damage_source::element: return "Element";
            case damage_source::arrows: return "Arrows";
            case damage_source::critical_distance: return "Critical distance";
            case damage_source::normal_shot: return "Normal S Lv2";
            case damage_source::bowgun: return "Bowgun";
            case damage_source::shells: return "Shells";
            case damage_source::songs: return "Songs";
            case damage_source::ammo: return "Ammo";
            case damage_source::coatings: return "Coatings";
            case damage_source::poison: return "Poison";
        }
        return {};
    }

    // only an affinity above 0 changes with the colour
    QString affinity_text(const int lowest, const int highest) {
        return lowest != highest ? u"%1–%2%"_s.arg(lowest).arg(highest) : (lowest < 0 ? u"−%1%"_s : u"%1%"_s).arg(std::abs(lowest));
    }

    QString element_text(const std::vector<int>& facts) {
        QStringList swords;
        for (std::size_t at = 1; at < facts.size(); at++) {
            swords.append(QString::number(facts.at(at)));
        }
        const QString raw = swords.join(" and ") + " raw";
        return facts.at(0) == 1000 ? raw : u"%1% of %2"_s.arg(facts.at(0) / 10.0, 0, 'f', 1).arg(raw);
    }

    QString fact_of(const user_data::damage_part& part) {
        const std::vector<int>& facts = part.get_facts();
        switch (part.get_source()) {
            case damage_source::attack: return u"%1% of %2 raw"_s.arg(facts.at(0) / 10.0, 0, 'f', 1).arg(facts.at(1));
            case damage_source::critical_hits: return affinity_text(facts.at(0), facts.at(1));
            case damage_source::element: return element_text(facts);
            case damage_source::arrows: return u"charge %1, %2 raw"_s.arg(facts.at(0)).arg(facts.at(1));
            case damage_source::critical_distance: return u"×1.5"_s;
            case damage_source::normal_shot: return u"%1 raw"_s.arg(facts.at(0));
            case damage_source::bowgun: return u"×1.15"_s;
            case damage_source::shells:
            case damage_source::songs:
            case damage_source::ammo:
            case damage_source::coatings:
            case damage_source::poison:
            case damage_source::sharpness: break;
        }
        QStringList hits;
        for (std::size_t colour = 0; colour < facts.size(); colour++) {
            if (facts.at(colour) > 0) {
                hits.append(u"%1 %2"_s.arg(facts.at(colour)).arg(COLOUR_NAMES.at(colour)));
            }
        }
        return hits.join(", ");
    }

    QPixmap chip(const int colour, const qreal ratio) {
        QPixmap out(QSize(CHIP, CHIP) * ratio);
        out.setDevicePixelRatio(ratio);
        out.fill(Qt::transparent);
        QPainter painter(&out);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(0, 0, 0, 140), 1));
        painter.setBrush(sharpness_colour(colour));
        painter.drawRoundedRect(QRectF(0.5, 0.5, CHIP - 1, CHIP - 1), 2, 2);
        return out;
    }

    // the hits of every colour the blade passes, the best one first
    QWidget* colours_row(const std::vector<int>& hits, QWidget* parent) {
        auto* row = new QWidget(parent);
        auto* line = new QHBoxLayout(row);
        line->setContentsMargins(0, 0, 0, 0);
        line->setSpacing(4);
        for (int colour = static_cast<int>(hits.size()) - 1; colour >= 0; colour--) {
            if (const int count = hits.at(static_cast<std::size_t>(colour)); count > 0) {
                line->addWidget(new ratio_label([colour](const qreal ratio) { return chip(colour, ratio); }, CHIP, row));
                line->addWidget(new tinted_label(QString::number(count), muted_colour, row));
                line->addSpacing(4);
            }
        }
        line->addStretch(1);
        return row;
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
        const QString fact = fact_of(part);
        grid->addWidget(part.get_source() == damage_source::sharpness ? colours_row(part.get_facts(), this) : new tinted_label(fact, muted_colour, this), row, 1);
        // the first one is the start, the others change it
        const QString amount = &part == &parts.front() ? QString::number(part.get_amount()) : card_parts::signed_number(part.get_amount());
        QLabel* number = part.get_amount() < 0 ? new tinted_label(amount, bad_colour, this) : card_parts::text_label(amount, this);
        number->setObjectName("damage_amount");
        grid->addWidget(number, row, 2, Qt::AlignRight | Qt::AlignVCenter);
        add_text_line(u"%1 | %2 | %3"_s.arg(name_of(part.get_source()), fact, amount));
    }
    rows()->addLayout(grid);
}
