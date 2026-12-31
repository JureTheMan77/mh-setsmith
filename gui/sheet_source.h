//
// A widget that draws several things itself and tells the tooltip which one is where
//

#ifndef SETSMITH_SHEET_SOURCE_H
#define SETSMITH_SHEET_SOURCE_H

#include <optional>
#include <utility>

#include <QPoint>
#include <QRect>

#include "shown_sheet.h"

class sheet_source {
public:
    sheet_source() = default;
    sheet_source(const sheet_source&) = delete;
    sheet_source& operator=(const sheet_source&) = delete;
    virtual ~sheet_source() = default;

    // with the place it is for, nothing where the widget has nothing to tell
    [[nodiscard]] virtual std::optional<std::pair<shown_sheet, QRect>> sheet_at(const QPoint& at) const = 0;
};

#endif //SETSMITH_SHEET_SOURCE_H
