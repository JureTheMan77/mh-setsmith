//
// What the pages of the reference with the map of a zone share: its zoom, its layers and what is told beside it
//

#ifndef SETSMITH_MAPPED_DETAILS_H
#define SETSMITH_MAPPED_DETAILS_H

#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "map_mark.h"
#include "reference/creature_route.h"
#include "reference/zone_route.h"
#include "reference/rank_filter.h"
#include "thing_details.h"
#include "zone_places.h"
#include "zone_view.h"

class zone_map;
class zoomed_widget;

class mapped_details : public thing_details {
    Q_OBJECT

private:
    zone_view view; // of the maps that this makes itself
    int width = 0; // of the panel
    QVBoxLayout* chosen_place = nullptr;
    QWidget* chosen_zone = nullptr; // the map of one of several zones

    // the page makes room for it at once when the user pulls it, and is as large as before on the next one
    void keep_frame(zoomed_widget* of, std::optional<int> route);
    void show_zone(int zone, const user_data::reference_subject& subject, user_data::rank_filter filter);

protected:
    zone_map* map = nullptr; // none before take_map

    struct shown_route {
        int creature_id;
        user_data::zone_route way;
    };

    mapped_details(std::shared_ptr<const reference_data> data, const user_data::reference_subject& subject, const QString& description, QWidget* parent, const zone_view& view = {});

    [[nodiscard]] const zone_view& get_view() const {
        return view;
    }

    // between the edges of the page, after the first fit
    [[nodiscard]] int room() const;

    [[nodiscard]] static QString layer_name(map_layer layer);

    // it is as wide as the page allows, a click on a monster opens it
    void take_map(zone_map* new_map);
    void add_layer_switches(QBoxLayout* to, zone_map* of, const std::set<map_layer>& shown);
    // the ways of a large monster in the quests of these ranks, one without a route when some are not simulated yet
    [[nodiscard]] std::vector<shown_route> routes_of(int creature, int zone, user_data::rank_filter filter) const;
    // the monsters, with the areas where they begin and then the ranks when it needs them to tell two apart
    [[nodiscard]] QStringList route_names(const user_data::zone_page& zone, const std::vector<shown_route>& routes) const;
    // the ways of monsters on the map, with a switch for each; nothing without any
    void add_drawn_routes(QBoxLayout* to, zone_map* of, const user_data::zone_page& zone, const std::vector<shown_route>& routes);
    // a card for each in the colour it has on the map: where the monster begins, where it sleeps and the chain of its stops
    [[nodiscard]] QWidget* route_cards(const user_data::zone_page& zone, const std::vector<shown_route>& routes);
    // the numbers on the map with their areas and chances
    void add_sought_table(QBoxLayout* to, const zone_places& places, const std::vector<map_mark>& found, const std::vector<user_data::reference_subject>& sought);
    // One of the zones with the places of the subject, the user chooses which. Nothing without any.
    void add_zone_choice(const std::vector<int>& zones, const user_data::reference_subject& subject, user_data::rank_filter filter);

private:
    [[nodiscard]] QWidget* route_card(const user_data::zone_page& zone, const shown_route& shown, std::size_t number);

public:
    void fit(int new_width) override;

Q_SIGNALS:
    void zoom_chosen(int zoom);
    void zone_chosen(int zone);
    void frames_changed(const zone_frames& frames);
    void layer_switched(map_layer layer, bool shown);
};

#endif //SETSMITH_MAPPED_DETAILS_H
