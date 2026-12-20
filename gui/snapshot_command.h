//
// A step of a history: the whole state before and after a change, set again by undo and redo.
//

#ifndef SETSMITH_SNAPSHOT_COMMAND_H
#define SETSMITH_SNAPSHOT_COMMAND_H

#include <functional>
#include <utility>

#include <QUndoCommand>

// the steps a history keeps, the oldest goes
constexpr int HISTORY_STEPS = 100;

template <typename State>
class snapshot_command : public QUndoCommand {
private:
    State before;
    State after;
    std::function<void(const State&)> apply;
    // the change is made before the step is pushed, so the redo of the push sets nothing
    bool pushed = false;

public:
    snapshot_command(const QString& text, State before, State after, std::function<void(const State&)> apply)
        : QUndoCommand(text), before(std::move(before)), after(std::move(after)), apply(std::move(apply)) {
    }

    void undo() override {
        apply(before);
    }

    void redo() override {
        if (!pushed) {
            pushed = true;
            return;
        }
        apply(after);
    }
};

#endif //SETSMITH_SNAPSHOT_COMMAND_H
