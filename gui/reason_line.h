//
// Why a button does not work, in view beside it: a sentence in the colour of bad values, the technical text behind Details.
//

#ifndef SETSMITH_REASON_LINE_H
#define SETSMITH_REASON_LINE_H

#include <QWidget>

#include "notice_kind.h"
#include "notices/notice_text.h"

class QToolButton;
class details_text;
class tinted_label;

class reason_line : public QWidget {
    Q_OBJECT

private:
    tinted_label* sentence = nullptr;
    QToolButton* toggle = nullptr;
    details_text* details = nullptr;

    void show_details(bool open);

public:
    explicit reason_line(QWidget* parent = nullptr);

    // info is grey, a hint what to do; error is red
    void show_reason(const notices::notice_text& text, notice_kind kind = notice_kind::error);

    void clear();

    // the sentence is not wrapped, for a reason in a row of buttons
    void keep_on_one_line();
};

#endif //SETSMITH_REASON_LINE_H
