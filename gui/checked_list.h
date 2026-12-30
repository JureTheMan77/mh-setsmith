#ifndef SETSMITH_CHECKED_LIST_H
#define SETSMITH_CHECKED_LIST_H

#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <QIcon>
#include <QWidget>

#include "shown_gear.h"

class QHBoxLayout;
class QLineEdit;
class QListWidget;
class QListWidgetItem;

// a filter line over a list of names with checks; the filter matches anywhere in the name without regard to case,
// a click anywhere on a row or Space on the current row checks it
class checked_list : public QWidget {
    Q_OBJECT

private:
    QHBoxLayout* filter_line = nullptr;
    QLineEdit* filter = nullptr;
    QListWidget* names = nullptr;
    std::optional<std::set<std::string>> narrowed;
    bool filling = false;
    // the most a row can count, 0 for rows without a count
    int highest = 0;

    void apply_filter();
    void item_changed(QListWidgetItem* item);
    void toggle(QListWidgetItem* item);
    // the count of a checked row, none for another
    void show_count(QListWidgetItem* item);

public:
    explicit checked_list(const QString& placeholder, QWidget* parent = nullptr);

    // left of the filter, before it in the Tab order
    void put_before_filter(QWidget* widget);

    void set_names(const std::vector<std::string>& all);

    // the icon of each row by its name, none without the function
    void set_icons(const std::function<QIcon(const std::string&)>& icon_of);

    // what each row shows by its name, for the tip of the key materials
    void set_things(const std::function<std::optional<shown_thing>(const std::string&)>& thing_of);

    // in the order of the list
    [[nodiscard]] std::vector<std::string> checked() const;

    // checks these and nothing else without telling, returns the ones the list does not have
    std::vector<std::string> set_checked(const std::vector<std::string>& wanted);

    // from now on every checked row has a box for its count, 1 at first
    void set_counted(int highest);

    // 1 for a row without a box
    [[nodiscard]] int count_of(const std::string& name) const;

    // these cannot be checked, the others can, without telling
    void set_blocked(const std::set<std::string>& blocked);

    // only these are shown, nothing for all of them; the filter still applies
    void narrow_to(std::optional<std::set<std::string>> shown);

    // the cursor goes to the filter, its text selected
    void focus_filter();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

Q_SIGNALS:
    // a click or Space on a row, the setters are quiet
    void toggled(const std::string& name, bool checked);
};

#endif //SETSMITH_CHECKED_LIST_H
