//
// What an empty list shows in its middle: a grey icon of the game, a short title and one line.
//

#ifndef SETSMITH_EMPTY_STATE_H
#define SETSMITH_EMPTY_STATE_H

#include <functional>

#include <QColor>
#include <QPixmap>
#include <QWidget>

#include "recolourable.h"

class QLabel;
class QPushButton;

// draws an icon of the game in a colour, at a size and a device pixel ratio
using icon_drawer = std::function<QPixmap(const QColor& colour, int size, qreal ratio)>;

class empty_state : public QWidget, public recolourable {
    Q_OBJECT

private:
    icon_drawer draw_icon;
    QLabel* icon = nullptr;
    QLabel* title = nullptr;
    QLabel* line = nullptr;
    QPushButton* action = nullptr;

public:
    // the size of the icon
    static constexpr int ICON_SIZE = 48;

    explicit empty_state(QWidget* parent = nullptr);

    // an empty drawer, line or action is left out, the icon is drawn in the grey of the palette
    void show_state(icon_drawer new_draw_icon, const QString& title_text, const QString& line_text = {}, const QString& action_text = {});

    void refresh_colours() override;

Q_SIGNALS:
    void action_clicked();
};

#endif //SETSMITH_EMPTY_STATE_H
