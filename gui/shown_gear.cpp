#include "shown_gear.h"

#include <QWidget>

namespace {
    constexpr const char* PROPERTY = "shown_gear";
}

void show_gear(QWidget* widget, const shown_thing& thing) {
    widget->setProperty(PROPERTY, QVariant::fromValue(thing));
}

std::optional<shown_thing> gear_shown_by(const QWidget* widget) {
    return gear_in(widget->property(PROPERTY));
}

std::optional<shown_thing> gear_in(const QVariant& value) {
    const auto* thing = get_if<shown_thing>(&value);
    return thing != nullptr ? std::optional(*thing) : std::nullopt;
}
