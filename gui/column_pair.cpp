#include "column_pair.h"

#include <algorithm>

namespace {
    constexpr int BETWEEN = 40;
}

column_pair::column_pair(QBoxLayout* to) : both(new QBoxLayout(QBoxLayout::LeftToRight)), left(new QVBoxLayout()), right(new QVBoxLayout()) {
    // otherwise they take the room between the columns
    left->setSpacing(0);
    right->setSpacing(0);
    both->addLayout(left);
    both->addLayout(right);
    both->addStretch(1);
    to->addLayout(both);
}

int column_pair::left_width() const {
    return left->sizeHint().width() - left->contentsMargins().right();
}

void column_pair::fit(const std::span<const column_pair> pairs, const int room) {
    int most_left = 0;
    int most_right = 0;
    for (const column_pair& one : pairs) {
        most_left = std::max(most_left, one.left_width());
        most_right = std::max(most_right, one.right->sizeHint().width());
    }
    const bool beside = most_left + BETWEEN + most_right <= room;
    for (const column_pair& one : pairs) {
        one.left->setContentsMargins(0, 0, beside ? most_left - one.left_width() : 0, 0);
        one.both->setDirection(beside ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
        one.both->setSpacing(beside ? BETWEEN : 0);
    }
}
