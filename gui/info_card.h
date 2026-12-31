//
// A rounded ground with rows on it, for what is read one by one
//

#ifndef SETSMITH_INFO_CARD_H
#define SETSMITH_INFO_CARD_H

#include <QWidget>

class QVBoxLayout;

class info_card : public QWidget {
    Q_OBJECT

private:
    QVBoxLayout* body;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    explicit info_card(QWidget* parent);

    [[nodiscard]] QVBoxLayout* rows() const {
        return body;
    }
};

#endif //SETSMITH_INFO_CARD_H
