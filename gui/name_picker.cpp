#include "name_picker.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

#include <QComboBox>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "checked_list.h"
#include "count_box.h"

namespace {
    // the groups of user_data::skill_groups
    constexpr std::array<std::pair<std::string_view, const char*>, 9> GROUP_TEXTS = {{
        {"Attack", QT_TRID_NOOP("skill-group.attack")},
        {"Survival", QT_TRID_NOOP("skill-group.survival")},
        {"Resistances", QT_TRID_NOOP("skill-group.resistances")},
        {"Blademaster", QT_TRID_NOOP("skill-group.blademaster")},
        {"Bowgun", QT_TRID_NOOP("skill-group.bowgun")},
        {"Bow", QT_TRID_NOOP("skill-group.bow")},
        {"Gathering", QT_TRID_NOOP("skill-group.gathering")},
        {"Items", QT_TRID_NOOP("skill-group.items")},
        {"Other", QT_TRID_NOOP("skill-group.other")},
    }};

    QString group_text(const std::string& name) {
        const auto found = std::ranges::find(GROUP_TEXTS, name, &std::pair<std::string_view, const char*>::first);
        return found != GROUP_TEXTS.end() ? qtTrId(found->second) : QString::fromStdString(name);
    }
}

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
        group->addItem(qtTrId("skills.all-of"));
        for (const user_data::name_group& each : groups) {
            group->addItem(group_text(each.get_name()));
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
