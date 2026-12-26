//
// Which gear, material or damage a widget or a row of a view shows, for its tooltip
//

#ifndef SETSMITH_SHOWN_GEAR_H
#define SETSMITH_SHOWN_GEAR_H

#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include <QMetaType>
#include <QString>
#include <QVariant>

#include "search_session/damage_part.h"
#include "search_session/gear_ref.h"

class QWidget;

// a piece, weapon or decoration, or the item id of a material
using shown_thing = std::variant<user_data::gear_ref, int>;
Q_DECLARE_METATYPE(shown_thing)

// the role a view gives its shown_thing in
inline constexpr int GEAR_ROLE = Qt::UserRole + 100;

// the widget and its children show this
void show_gear(QWidget* widget, const shown_thing& thing);

// what show_gear said of this very widget
[[nodiscard]] std::optional<shown_thing> gear_shown_by(const QWidget* widget);

// nothing for a value that holds no shown_thing
[[nodiscard]] std::optional<shown_thing> gear_in(const QVariant& value);

// the damage of a weapon with what it is made of
class shown_damage {
private:
    std::vector<user_data::damage_part> parts;
    QString about; // what the number counts

public:
    shown_damage() = default; // for QVariant

    shown_damage(std::vector<user_data::damage_part> parts, QString about) : parts(std::move(parts)), about(std::move(about)) {
    }

    [[nodiscard]] const std::vector<user_data::damage_part>& get_parts() const {
        return parts;
    }

    [[nodiscard]] const QString& get_about() const {
        return about;
    }

    [[nodiscard]] bool operator==(const shown_damage&) const = default;
};
Q_DECLARE_METATYPE(shown_damage)

// the role a view gives its shown_damage in
inline constexpr int DAMAGE_ROLE = Qt::UserRole + 101;

void show_damage(QWidget* widget, const shown_damage& damage);
[[nodiscard]] std::optional<shown_damage> damage_shown_by(const QWidget* widget);
[[nodiscard]] std::optional<shown_damage> damage_in(const QVariant& value);

#endif //SETSMITH_SHOWN_GEAR_H
