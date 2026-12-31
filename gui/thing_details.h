//
// What the reference tells of a thing: its head and description, then the parts a kind adds
//

#ifndef SETSMITH_THING_DETAILS_H
#define SETSMITH_THING_DETAILS_H

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QStringList>
#include <QWidget>

#include "data_structures/weapon_tree.h"
#include "gather_column.h"
#include "reference/creature_route.h"
#include "reference/quest_target.h"
#include "reference/reference_subject.h"
#include "reference/zone_page.h"
#include "reference_data.h"
#include "shown_gear.h"
#include "table_cell.h"

class link_table;
class zone_map;
class QBoxLayout;
class QGridLayout;
class QVBoxLayout;

class thing_details : public QWidget {
    Q_OBJECT

private:
    std::shared_ptr<const reference_data> data;
    QVBoxLayout* body = nullptr;
    QStringList lines;
    bool text_ended = false;

    // the monsters a quest wants, each with its count
    void add_targets(QBoxLayout* to, const std::vector<user_data::quest_target>& targets);

protected:
    static constexpr int GAP = 8;
    static constexpr int ROW_GAP = 4;
    static constexpr int PART_GAP = 14;

    thing_details(std::shared_ptr<const reference_data> data, const user_data::reference_subject& subject, const QString& description, QWidget* parent);

    [[nodiscard]] const reference_data& get_data() const {
        return *data;
    }

    [[nodiscard]] const std::shared_ptr<const reference_data>& share_data() const {
        return data;
    }

    [[nodiscard]] QVBoxLayout* rows() const {
        return body;
    }

    struct shown_route {
        int creature_id;
        const user_data::creature_route* route; // of the data, nullptr when the monster is not simulated yet
    };

    void add_text_line(const QString& line);
    // what a click changes later is not in the text
    void end_text();
    // bold, with room above it
    void add_heading(QBoxLayout* to, const QString& text);
    // a new grid at the end of the layout, the column takes the room that is left
    [[nodiscard]] QGridLayout* add_grid(QBoxLayout* to, int wide_column);

    // names and values, a row without a value is left out
    void add_facts(QBoxLayout* to, const std::vector<std::pair<QString, QString>>& facts);

    // a table without rows, its links open here
    [[nodiscard]] link_table* new_table(int columns);
    // the row goes into the text too
    void add_table_row(link_table* table, std::vector<table_cell> cells);
    void add_table_heading(link_table* table, const QString& heading);
    // a row for an item of an area with its chances in every column, under the names of the areas; of one area only when it is given
    void add_gathering(link_table* table, const user_data::zone_page& zone, const std::vector<gather_column>& columns, std::optional<int> area = std::nullopt);
    // the ways of monsters through a zone, a row for each in the colour it has on the map
    [[nodiscard]] link_table* routes_table(const user_data::zone_page& zone, const std::vector<shown_route>& routes);
    // the same on the map, with a switch for each; nothing without any
    void add_drawn_routes(QBoxLayout* to, zone_map* map, const std::vector<shown_route>& routes);
    void add_map_controls(QBoxLayout* to, zone_map* map);
    // a link for an item the reference has, otherwise its name
    [[nodiscard]] table_cell item_cell(int item_id) const;

    // icon and name; plain text for what the reference does not have
    [[nodiscard]] QWidget* link(const shown_thing& thing);
    [[nodiscard]] QWidget* text(const QString& words);
    [[nodiscard]] QWidget* quiet(const QString& words);
    [[nodiscard]] QWidget* key_sign();
    [[nodiscard]] QString name_of(const shown_thing& thing) const;

    // the stones of a weapon or the weapons of a stone, each with its chance
    void add_draws(QBoxLayout* to, const std::vector<data_structures::weapon_draw>& draws, bool of_stone);

public:
    // the panel is this wide
    virtual void fit(int) {
    }

    // what it says, line by line
    [[nodiscard]] const QStringList& text_lines() const {
        return lines;
    }

Q_SIGNALS:
    void link_clicked(const user_data::reference_subject& subject);
};

#endif //SETSMITH_THING_DETAILS_H
