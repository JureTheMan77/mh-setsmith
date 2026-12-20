#include "card_column.h"

#include "set_card.h"

card_column::card_column(QWidget* parent) : QWidget(parent) {
    setStyleSheet(set_card::style_sheet());
}

void card_column::refresh_colours() {
    setStyleSheet(set_card::style_sheet());
}
