#ifndef SETSMITH_NAME_PICKER_H
#define SETSMITH_NAME_PICKER_H

#include <functional>
#include <set>
#include <string>
#include <vector>

#include <QIcon>
#include <QWidget>

#include "search_session/name_group.h"

class QComboBox;
class checked_list;

// a choice of group and a checked list with a filter
class name_picker : public QWidget {
    Q_OBJECT

private:
    QComboBox* group = nullptr;
    checked_list* list = nullptr;
    // the names of each group, index 0 of group is All
    std::vector<std::set<std::string>> group_names;
    std::function<QIcon(const std::string&)> icon_of;

    void apply_group();

public:
    // the cursor goes to the search field, its text selected
    void focus_filter();

    explicit name_picker(const QString& placeholder, QWidget* parent = nullptr);

    void set_names(const std::vector<std::string>& all);

    // the icon of each row by its name, kept for later names
    void set_icons(std::function<QIcon(const std::string&)> new_icon_of);

    // the checked names in the order of the list
    [[nodiscard]] std::vector<std::string> chosen() const;

    // checks these and nothing else without telling, returns the ones the list does not have
    std::vector<std::string> set_chosen(const std::vector<std::string>& wanted);

    // these names cannot be chosen, the others can; the filter still decides what is shown
    void set_blocked(const std::vector<std::string>& blocked);

    // the groups to narrow the list to, after All, label names the choice; without groups there is no choice
    void set_groups(const QString& label, const std::vector<user_data::name_group>& groups);

Q_SIGNALS:
    // a click or Space on a row
    void toggled(const std::string& name, bool checked);
};

#endif //SETSMITH_NAME_PICKER_H
