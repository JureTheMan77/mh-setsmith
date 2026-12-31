//
// The icon of a monster a quest wants slain and how many of them, for a row of a view
//

#ifndef SETSMITH_TARGET_MARK_H
#define SETSMITH_TARGET_MARK_H

#include <utility>
#include <vector>

#include <QIcon>
#include <QMetaType>
#include <QVariant>

class target_mark {
private:
    QIcon icon;
    int count;

public:
    target_mark(QIcon icon, const int count) : icon(std::move(icon)), count(count) {
    }

    [[nodiscard]] const QIcon& get_icon() const {
        return icon;
    }

    [[nodiscard]] int get_count() const {
        return count;
    }
};
Q_DECLARE_METATYPE(std::vector<target_mark>)

// empty for a value that holds none
[[nodiscard]] inline std::vector<target_mark> target_marks_in(const QVariant& value) {
    const auto* marks = get_if<std::vector<target_mark>>(&value);
    return marks != nullptr ? *marks : std::vector<target_mark>{};
}

#endif //SETSMITH_TARGET_MARK_H
