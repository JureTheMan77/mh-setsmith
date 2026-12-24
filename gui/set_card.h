//
// What every set card shares: a folded header line that opens on a click into a body built on the first open
//

#ifndef SETSMITH_SET_CARD_H
#define SETSMITH_SET_CARD_H

#include <variant>
#include <vector>

#include <QFrame>
#include <QString>

class QHBoxLayout;
class QLabel;

class set_card : public QFrame {
    Q_OBJECT

private:
    QWidget* header = nullptr;
    QHBoxLayout* header_line = nullptr;
    // in the order they stand, a label whose text changes is read when the header text is asked for
    std::vector<std::variant<QString, const QLabel*>> header_parts;
    QLabel* arrow = nullptr;
    // built on the first toggle
    QWidget* body = nullptr;

protected:
    explicit set_card(QWidget* parent);

    [[nodiscard]] QWidget* header_widget() const {
        return header;
    }

    [[nodiscard]] QHBoxLayout* header_row() const {
        return header_line;
    }

    void keep_header_text(const QString& text);
    void keep_live_text(const QLabel* label);
    // the arrow at the end of the header
    void end_header();
    [[nodiscard]] virtual QWidget* build_body() = 0;
    // after the body is built for the first time, before it shows
    virtual void body_built() {
    }
    // at the end of every toggle
    virtual void toggled() {
    }
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

public:
    // the folded line as plain text, for the tests
    [[nodiscard]] QString header_text() const;
    // the cost part in lines, for the tests, empty on a folded card and a card without a cost
    [[nodiscard]] QString cost_text() const;
    // the weapon section in lines, for the tests, empty while it is closed
    [[nodiscard]] QString weapon_text() const;
    // set once on the widget that holds the cards
    [[nodiscard]] static QString style_sheet();
    [[nodiscard]] bool is_open() const;
    void toggle();
};

#endif //SETSMITH_SET_CARD_H
