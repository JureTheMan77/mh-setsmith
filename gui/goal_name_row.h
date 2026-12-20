//
// The name and Delete above the pieces of an open goal, written to the goals at once
//

#ifndef SETSMITH_GOAL_NAME_ROW_H
#define SETSMITH_GOAL_NAME_ROW_H

#include <string>

#include <QString>
#include <QWidget>

class goal_state;

class goal_name_row : public QWidget {
    Q_OBJECT

private:
    // the name the goals hold
    QString current;

public:
    // an empty name gives fallback_name
    goal_name_row(int goal, const QString& title, std::string fallback_name, goal_state* goals, QWidget* parent);

Q_SIGNALS:
    void renamed(const QString& title);
};

#endif //SETSMITH_GOAL_NAME_ROW_H
