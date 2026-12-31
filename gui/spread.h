//
// Moves things that cover each other apart
//

#ifndef SETSMITH_SPREAD_H
#define SETSMITH_SPREAD_H

#include <vector>

#include <QRectF>

// the rectangles as near to where they were as they can be without covering an earlier one or leaving the frame, the same for the same input
[[nodiscard]] std::vector<QRectF> spread(std::vector<QRectF> wanted, const QRectF& inside);

#endif //SETSMITH_SPREAD_H
