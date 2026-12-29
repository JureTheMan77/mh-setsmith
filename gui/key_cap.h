//
// The name of a key drawn as the key
//

#ifndef SETSMITH_KEY_CAP_H
#define SETSMITH_KEY_CAP_H

#include <QString>
#include <QWidget>

class key_cap : public QWidget {
    Q_OBJECT

private:
    QString name;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    key_cap(QString name, QWidget* parent);

    [[nodiscard]] QSize sizeHint() const override;
};

#endif //SETSMITH_KEY_CAP_H
