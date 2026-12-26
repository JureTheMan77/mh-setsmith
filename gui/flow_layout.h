#ifndef SETSMITH_FLOW_LAYOUT_H
#define SETSMITH_FLOW_LAYOUT_H

#include <memory>
#include <vector>

#include <QLayout>

// lays its widgets out in as few rows as fit the width, for chips and materials
class flow_layout : public QLayout {
public:
    // by_rows: each item follows the one before it, left to right; by_columns: down one column after the other, as on the Owned page
    enum class order { by_rows, by_columns };

private:
    std::vector<std::unique_ptr<QLayoutItem>> items;
    int spacing;
    order kind;

    // a hidden widget takes no place
    [[nodiscard]] std::vector<QLayoutItem*> shown_items() const;

    // the fewest rows whose columns, each as wide as its widest item, fit the width; one column when none do
    [[nodiscard]] std::size_t row_count(const std::vector<QLayoutItem*>& shown, int width) const;

    // the bottom of the items in this place, and places them when apply is set
    int arrange_rows(const QRect& inner, bool apply) const;
    int arrange_columns(const QRect& inner, bool apply) const;

    // the height the items take at this width, and places them when apply is set
    int arrange(const QRect& area, bool apply) const;

public:
    explicit flow_layout(int spacing, QWidget* parent = nullptr, order kind = order::by_rows);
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
