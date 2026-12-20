//
// A notice in a frame and ground of its kind: an icon, one sentence, the technical text behind Details, a button and a close button.
//

#ifndef SETSMITH_NOTICE_BAR_H
#define SETSMITH_NOTICE_BAR_H

#include <QFrame>

#include "notice_kind.h"
#include "notices/notice_text.h"
#include "recolourable.h"

class QLabel;
class QPushButton;
class QToolButton;
class details_text;

class notice_bar : public QFrame, public recolourable {
    Q_OBJECT

private:
    notice_kind shown_kind = notice_kind::info;
    QLabel* icon = nullptr;
    QLabel* sentence = nullptr;
    details_text* details = nullptr;
    QToolButton* toggle = nullptr;
    QPushButton* action = nullptr;
    QToolButton* close = nullptr;

    void show_details(bool open);
    // the ground, border and text of the shown kind
    void apply_colours();

public:
    explicit notice_bar(QWidget* parent = nullptr);

    void refresh_colours() override;

    // an empty action shows no button; an error has no close button
    void show_notice(notice_kind kind, const notices::notice_text& text, const QString& action_text = {});

    void clear();

    // the action waits while the window is busy
    void set_action_enabled(bool enabled);

    [[nodiscard]] notice_kind kind() const;

Q_SIGNALS:
    void action_clicked();
    void closed();
};

#endif //SETSMITH_NOTICE_BAR_H
