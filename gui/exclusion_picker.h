#ifndef SETSMITH_EXCLUSION_PICKER_H
#define SETSMITH_EXCLUSION_PICKER_H

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QIcon>
#include <QWidget>

#include "exclusion_kind.h"
#include "shown_gear.h"

class QListWidget;
class QStackedWidget;
class checked_list;
class empty_state;
class exclusion_list;
class game_icons;

// one kind of names: all of them with checks on the left, the left out ones by name on the right; nothing moves when a name is left out
class exclusion_picker : public QWidget {
    Q_OBJECT

private:
    exclusion_kind kind;
    exclusion_list* list = nullptr;
    checked_list* names = nullptr;
    QListWidget* left_out = nullptr;
    QStackedWidget* left_out_pages = nullptr;
    empty_state* empty = nullptr;
    std::shared_ptr<const game_icons> icons;
    std::function<QIcon(const std::string&)> icon_of; // empty without game data
    std::function<std::optional<shown_thing>(const std::string&)> thing_of; // empty without game data

    void name_toggled(const std::string& name, bool checked);
    void show_list();
    void show_empty();

public:
    exclusion_picker(exclusion_kind kind, exclusion_list* list, const QString& placeholder, QWidget* parent = nullptr);

    void set_names(const std::vector<std::string>& all);

    // the icon of Nothing left out, an empty set without game data, and the icons of the rows by name
    void set_icons(std::shared_ptr<const game_icons> new_icons, std::function<QIcon(const std::string&)> new_icon_of);

    // what the rows show by name, for the tip of the key materials
    void set_things(std::function<std::optional<shown_thing>(const std::string&)> new_thing_of);
};

#endif //SETSMITH_EXCLUSION_PICKER_H
