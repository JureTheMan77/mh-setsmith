//
// The right side of the reference with the details of one thing
//

#ifndef SETSMITH_REFERENCE_PANEL_H
#define SETSMITH_REFERENCE_PANEL_H

#include <memory>
#include <optional>
#include <set>

#include <QScrollArea>
#include <QStringList>

#include "reference/rank_filter.h"
#include "reference/reference_subject.h"
#include "reference_data.h"
#include "vendor_choices.h"
#include "table_kind.h"
#include "zone_view.h"

class thing_details;

class reference_panel : public QScrollArea {
    Q_OBJECT

private:
    std::shared_ptr<const reference_data> data;
    thing_details* details = nullptr;
    std::optional<user_data::reference_subject> shown;
    std::vector<user_data::reference_subject> sought; // on the map
    user_data::rank_filter filter = user_data::rank_filter::all;
    zone_view view;
    vendor_choices choices;
    table_orders orders; // until the program ends
    std::set<int> cleared; // the bits of the quests in the save

    void show_again();

protected:
    void resizeEvent(QResizeEvent* event) override;

public:
    explicit reference_panel(QWidget* parent = nullptr);

    // empties the panel, may be null
    void set_data(std::shared_ptr<const reference_data> new_data);

    // by user_data::quest_page::get_clear_bit
    void set_cleared(std::set<int> bits);

    // the data have ways of these monsters now, only a page that waits for one of them changes
    void take_new_routes(const std::set<int>& creatures);

    // hides the rows of the other ranks
    void set_filter(user_data::rank_filter new_filter);

    // a zone shows where the sought items and monsters are
    void show_subject(const user_data::reference_subject& subject, user_data::rank_filter new_filter, int scroll = 0, const std::vector<user_data::reference_subject>& new_sought = {});

    // how far down it is read
    [[nodiscard]] int scroll() const;

    // what it says, line by line
    [[nodiscard]] QStringList text_lines() const;

Q_SIGNALS:
    void link_clicked(const user_data::reference_subject& subject);
    // on the map of the zone
    void sought_changed(const user_data::reference_subject& zone, const std::vector<user_data::reference_subject>& sought);
};

#endif //SETSMITH_REFERENCE_PANEL_H
