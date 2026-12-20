//
// A saved search as a card: its name, skills and count of sets with Open on the head, the hunter, limits, leave out and time inside, with its name and Delete.
//

#ifndef SETSMITH_SEARCH_CARD_H
#define SETSMITH_SEARCH_CARD_H

#include <QFrame>
#include <QString>

#include "user_data/search_summary.h"

class QLabel;
class QPushButton;
class saved_search_state;

class search_card : public QFrame {
    Q_OBJECT

private:
    int id;
    QString name_text;
    // what the card shows besides the name, a reused id with other content needs a new card
    user_data::search_summary shown;
    saved_search_state* searches;
    QWidget* header = nullptr;
    QWidget* body = nullptr;
    QLabel* title = nullptr;
    QPushButton* open_button = nullptr;

    QWidget* build_header(const user_data::search_summary& summary);
    QWidget* build_body(const user_data::search_summary& summary);

protected:
    void mouseReleaseEvent(QMouseEvent* event) override;

public:
    search_card(const user_data::search_summary& summary, saved_search_state* searches, QWidget* parent = nullptr);

    // the summary is the one shown, with the name the card has now
    [[nodiscard]] bool shows(const user_data::search_summary& summary) const;

    [[nodiscard]] int search_id() const {
        return id;
    }

    void set_open_enabled(bool enabled);
    void toggle();

Q_SIGNALS:
    void open_requested(int id);
};

#endif //SETSMITH_SEARCH_CARD_H
