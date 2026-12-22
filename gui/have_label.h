//
// How many of an item the hunter has, in the text of a card: a click or Enter opens a box for another count over it.
//

#ifndef SETSMITH_HAVE_LABEL_H
#define SETSMITH_HAVE_LABEL_H

#include <QLabel>
#include <QPointer>

class QSpinBox;

class have_label : public QLabel {
    Q_OBJECT

private:
    QString prefix;
    int have;
    int need;
    int lowest;
    QPointer<QSpinBox> box;

    [[nodiscard]] QSpinBox* new_box(QWidget* parent) const;
    void edit();
    // closes the box, with keep the count in it is the new one
    void finish(bool keep);

protected:
    // the text, with a dotted line under the count
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    // the click is the label's, a card around it must not take it as its own
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

public:
    // the box shows the prefix, the count and /need as the text does, the count cannot go below lowest
    have_label(const QString& text, QString prefix, int have, int need, int lowest, QWidget* parent = nullptr);

    // the width of the box, for a layout that keeps room for it
    [[nodiscard]] int box_width();

Q_SIGNALS:
    // the last thing the label does, the card may delete it
    void have_changed(int have);
};

#endif //SETSMITH_HAVE_LABEL_H
