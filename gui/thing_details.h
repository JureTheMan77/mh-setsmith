//
// What the reference tells of a thing: its head and description, then the parts a kind adds
//

#ifndef SETSMITH_THING_DETAILS_H
#define SETSMITH_THING_DETAILS_H

#include <memory>
#include <vector>

#include <QStringList>
#include <QWidget>

#include "data_structures/weapon_tree.h"
#include "reference/reference_subject.h"
#include "reference_data.h"
#include "shown_gear.h"

class QBoxLayout;
class QGridLayout;
class QVBoxLayout;

class thing_details : public QWidget {
    Q_OBJECT

private:
    std::shared_ptr<const reference_data> data;
    QVBoxLayout* body = nullptr;
    QStringList lines;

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
    // bold, with room above it
    void add_heading(QBoxLayout* to, const QString& text);
    // a new grid at the end of the layout, the column takes the room that is left
    [[nodiscard]] QGridLayout* add_grid(QBoxLayout* to, int wide_column);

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
