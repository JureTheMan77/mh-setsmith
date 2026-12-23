#include "name_length.h"

#include <algorithm>

#include <QLineEdit>
#include <QString>

void show_whole_name(QLineEdit* field, const QString& name) {
    field->setMaxLength(std::max(NAME_LENGTH, static_cast<int>(name.size())));
    field->setText(name);
}
