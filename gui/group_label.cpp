#include "group_label.h"

#include <QStringList>

#include "user_data/condition_edit.h"

QString unnamed_group_label(const user_data::group_path& path) {
    QStringList places;
    for (const std::size_t index : path) {
        places << QString::number(index + 1);
    }
    return places.isEmpty() ? qtTrId("skills.group") : qtTrId("skills.group") + " " + places.join('.');
}

QString group_label(const user_data::condition_group& tree, const user_data::group_path& path) {
    const std::string& name = user_data::group_at(tree, path).get_name();
    return name.empty() ? unnamed_group_label(path) : QString::fromStdString(name);
}
