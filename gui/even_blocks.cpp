#include "even_blocks.h"

#include <algorithm>

#include "link_table.h"

namespace {
    constexpr int BETWEEN = 28;
    constexpr int BELOW = 18;
    constexpr int MOST_WIDTH = 380; // a name and its chance stay close to each other
}

even_blocks::even_blocks(QBoxLayout* to) : grid(new QGridLayout()) {
    grid->setHorizontalSpacing(BETWEEN);
    grid->setVerticalSpacing(BELOW);
    grid->setColumnStretch(MOST_COLUMNS, 1);
    to->addLayout(grid);
}

void even_blocks::add(link_table* block) {
    grid->addWidget(block, static_cast<int>(blocks.size()), 0, Qt::AlignTop);
    blocks.push_back(block);
}

void even_blocks::fit(const int room) {
    if (blocks.empty()) {
        return;
    }
    int widest = 0;
    for (const link_table* block : blocks) {
        widest = std::max(widest, block->sizeHint().width());
    }
    const int count = std::clamp((room + BETWEEN) / (widest + BETWEEN), 1, std::min(MOST_COLUMNS, static_cast<int>(blocks.size())));
    const int width = std::min((room - (count - 1) * BETWEEN) / count, std::max(widest, MOST_WIDTH));
    for (int place = 0; link_table* block : blocks) {
        block->setFixedWidth(width);
        // a widget that is in the layout already moves
        grid->addWidget(block, place / count, place % count, Qt::AlignTop);
        place++;
    }
}
