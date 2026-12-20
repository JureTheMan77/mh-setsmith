#ifndef SETSMITH_EXCLUSION_LIST_H
#define SETSMITH_EXCLUSION_LIST_H

#include <array>
#include <string>
#include <vector>

#include <QObject>
#include <QString>

#include "exclusion_kind.h"

class QUndoStack;

// the names the next search leaves out, shared by the form, the Leave out tab and the cards
class exclusion_list : public QObject {
    Q_OBJECT

private:
    // in the order they were left out
    exclusion_lists chosen;
    bool locked = false;
    // every change of the player one step
    QUndoStack* steps = nullptr;

    // a change of the player: the lists after it and the text of its step
    void change(exclusion_lists after, const QString& step);

public:
    explicit exclusion_list(QObject* parent = nullptr);

    [[nodiscard]] const std::vector<std::string>& names(exclusion_kind kind) const;
    [[nodiscard]] bool contains(exclusion_kind kind, const std::string& name) const;
    // does nothing while locked
    void toggle(exclusion_kind kind, const std::string& name);
    // not a step; a list that changes forgets the history, which would set it back
    void replace(exclusion_kind kind, std::vector<std::string> names);

    // all three lists at once, one step
    void reset_to(exclusion_lists lists);
    // the lists of other conditions, one step when they differ
    void set_all(exclusion_lists lists, const QString& step);

    [[nodiscard]] QUndoStack* history() const {
        return steps;
    }

    void clear_history();
    void set_locked(bool locked_arg);
    [[nodiscard]] bool is_locked() const;

Q_SIGNALS:
    void changed();
    void locked_changed(bool locked);
};

#endif //SETSMITH_EXCLUSION_LIST_H
