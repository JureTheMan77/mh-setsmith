//
// The technical text of an error behind Details: selectable, in a fixed width font, wrapped anywhere so a long path never widens the window.
//

#ifndef SETSMITH_DETAILS_TEXT_H
#define SETSMITH_DETAILS_TEXT_H

#include <QTextEdit>

class details_text : public QTextEdit {
    Q_OBJECT

public:
    explicit details_text(QWidget* parent = nullptr);
};

#endif //SETSMITH_DETAILS_TEXT_H
