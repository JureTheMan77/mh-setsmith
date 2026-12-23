//
// The money of the hunter, bold in Owned and beside the cost of a card: a click or Enter opens a box for another amount
// over it.
//

#ifndef SETSMITH_MONEY_LABEL_H
#define SETSMITH_MONEY_LABEL_H

#include <optional>

#include "edit_label.h"

class money_label : public edit_label {
    Q_OBJECT

private:
    std::optional<int> money;

protected:
    [[nodiscard]] QSpinBox* new_box(QWidget* parent) const override;
    [[nodiscard]] QString before_number() const override;
    [[nodiscard]] QString number() const override;
    void take(int typed, bool by_key) override;

public:
    // so many times as large as the text around it
    explicit money_label(double scale, QWidget* parent = nullptr);

    // nothing shows a dash
    void set_money(std::optional<int> new_money);

Q_SIGNALS:
    // the last thing the label does, the card may delete it
    void money_changed(int money);
};

#endif //SETSMITH_MONEY_LABEL_H
