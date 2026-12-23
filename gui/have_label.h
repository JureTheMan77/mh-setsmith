//
// How many of an item the hunter has, in the text of a card: a click or Enter opens a box for another count over it.
//

#ifndef SETSMITH_HAVE_LABEL_H
#define SETSMITH_HAVE_LABEL_H

#include "edit_label.h"

class have_label : public edit_label {
    Q_OBJECT

private:
    QString prefix;
    int have;
    int need;
    int lowest;

protected:
    [[nodiscard]] QSpinBox* new_box(QWidget* parent) const override;
    [[nodiscard]] QString before_number() const override;
    [[nodiscard]] QString number() const override;
    void take(int typed, bool by_key) override;

public:
    // the box shows the prefix, the count and /need as the text does, the count cannot go below lowest
    have_label(const QString& text, QString prefix, int have, int need, int lowest, QWidget* parent = nullptr);

Q_SIGNALS:
    // the last thing the label does, the card may delete it
    void have_changed(int have);
};

#endif //SETSMITH_HAVE_LABEL_H
