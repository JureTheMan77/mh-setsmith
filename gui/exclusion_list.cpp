#include "exclusion_list.h"

#include <algorithm>
#include <utility>

#include <QUndoStack>

#include "snapshot_command.h"

exclusion_list::exclusion_list(QObject* parent) : QObject(parent) {
    steps = new QUndoStack(this);
    steps->setUndoLimit(HISTORY_STEPS);
}

void exclusion_list::change(exclusion_lists after, const QString& step) {
    exclusion_lists before = std::exchange(chosen, std::move(after));
    steps->push(new snapshot_command<exclusion_lists>(step, std::move(before), chosen, [this](const exclusion_lists& lists) {
        chosen = lists;
        Q_EMIT changed();
    }));
    Q_EMIT changed();
}

const std::vector<std::string>& exclusion_list::names(const exclusion_kind kind) const {
    return chosen.at(static_cast<std::size_t>(kind));
}

bool exclusion_list::contains(const exclusion_kind kind, const std::string& name) const {
    return std::ranges::find(names(kind), name) != names(kind).end();
}

void exclusion_list::toggle(const exclusion_kind kind, const std::string& name) {
    if (locked) {
        return;
    }
    exclusion_lists after = chosen;
    std::vector<std::string>& list = after.at(static_cast<std::size_t>(kind));
    const bool left_out = std::erase(list, name) == 0;
    if (left_out) {
        list.push_back(name);
    }
    change(std::move(after), (left_out ? qtTrId("step.leave-out") : qtTrId("step.put-back")).arg(QString::fromStdString(name)));
}

void exclusion_list::replace(const exclusion_kind kind, std::vector<std::string> names) {
    std::vector<std::string>& list = chosen.at(static_cast<std::size_t>(kind));
    if (list != names) {
        steps->clear();
    }
    list = std::move(names);
    Q_EMIT changed();
}

void exclusion_list::reset_to(exclusion_lists lists) {
    change(std::move(lists), qtTrId("step.reset"));
}

void exclusion_list::set_all(exclusion_lists lists, const QString& step) {
    if (lists != chosen) {
        change(std::move(lists), step);
    }
}

void exclusion_list::clear_history() {
    steps->clear();
}

void exclusion_list::set_locked(const bool locked_arg) {
    if (locked == locked_arg) {
        return;
    }
    locked = locked_arg;
    Q_EMIT locked_changed(locked);
}

bool exclusion_list::is_locked() const {
    return locked;
}
