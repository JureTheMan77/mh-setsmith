//
// Which gear or material a widget or a row of a view shows, for the tip of the key materials
//

#ifndef SETSMITH_SHOWN_GEAR_H
#define SETSMITH_SHOWN_GEAR_H

#include <optional>
#include <variant>

#include <QMetaType>
#include <QVariant>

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

#endif //SETSMITH_SHOWN_GEAR_H
