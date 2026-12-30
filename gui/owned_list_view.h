#ifndef SETSMITH_OWNED_LIST_VIEW_H
#define SETSMITH_OWNED_LIST_VIEW_H

#include <QWidget>

#include "owned_kind.h"

class QComboBox;
class QLineEdit;
class QListView;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class empty_state;
class owned_delegate;
class owned_model;

// one list of the owned page with its filter; the list reads down each column, as many columns as the width holds
class owned_list_view : public QWidget {
    Q_OBJECT

private:
    owned_kind kind;
    owned_model* items = nullptr;
    QLineEdit* find = nullptr;
    QComboBox* sort = nullptr;
    QPushButton* add = nullptr;
    QScrollArea* scroll = nullptr;
    QListView* list = nullptr;
    owned_delegate* delegate = nullptr;
    QStackedWidget* pages = nullptr;
    empty_state* empty = nullptr;
    // rows of a full column
    int column_rows = 1;

    void refilter();
    // the height that gives the list as many columns as its width holds
    void lay_out();
    // Nothing owned in place of the list
    void show_empty();
    // the dialog of the items not owned, the ticked ones become owned
    void open_add();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    // what the hunter no longer has is left out the next time the list is shown
    void showEvent(QShowEvent* event) override;

public:
    owned_list_view(owned_kind kind, QWidget* parent = nullptr);

    [[nodiscard]] owned_model* model() const {
        return items;
    }
};

#endif //SETSMITH_OWNED_LIST_VIEW_H
