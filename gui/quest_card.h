//
// The card of a quest as the game shows it: three pages on parchment, side by side while there is room
//

#ifndef SETSMITH_QUEST_CARD_H
#define SETSMITH_QUEST_CARD_H

#include <array>
#include <vector>

#include <QColor>
#include <QImage>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QWidget>

#include "reference/reference_book.h"

class quest_card : public QWidget {
    Q_OBJECT

public:
    static constexpr int PAGES = 3;

private:
    // a text and where the game has it on its screen
    struct card_text {
        QPointF at;
        QString words;
        QColor colour;
        double line = 14; // from one line to the next
        bool centred = false; // the place is then the middle
    };

    QImage parchment;
    QImage zone_sign;
    std::vector<QImage> type_signs; // by turns
    std::array<std::vector<card_text>, PAGES> pages;
    QStringList lines;
    double zoom = 1; // of a pixel of the game
    int shown = 1;
    int first = 0;

    void write_heads(const user_data::quest_page& quest, bool cleared);
    // a name with its value beside it or below
    void write(int page, const QPointF& at, const QString& name, const QPointF& value_at, const std::string& value, double line = 14);
    void draw_page(QPainter& painter, int page) const;
    void draw_text(QPainter& painter, const card_text& text) const;
    [[nodiscard]] double natural_zoom() const;

public:
    quest_card(const user_data::reference_book& book, int quest, bool cleared, QWidget* parent);

    // as many pages as this width has room for
    void fit(int width);

    [[nodiscard]] int get_shown() const {
        return shown;
    }

    // the first page that is shown, from 0
    [[nodiscard]] int get_first() const {
        return first;
    }

    [[nodiscard]] bool can_turn(int by) const;

    void turn(int by);

    // what it says, page after page
    [[nodiscard]] const QStringList& text_lines() const {
        return lines;
    }

    // how much of its width every text keeps to fit on the card, 1 when it has room
    [[nodiscard]] double narrowest_text() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    // the next page, after the last one the first
    void mouseReleaseEvent(QMouseEvent* event) override;

Q_SIGNALS:
    void turned();
};

#endif //SETSMITH_QUEST_CARD_H
