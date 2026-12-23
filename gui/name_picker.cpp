#include "name_picker.h"

#include <cstddef>
#include <optional>
#include <utility>

#include <QComboBox>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "checked_list.h"
#include "count_box.h"

name_picker::name_picker(const QString& placeholder, QWidget* parent) : QWidget(parent) {
    group = new count_box(this);
    group->setObjectName("group_filter");
    group->hide();
    list = new checked_list(placeholder, this);
    list->put_before_filter(group);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(list);
    connect(group, &QComboBox::currentIndexChanged, this, &name_picker::apply_group);
    connect(list, &checked_list::toggled, this, &name_picker::toggled);
}

void name_picker::set_names(const std::vector<std::string>& all) {
    list->set_names(all);
    list->set_icons(icon_of);
}

void name_picker::set_icons(std::function<QIcon(const std::string&)> new_icon_of) {
    icon_of = std::move(new_icon_of);
    list->set_icons(icon_of);
}

std::vector<std::string> name_picker::chosen() const {
    return list->checked();
}

std::vector<std::string> name_picker::set_chosen(const std::vector<std::string>& wanted) {
    return list->set_checked(wanted);
}

void name_picker::set_blocked(const std::vector<std::string>& blocked) {
    list->set_blocked(std::set<std::string>(blocked.begin(), blocked.end()));
}

void name_picker::set_groups(const QString& label, const std::vector<user_data::name_group>& groups) {
    const QSignalBlocker quiet(group);
    group->setAccessibleName(label);
    group->clear();
    group_names.clear();
    if (!groups.empty()) {
        group->addItem("All");
        for (const user_data::name_group& each : groups) {
            group->addItem(QString::fromStdString(each.get_name()));
            group_names.emplace_back(each.get_names().begin(), each.get_names().end());
        }
    }
    group->setVisible(!groups.empty());
    apply_group();
}

void name_picker::apply_group() {
    list->narrow_to(group->currentIndex() <= 0 ? std::nullopt : std::optional(group_names.at(static_cast<std::size_t>(group->currentIndex() - 1))));
}

void name_picker::focus_filter() {
    list->focus_filter();
}
