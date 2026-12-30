//
// The line at the bottom of the window while fights are missing: what runs, how far it is and the button that changes it.
//

#ifndef SETSMITH_FIGHT_STRIP_H
#define SETSMITH_FIGHT_STRIP_H

#include <QIcon>
#include <QWidget>

#include "fight_view.h"

class QLabel;
class QProgressBar;
class QPushButton;
class elided_label;

class fight_strip : public QWidget {
    Q_OBJECT

private:
    QLabel* picture;
    elided_label* line;
    QProgressBar* bar;
    QPushButton* details;
    QPushButton* action;
    fight_state state = fight_state::over;
    bool can_import = true;

    void act();

public:
    explicit fight_strip(QWidget* parent = nullptr);

    // the picture is of the monster that runs
    void show_view(const fight_view& view, const QIcon& monster);

    // Choose ISO… may start an import
    void set_import_enabled(bool enabled);

    // the grid is asked for, and there is something to show
    [[nodiscard]] bool wants_details() const;

Q_SIGNALS:
    void details_toggled();
    void pause_requested();
    void resume_requested();
    void retry_requested();
    void iso_requested();
};

#endif //SETSMITH_FIGHT_STRIP_H
