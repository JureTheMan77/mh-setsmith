#ifndef SETSMITH_CARD_COLUMN_H
#define SETSMITH_CARD_COLUMN_H

#include <QWidget>

#include "recolourable.h"

// the column a page lays its cards in, it holds the one style sheet of the cards
class card_column : public QWidget, public recolourable {
    Q_OBJECT

public:
    explicit card_column(QWidget* parent = nullptr);

    void refresh_colours() override;
};

#endif //SETSMITH_CARD_COLUMN_H
