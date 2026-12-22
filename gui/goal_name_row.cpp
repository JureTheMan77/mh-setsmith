#include "goal_name_row.h"

#include <algorithm>
#include <utility>

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

#include "card_parts.h"
#include "goal_state.h"
#include "name_length.h"

goal_name_row::goal_name_row(const int goal, const QString& title, std::string fallback_name, goal_state* goals, QWidget* parent)
    : QWidget(parent), current(title) {
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    row->addWidget(card_parts::muted_label("Name", this));
    auto* name = new QLineEdit(this);
    name->setObjectName("goal_name");
    // a longer name from before the limit stays whole
    name->setMaxLength(std::max(NAME_LENGTH, static_cast<int>(title.size())));
    name->setText(title);
    row->addWidget(name, 1);
    auto* remove = new QPushButton("Delete", this);
    remove->setObjectName("goal_delete");
    remove->setIcon(QIcon::fromTheme("edit-delete"));
    row->addWidget(remove);
    connect(name, &QLineEdit::editingFinished, this, [this, name, goal, goals, fallback_name = std::move(fallback_name)] {
        const QString typed = name->text().trimmed();
        const std::string chosen = typed.isEmpty() ? fallback_name : typed.toStdString();
        if (goals->rename(goal, chosen)) {
            current = QString::fromStdString(chosen);
            Q_EMIT renamed(current);
        }
        name->setText(current);
    });
    connect(remove, &QPushButton::clicked, this, [goal, goals] { (void) goals->remove(goal); });
}
