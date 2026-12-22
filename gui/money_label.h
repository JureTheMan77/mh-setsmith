//
// The money of the hunter, large in the hunter row of Owned: a click or Enter opens a box for another amount over it.
//

#ifndef SETSMITH_MONEY_LABEL_H
#define SETSMITH_MONEY_LABEL_H

#include <optional>

#include <QLabel>
#include <QPointer>

class QSpinBox;

class money_label : public QLabel {
    Q_OBJECT

private:
    std::optional<int> money;
    QPointer<QSpinBox> box;

    [[nodiscard]] QSpinBox* new_box(QWidget* parent) const;
    void edit();
    // closes the box, with keep the amount in it is the new one
    void finish(bool keep);

protected:
    // the text, with a dotted line under it
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

public:
    explicit money_label(QWidget* parent = nullptr);

    // nothing shows a dash
    void set_money(std::optional<int> new_money);

Q_SIGNALS:
    void money_changed(int money);
};

#endif //SETSMITH_MONEY_LABEL_H
