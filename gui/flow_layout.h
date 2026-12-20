#ifndef SETSMITH_FLOW_LAYOUT_H
#define SETSMITH_FLOW_LAYOUT_H

#include <memory>
#include <vector>

#include <QLayout>

// lays its widgets out left to right and wraps them into a new row when the width runs out, for chips
class flow_layout : public QLayout {
private:
    std::vector<std::unique_ptr<QLayoutItem>> items;
    int spacing;

    // the height the items take at this width, and places them when apply is set
    int arrange(const QRect& area, bool apply) const;

public:
    explicit flow_layout(int spacing, QWidget* parent = nullptr);
    ~flow_layout() override;

    void addItem(QLayoutItem* item) override;
    [[nodiscard]] int count() const override;
    [[nodiscard]] QLayoutItem* itemAt(int index) const override;
    [[nodiscard]] QLayoutItem* takeAt(int index) override;
    [[nodiscard]] Qt::Orientations expandingDirections() const override;
    [[nodiscard]] bool hasHeightForWidth() const override;
    [[nodiscard]] int heightForWidth(int width) const override;
    [[nodiscard]] QSize minimumSize() const override;
    [[nodiscard]] QSize sizeHint() const override;
    void setGeometry(const QRect& area) override;
};

#endif //SETSMITH_FLOW_LAYOUT_H
