#include "card_parts.h"


#include <functional>
#include <utility>

#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QLabel>
#include <QPainter>

#include "icons.h"
#include "ratio_label.h"

using namespace Qt::Literals::StringLiterals;

namespace card_parts {
    QString signed_number(const int value) {
        if (value > 0) {
            return u"+%1"_s.arg(value);
        }
        return value < 0 ? u"−%1"_s.arg(-value) : u"0"_s;
    }

    QLabel* text_label(const QString& text, QWidget* parent) {
        auto* label = new QLabel(text, parent);
        label->setTextFormat(Qt::PlainText);
        return label;
    }

    QLabel* muted_label(const QString& text, QWidget* parent) {
        QLabel* label = text_label(text, parent);
        label->setProperty("muted", true);
        return label;
    }

    QLabel* chip_label(const QString& text, const char* chip, QWidget* parent) {
        QLabel* label = text_label(text, parent);
        label->setProperty("chip", chip);
        return label;
    }

    QLabel* badge_label(const QString& text, const char* badge, QWidget* parent) {
        QLabel* label = text_label(text, parent);
        label->setProperty("badge", badge);
        QFont font = label->font();
        font.setPointSizeF(font.pointSizeF() * 0.9);
        label->setFont(font);
        return label;
    }

    QLabel* pixmap_label(std::function<QPixmap(qreal)> draw, const QString& tip, const int size, QWidget* parent) {
        auto* label = new ratio_label(std::move(draw), size, parent);
        label->setToolTip(tip);
        return label;
    }

    QLabel* owned_icon(std::function<QPixmap(qreal)> draw, const bool have, const QString& tip, QWidget* parent) {
        QLabel* label = pixmap_label(
            [draw = std::move(draw), have](const qreal ratio) {
                const QPixmap full = draw(ratio);
                if (have) {
                    return full;
                }
                QPixmap pale(full.size());
                pale.setDevicePixelRatio(full.devicePixelRatio());
                pale.fill(Qt::transparent);
                QPainter painter(&pale);
                painter.setOpacity(0.3);
                painter.drawPixmap(0, 0, full);
                return pale;
            },
            tip, PIECE_ICON, parent);
        label->setObjectName(have ? "have_icon" : "missing_icon");
        return label;
    }

    QLabel* icon_label(const QIcon& icon, const QString& tip, QWidget* parent) {
        return pixmap_label([icon](const qreal ratio) { return icon.pixmap(QSize(20, 20), ratio); }, tip, 20, parent);
    }

    QLabel* lock_on(QLabel* icon, const std::string& name) {
        const bool little = icon->width() < PIECE_ICON;
        QLabel* label = pixmap_label(std::bind_front(&lock_mark, little), QString(), 16, icon);
        label->setObjectName("lock_mark");
        label->setProperty("gear", QString::fromStdString(name));
        label->setFixedSize(little ? LITTLE_LOCK_WIDTH : LOCK_MARK_WIDTH, 16);
        label->move(icon->width() - label->width(), icon->height() - label->height());
        // the tooltip and the click stay with the icon
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
        label->hide();
        return label;
    }

    QIcon weapon_icon(const game_icons& icons, const data_structures::weapon_class kind, const QColor& colour) {
        QIcon out;
        for (const int ratio : {1, 2}) {
            out.addPixmap(icons.weapon(kind, colour, PIECE_ICON, ratio));
        }
        return out;
    }

    QIcon monster_icon(const game_icons& icons, const int icon) {
        QIcon out;
        for (const int ratio : {1, 2}) {
            out.addPixmap(icons.monster(icon, PIECE_ICON, ratio));
        }
        return out;
    }

    QString decos_text(const int count) {
        return count == 1 ? u"1 decoration"_s : u"%1 decorations"_s.arg(count);
    }

    QFrame* rule(QWidget* parent) {
        auto* line = new QFrame(parent);
        line->setObjectName("card_rule");
        line->setFixedHeight(1);
        return line;
    }

    QLabel* defence_label(const QString& text, const bool muted, QWidget* parent) {
        QLabel* defence = muted ? muted_label(text, parent) : text_label(text, parent);
        QFont big = defence->font();
        big.setPointSizeF(big.pointSizeF() * 1.8);
        big.setBold(true);
        defence->setFont(big);
        defence->setMinimumWidth(QFontMetrics(big).horizontalAdvance("8888"));
        return defence;
    }

    std::array<std::shared_ptr<const data_structures::armor_piece>, 5> pieces_of(const data_structures::armor_set& set) {
        return {set.get_helmet(), set.get_plate(), set.get_gauntlets(), set.get_waist(), set.get_leggings()};
    }

    std::shared_ptr<const game_icons> or_none(std::shared_ptr<const game_icons> icons) {
        return icons != nullptr ? std::move(icons) : game_icons::none();
    }
}
