//
// Two columns of the reference that stand beside each other while there is room and below each other otherwise
//

#ifndef SETSMITH_COLUMN_PAIR_H
#define SETSMITH_COLUMN_PAIR_H

#include <span>

#include <QVBoxLayout>

class column_pair {
private:
    QBoxLayout* both;
    QVBoxLayout* left;
    QVBoxLayout* right;

    [[nodiscard]] int left_width() const;

public:
    // at the end of the layout, which owns it
    explicit column_pair(QBoxLayout* to);

    [[nodiscard]] QVBoxLayout* get_left() const {
        return left;
    }

    [[nodiscard]] QVBoxLayout* get_right() const {
        return right;
    }

    // all of them the same way, their right columns in one line
    static void fit(std::span<const column_pair> pairs, int room);
};

#endif //SETSMITH_COLUMN_PAIR_H
