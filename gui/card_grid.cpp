#include "card_grid.h"

#include <algorithm>

#include <QGridLayout>

card_grid::card_grid(const int least_width, QWidget* parent) : QWidget(parent), grid(new QGridLayout(this)), least_width(least_width) {
    grid->setContentsMargins({});
    grid->setSpacing(GAP);
}

void card_grid::add(QWidget* card) {
    card->setParent(this);
    cards.push_back(card);
}

void card_grid::fit(const int width) {
    const int fitting = std::clamp((width + GAP) / (least_width + GAP), 1, std::max(1, static_cast<int>(cards.size())));
    if (fitting == columns) {
        return;
    }
    for (int column = 0; column < columns; column++) {
        grid->setColumnStretch(column, 0);
    }
    columns = fitting;
    for (int number = 0; number < static_cast<int>(cards.size()); number++) {
        grid->addWidget(cards[static_cast<std::size_t>(number)], number / columns, number % columns);
    }
    for (int column = 0; column < columns; column++) {
        grid->setColumnStretch(column, 1);
    }
}
