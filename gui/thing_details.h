//
// What the reference tells of a thing: its head and description, then the parts a kind adds
//

#ifndef SETSMITH_THING_DETAILS_H
#define SETSMITH_THING_DETAILS_H

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QScopedValueRollback>
#include <QStringList>
#include <QWidget>

#include "data_structures/weapon_tree.h"
#include "chance_group.h"
#include "gather_column.h"
#include "reference/quest_sign.h"
#include "reference/quest_target.h"
#include "reference/reference_subject.h"
#include "reference/zone_page.h"
#include "reference_data.h"
#include "shown_gear.h"
#include "link_table_model.h"
#include "table_cell.h"
#include "table_kind.h"

class link_table;
class QBoxLayout;
class QCheckBox;
class QGridLayout;
class QVBoxLayout;

class thing_details : public QWidget {
    Q_OBJECT

private:
    std::shared_ptr<const reference_data> data;
    QVBoxLayout* body = nullptr;
    QStringList lines;
    bool text_ended = false;
    table_orders orders;
    std::vector<std::pair<table_kind, QCheckBox*>> group_switches;

    // as the user wants those of this kind
    void order_tables(table_kind kind);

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

    void add_text_line(const QString& line);
    // what a click changes later is not in the text
    void end_text();
    // nor what is told while this lives
    [[nodiscard]] QScopedValueRollback<bool> without_text() {
        return QScopedValueRollback(text_ended, true);
    }
    // bold, with room above it
    void add_heading(QBoxLayout* to, const QString& text);
    // a new grid at the end of the layout, the column takes the room that is left
    [[nodiscard]] QGridLayout* add_grid(QBoxLayout* to, int wide_column);

    // names and values, a row without a value is left out
    void add_facts(QBoxLayout* to, const std::vector<std::pair<QString, QString>>& facts);

    // a table without rows, its links open here
    [[nodiscard]] link_table* new_table(int columns);
    // the row goes into the text too
    void add_table_row(link_table* table, std::vector<table_cell> cells, link_table_model::row_kind kind = link_table_model::row_kind::own);
    // the columns with a head sort the tables of this kind
    void add_table_head(link_table* table, table_kind kind, std::vector<table_cell> cells, bool tells_more = true);
    // one that only sorts, a table without two rows to sort goes without it
    void add_sort_head(link_table* table, table_kind kind, std::vector<table_cell> cells) {
        add_table_head(table, kind, std::move(cells), false);
    }
    void add_table_heading(link_table* table, const QString& heading, const QString& group = {});
    // the title over a table of chances, with a line under it
    void add_table_title(link_table* table, const QString& title);
    // a table of chances, its title first; the most likely first, no head
    // with names each group has its own once on the left
    [[nodiscard]] link_table* chance_table(const QString& title, bool with_names);
    void add_chances(link_table* table, const std::vector<chance_group>& groups, bool with_names);
    // whether the tables of these kinds stand under their headings or in one list, beside their title
    QCheckBox* add_group_switch(QBoxLayout* to, const std::vector<table_kind>& kinds, const QString& text);
    // the page and the panel around it take the new heights before they are drawn
    void settle_page();
    // a row for an item of an area with its chances in every column, under the names of the areas; of one area only when it is given
    void add_gathering(link_table* table, table_kind kind, const user_data::zone_page& zone, const std::vector<gather_column>& columns, std::optional<int> area = std::nullopt);
    // where a quest is given, in the order of the ranks
    [[nodiscard]] static table_cell rank_cell(const user_data::quest_sign& sign);
    // a link for an item the reference has, otherwise its name
    [[nodiscard]] table_cell item_cell(int item_id) const;

    // icon and name; plain text for what the reference does not have
    [[nodiscard]] QWidget* link(const shown_thing& thing);
    [[nodiscard]] QWidget* text(const QString& words);
    [[nodiscard]] QWidget* quiet(const QString& words);
    [[nodiscard]] QWidget* key_sign();
    [[nodiscard]] QString name_of(const shown_thing& thing) const;

    // the cells in a line of the text
    [[nodiscard]] static QString told_by(const std::vector<table_cell>& cells);

    // the stones of a weapon or the weapons of a stone, each with its chance
    void add_draws(QBoxLayout* to, const std::vector<data_structures::weapon_draw>& draws, bool of_stone);

    // the panel scrolls it
    void moveEvent(QMoveEvent* event) override;

public:
    // the panel is this wide
    virtual void fit(int) {
    }

    // how the tables are sorted, those it makes later too
    void set_orders(const table_orders& new_orders);

    // what it says, line by line
    [[nodiscard]] const QStringList& text_lines() const {
        return lines;
    }

Q_SIGNALS:
    void link_clicked(const user_data::reference_subject& subject);
    void orders_changed(const table_orders& orders);
};

#endif //SETSMITH_THING_DETAILS_H
