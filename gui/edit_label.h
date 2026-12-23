//
// A text with a number the player can change: a click or Enter opens a box over it, Enter or a click beside the box keeps
// the number in it, Escape does not.
//

#ifndef SETSMITH_EDIT_LABEL_H
#define SETSMITH_EDIT_LABEL_H

#include <QLabel>
#include <QPointer>

class QSpinBox;

class edit_label : public QLabel {
    Q_OBJECT

private:
    QPointer<QSpinBox> box;

    void edit();
    // the box is closed and gives the focus to the label, unless something else already has it
    void finish(bool keep, bool by_key);

protected:
    // the box for the number of now, with its size
    [[nodiscard]] virtual QSpinBox* new_box(QWidget* parent) const = 0;
    // the text before the number, and the number as the text shows it
    [[nodiscard]] virtual QString before_number() const = 0;
    [[nodiscard]] virtual QString number() const = 0;
    // the number in the closed box, by_key after Enter; the last thing the label does, the change may delete it
    virtual void take(int typed, bool by_key) = 0;

    // for the constructors: the label is as wide as its box, which then covers no neighbour
    void keep_room_for_box();

    // the text, with a dotted line under the number
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    // the click is the label's, a card around it must not take it as its own
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    // while the box is open, of the whole program: not every widget takes the focus from the box when it is clicked
    bool eventFilter(QObject* watched, QEvent* event) override;

public:
    explicit edit_label(const QString& text, QWidget* parent = nullptr);
};

#endif //SETSMITH_EDIT_LABEL_H
