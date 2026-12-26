#include "shown_gear.h"

#include <QWidget>

namespace {
    constexpr const char* PROPERTY = "shown_gear";
    constexpr const char* DAMAGE_PROPERTY = "shown_damage";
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

void show_damage(QWidget* widget, const shown_damage& damage) {
    widget->setProperty(DAMAGE_PROPERTY, QVariant::fromValue(damage));
}

std::optional<shown_damage> damage_shown_by(const QWidget* widget) {
    return damage_in(widget->property(DAMAGE_PROPERTY));
}

std::optional<shown_damage> damage_in(const QVariant& value) {
    const auto* damage = get_if<shown_damage>(&value);
    return damage != nullptr ? std::optional(*damage) : std::nullopt;
}
