#include "shown_sheet.h"

#include <QVariant>
#include <QWidget>

namespace {
    constexpr const char* PROPERTY = "shown_sheet";
}

void show_sheet(QWidget* widget, const shown_sheet& sheet) {
    widget->setProperty(PROPERTY, QVariant::fromValue(sheet));
}

std::optional<shown_sheet> sheet_shown_by(const QWidget* widget) {
    const QVariant value = widget->property(PROPERTY);
    const auto* sheet = get_if<shown_sheet>(&value);
    return sheet != nullptr ? std::optional(*sheet) : std::nullopt;
}
