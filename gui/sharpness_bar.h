#ifndef SETSMITH_SHARPNESS_BAR_H
#define SETSMITH_SHARPNESS_BAR_H

#include <array>

#include <QWidget>

// the sharpness of the weapon of a card
class sharpness_bar : public QWidget {
    Q_OBJECT

private:
    std::array<int, 7> lengths{};
    int change = 0;

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    explicit sharpness_bar(QWidget* parent);

    // as draw_sharpness takes them
    void set_sharpness(const std::array<int, 7>& lengths, int change);
};

#endif //SETSMITH_SHARPNESS_BAR_H
