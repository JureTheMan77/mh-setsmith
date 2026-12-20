#ifndef SETSMITH_ELIDED_LABEL_H
#define SETSMITH_ELIDED_LABEL_H

#include <QLabel>

// a one line label that ends with … when it is narrower than its text, text() stays whole
class elided_label : public QLabel {
protected:
    void paintEvent(QPaintEvent* event) override;

public:
    using QLabel::QLabel;
    [[nodiscard]] QSize minimumSizeHint() const override;
};

#endif //SETSMITH_ELIDED_LABEL_H
