//
// The labels, icons and lines the set cards are drawn from
//

#ifndef SETSMITH_CARD_PARTS_H
#define SETSMITH_CARD_PARTS_H

#include <array>
#include <functional>
#include <memory>
#include <string>

#include <QIcon>
#include <QPixmap>
#include <QString>

#include "data_structures/armor_piece.h"
#include "data_structures/armor_set.h"
#include "game_icons.h"

class QFrame;
class QLabel;
class QWidget;

namespace card_parts {
    // the game draws its icons 24 pixels big, and 16 below 21
    constexpr int PIECE_ICON = 24;
    constexpr int JEWEL_ICON = 16;

    const std::array<data_structures::armor_piece_type, 5> PIECE_TYPES = {data_structures::armor_piece_type::HELMET, data_structures::armor_piece_type::PLATE,
                                                                          data_structures::armor_piece_type::GAUNTLETS, data_structures::armor_piece_type::WAIST,
                                                                          data_structures::armor_piece_type::LEGGINGS};

    [[nodiscard]] QString signed_number(int value);

    [[nodiscard]] QLabel* text_label(const QString& text, QWidget* parent);

    [[nodiscard]] QLabel* muted_label(const QString& text, QWidget* parent);

    // chip is wanted (grey, also for a plain skill), extra (green) or penalty (red)
    [[nodiscard]] QLabel* chip_label(const QString& text, const char* chip, QWidget* parent);

    // badge is warn or bad
    [[nodiscard]] QLabel* badge_label(const QString& text, const char* badge, QWidget* parent);

    [[nodiscard]] QLabel* pixmap_label(std::function<QPixmap(qreal)> draw, const QString& tip, int size, QWidget* parent);

    // a piece or weapon the hunter does not have yet is drawn pale
    [[nodiscard]] QLabel* owned_icon(std::function<QPixmap(qreal)> draw, bool have, const QString& tip, QWidget* parent);

    [[nodiscard]] QLabel* icon_label(const QIcon& icon, const QString& tip, QWidget* parent);

    // the lock in the corner of the icon of what the hunter cannot get yet, hidden at first
    [[nodiscard]] QLabel* lock_on(QLabel* icon, const std::string& name);

    [[nodiscard]] QIcon weapon_icon(const game_icons& icons, data_structures::weapon_class kind, const QColor& colour);
    [[nodiscard]] QIcon monster_icon(const game_icons& icons, int icon);

    [[nodiscard]] QString decos_text(int count);

    [[nodiscard]] QFrame* rule(QWidget* parent);

    // the big defence at the start of a header, muted for a set without one
    [[nodiscard]] QLabel* defence_label(const QString& text, bool muted, QWidget* parent);

    [[nodiscard]] std::array<std::shared_ptr<const data_structures::armor_piece>, 5> pieces_of(const data_structures::armor_set& set);

    // no icons draw as the empty set, the card and its parts never meet null
    [[nodiscard]] std::shared_ptr<const game_icons> or_none(std::shared_ptr<const game_icons> icons);
}

#endif //SETSMITH_CARD_PARTS_H
