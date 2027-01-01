#include "mapped_details.h"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <optional>
#include <ranges>
#include <set>
#include <utility>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QVBoxLayout>

#include "flow_layout.h"
#include "icons.h"
#include "link_table.h"
#include "rank_words.h"
#include "reference_link.h"
#include "reference_thing.h"
#include "route_chain_view.h"
#include "route_drawing.h"
#include "source_words.h"
#include "zone_map.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::guide_rank;
    using user_data::reference_kind;

    constexpr int CARD_GAP = 24;
    constexpr int SMALL_ICON = 16;
    constexpr int ZONES_SHOWN = 24; // of the list, all of them
}

mapped_details::mapped_details(std::shared_ptr<const reference_data> data, const user_data::reference_subject& subject, const QString& description, QWidget* parent, const zone_view& view)
    : thing_details(std::move(data), subject, description, parent), view(view) {
}

QString mapped_details::layer_name(const map_layer layer) {
    switch (layer) {
        case map_layer::gathering: return qtTrId("zone.gathering");
        case map_layer::large_monsters: return qtTrId("reference.large-monsters");
        case map_layer::small_monsters: return qtTrId("reference.small-monsters");
        case map_layer::veggie_elder: return qtTrId("zone.veggie-elder");
    }
    return {};
}

int mapped_details::room() const {
    const QMargins edges = rows()->contentsMargins();
    return width - edges.left() - edges.right();
}

void mapped_details::fit(const int new_width) {
    width = new_width;
    for (zoomed_widget* const one : findChildren<zoomed_widget*>()) {
        one->fit(room());
        // otherwise each part of the page learns the new height one round of events after the one in it
        for (QWidget* over = one->parentWidget(); over != this; over = over->parentWidget()) {
            over->layout()->activate();
            over->updateGeometry();
        }
    }
    if (chosen_zone != nullptr) {
        // the page keeps the old width of the map without it
        chosen_zone->updateGeometry();
    }
}

void mapped_details::keep_frame(zoomed_widget* of, const std::optional<int> route) {
    connect(of, &zoomed_widget::frame_chosen, this, [this, route](const std::optional<QSize>& frame) {
        if (!route) {
            view.frames.map = frame;
        }
        else if (frame) {
            view.frames.chains.insert_or_assign(*route, *frame);
        }
        else {
            view.frames.chains.erase(*route);
        }
        fit(width);
        // The panel around it has to know the new height before it draws, on its own it learns it a round of events later.
        // The layouts in the layout of the page keep the old one until it is activated.
        layout()->activate();
        if (parentWidget() != nullptr) {
            QEvent request(QEvent::LayoutRequest);
            QCoreApplication::sendEvent(parentWidget(), &request);
        }
        Q_EMIT frames_changed(view.frames);
    });
}

void mapped_details::take_map(zone_map* new_map) {
    map = new_map;
    keep_frame(map, {});
    connect(map, &zone_map::zoom_chosen, this, [this](const int zoom) {
        view.zoom = zoom;
        fit(width);
        Q_EMIT zoom_chosen(zoom);
    });
    connect(map, &zone_map::creature_clicked, this, [this](const int creature) { Q_EMIT link_clicked(get_data().get_book().subject_of_creature(creature)); });
}

void mapped_details::add_layer_switches(QBoxLayout* to, zone_map* of, const std::set<map_layer>& shown) {
    auto* boxes = new flow_layout(PART_GAP);
    for (const map_layer layer : {map_layer::gathering, map_layer::large_monsters, map_layer::small_monsters, map_layer::veggie_elder}) {
        auto* box = new QCheckBox(layer_name(layer), this);
        box->setObjectName(QString("zone_layer_%1").arg(static_cast<int>(layer)));
        box->setChecked(shown.contains(layer));
        box->setEnabled(of->has_layer(layer));
        connect(box, &QCheckBox::toggled, this, [this, of, layer](const bool on) {
            of->show_layer(layer, on);
            Q_EMIT layer_switched(layer, on);
        });
        boxes->addWidget(box);
    }
    to->addLayout(boxes);
    to->addSpacing(GAP);
}

std::vector<mapped_details::shown_route> mapped_details::routes_of(const int creature, const int zone, const user_data::rank_filter filter) const {
    const user_data::reference_book& book = get_data().get_book();
    std::vector<shown_route> out;
    std::ranges::transform(book.routes_of(creature, zone, filter), std::back_inserter(out), [creature](const user_data::zone_route& way) { return shown_route{creature, way}; });
    return out;
}

void mapped_details::add_zone_choice(const std::vector<int>& zones, const user_data::reference_subject& subject, const user_data::rank_filter filter) {
    if (zones.empty()) {
        return;
    }
    // the tables above have it all in words
    const auto silence = without_text();
    auto* head = new QHBoxLayout();
    head->setSpacing(PART_GAP);
    add_heading(head, qtTrId("zone.on-the-map"));
    auto* names = new QComboBox(this);
    names->setObjectName("map_zone");
    names->setMaxVisibleItems(ZONES_SHOWN);
    for (const int zone : zones) {
        names->addItem(QString::fromStdString(get_data().get_book().zone(zone).get_name()), zone);
    }
    const int first = view.zone ? std::max(0, names->findData(*view.zone)) : 0;
    names->setCurrentIndex(first);
    head->addWidget(names);
    head->addStretch(1);
    rows()->addSpacing(PART_GAP);
    rows()->addLayout(head);
    rows()->addSpacing(ROW_GAP);
    chosen_place = new QVBoxLayout();
    rows()->addLayout(chosen_place);
    show_zone(zones[static_cast<std::size_t>(first)], subject, filter);
    connect(names, &QComboBox::currentIndexChanged, this, [this, zones, subject, filter](const int row) {
        const int zone = zones.at(static_cast<std::size_t>(row));
        show_zone(zone, subject, filter);
        fit(width);
        Q_EMIT zone_chosen(zone);
    });
}

void mapped_details::show_zone(const int zone, const user_data::reference_subject& subject, const user_data::rank_filter filter) {
    const auto silence = without_text();
    delete chosen_zone;
    chosen_zone = new QWidget(this);
    auto* column = new QVBoxLayout(chosen_zone);
    column->setContentsMargins({});
    column->setSpacing(ROW_GAP);
    const std::optional<int> item = zone_places::item_of(subject);
    const zone_places places(share_data(), zone, item ? zone_places::ranks_of_item(get_data().get_book(), *item, filter) : zone_places::ranks_of(filter), {subject});
    const std::vector<map_mark> all = places.marks();
    std::vector<map_mark> found;
    std::ranges::transform(places.places_of(all, {subject}), std::back_inserter(found), [&all](const std::size_t number) { return all[number]; });
    auto* shown = new zone_map(places.get_zone().get_picture(), found, {.layers = {map_layer::gathering, map_layer::large_monsters, map_layer::small_monsters, map_layer::veggie_elder}, .zoom = view.zoom, .frames = view.frames}, this);
    shown->setObjectName("place_map");
    shown->frame_secret(places.secret_place());
    take_map(shown);
    if (subject.get_kind() == reference_kind::large_monster) {
        const std::vector<shown_route> routes = routes_of(subject.get_id(), zone, filter);
        add_drawn_routes(column, shown, places.get_zone(), routes);
        column->addWidget(shown);
        if (!routes.empty()) {
            column->addSpacing(ROW_GAP);
            column->addWidget(route_cards(places.get_zone(), routes));
        }
    }
    else {
        std::vector<std::size_t> numbers(found.size());
        std::ranges::iota(numbers, std::size_t{0});
        shown->seek(std::move(numbers));
        column->addWidget(shown);
        column->addSpacing(ROW_GAP);
        add_sought_table(column, places, found, {subject});
    }
    // the page of the zone tells the rest of the point
    connect(shown, &zone_map::point_clicked, this, [this, zone] { Q_EMIT link_clicked({reference_kind::zone, zone}); });
    chosen_place->addWidget(chosen_zone);
    chosen_zone->show();
}

QStringList mapped_details::route_names(const user_data::zone_page& zone, const std::vector<shown_route>& routes) const {
    QStringList out;
    for (const shown_route& one : routes) {
        const auto of_same = [&one](const shown_route& other) { return other.creature_id == one.creature_id; };
        const QString name = QString::fromStdString(get_data().get_book().creature(one.creature_id).get_name());
        if (std::ranges::count_if(routes, of_same) == 1) {
            out << name;
            continue;
        }
        const QString from = qtTrId("creature.route-from").arg(name, zone_words::areas(zone, one.way.get_areas()));
        if (std::ranges::count_if(routes, [&](const shown_route& other) { return of_same(other) && other.way.get_areas() == one.way.get_areas(); }) == 1) {
            out << from;
            continue;
        }
        // the ranks, or everywhere it goes when those are the same too
        const bool same_ranks = std::ranges::count_if(routes, [&](const shown_route& other) { return of_same(other) && other.way.get_areas() == one.way.get_areas() && other.way.get_ranks() == one.way.get_ranks(); }) > 1;
        if (same_ranks && one.way.get_route() != nullptr) {
            const auto goes = one.way.get_route()->get_chain() | std::views::transform(&user_data::route_stop::get_area) | std::ranges::to<std::set>();
            out << from + u" ("_s + zone_words::areas(zone, goes) + u")"_s;
            continue;
        }
        QStringList ranks;
        std::ranges::transform(one.way.get_ranks(), std::back_inserter(ranks), rank_words::short_name);
        out << from + u" ("_s + ranks.join(u", "_s) + u")"_s;
    }
    return out;
}

void mapped_details::add_drawn_routes(QBoxLayout* to, zone_map* of, const user_data::zone_page& zone, const std::vector<shown_route>& routes) {
    if (std::ranges::all_of(routes, [](const shown_route& one) { return one.way.get_route() == nullptr; })) {
        return;
    }
    const QStringList names = route_names(zone, routes);
    auto* switches = new flow_layout(PART_GAP);
    std::vector<map_route> drawn;
    for (std::size_t number = 0; number < routes.size(); number++) {
        const auto& [creature, way] = routes[number];
        if (way.get_route() == nullptr) {
            continue;
        }
        const std::size_t place = drawn.size();
        // the others keep their colours when it is simulated
        drawn.push_back(route_drawing::on_map(*way.get_route(), creature, way.get_areas(), number));
        auto* box = new QCheckBox(names.at(static_cast<qsizetype>(number)), this);
        box->setObjectName("route_switch");
        box->setIcon(route_drawing::sign(number, devicePixelRatioF()));
        box->setChecked(true);
        connect(box, &QCheckBox::toggled, of, [of, place](const bool shown) { of->show_route(place, shown); });
        switches->addWidget(box);
    }
    of->show_routes(std::move(drawn), attribute_icon(user_data::weapon_attribute::sleep, *get_data().get_icons()));
    to->addLayout(switches);
    to->addSpacing(GAP);
}

QWidget* mapped_details::route_card(const user_data::zone_page& zone, const shown_route& shown, const std::size_t number) {
    const user_data::creature_route* const route = shown.way.get_route();
    auto* card = new QWidget(this);
    card->setObjectName("route_card");
    auto* parts = new QVBoxLayout(card);
    parts->setContentsMargins(0, 0, 0, 0);
    parts->setSpacing(ROW_GAP);
    const auto add_row = [parts](const std::vector<QWidget*>& of) {
        auto* row = new QHBoxLayout();
        row->setSpacing(ROW_GAP);
        for (QWidget* const one : of) {
            row->addWidget(one);
        }
        row->addStretch(1);
        parts->addLayout(row);
    };
    const auto picture = [this](const QIcon& icon) {
        auto* label = new QLabel(this);
        label->setPixmap(icon.pixmap(QSize(SMALL_ICON, SMALL_ICON), devicePixelRatioF()));
        return label;
    };
    const user_data::reference_subject creature = get_data().get_book().subject_of_creature(shown.creature_id);
    const QString name = QString::fromStdString(get_data().get_book().creature(shown.creature_id).get_name());
    const QString starts = zone_words::areas(zone, shown.way.get_areas());
    auto* monster = new reference_link(get_data(), creature, this);
    connect(monster, &reference_link::clicked, this, &mapped_details::link_clicked);
    std::vector<QWidget*> facts{quiet(qtTrId("creature.starts-in")), text(starts)};
    const user_data::route_sleep& sleep = shown.way.get_sleep();
    const QString sleeps = zone_words::sleeps(zone, sleep);
    auto* between = new QWidget(this);
    between->setFixedWidth(GAP);
    facts.push_back(between);
    if (sleep.does_sleep()) {
        facts.append_range(std::vector<QWidget*>{quiet(qtTrId("creature.sleeps-in")), picture(attribute_icon(user_data::weapon_attribute::sleep, *get_data().get_icons())), text(sleeps)});
    }
    else {
        facts.push_back(quiet(sleeps));
    }
    if (route == nullptr) {
        add_row({monster});
        add_row(facts);
        parts->addWidget(quiet(qtTrId("creature.not-simulated")));
        add_text_line((QStringList() << name << starts << sleeps << qtTrId("creature.not-simulated")).join(u'\t'));
        return card;
    }
    // the sign has the colour on the map
    add_row({picture(route_drawing::sign(number, devicePixelRatioF())), monster});
    add_row(facts);
    auto* chain = new route_chain_view(zone, *route, route_drawing::colour_of(number), this);
    chain->setAccessibleName((QStringList(zone_words::route(zone, *route)) + zone_words::choices(zone, *route)).join(u'\n'));
    const int id = *shown.way.get_ids().begin();
    if (const auto left = view.frames.chains.find(id); left != view.frames.chains.end()) {
        chain->set_frame(left->second);
    }
    keep_frame(chain, id);
    parts->addWidget(chain);
    add_text_line((QStringList() << name << starts << zone_words::route(zone, *route) << sleeps).join(u'\t'));
    return card;
}

QWidget* mapped_details::route_cards(const user_data::zone_page& zone, const std::vector<shown_route>& routes) {
    auto* out = new QWidget(this);
    out->setObjectName("route_cards");
    auto* rows = new QVBoxLayout(out);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(ROW_GAP);
    add_heading(rows, qtTrId("creature.routes"));
    add_text_line(qtTrId("creature.routes"));
    // one under the other, a stretched one would push the next to another row and back
    for (std::size_t number = 0; number < routes.size(); number++) {
        rows->addSpacing(number > 0 ? CARD_GAP - 2 * ROW_GAP : 0);
        rows->addWidget(route_card(zone, routes[number], number));
    }
    return out;
}

void mapped_details::add_sought_table(QBoxLayout* to, const zone_places& places, const std::vector<map_mark>& found, const std::vector<user_data::reference_subject>& sought) {
    const user_data::zone_page& zone = places.get_zone();
    if (found.empty()) {
        to->addWidget(quiet(qtTrId("reference.none-in-rank")));
        add_text_line(qtTrId("reference.none-in-rank"));
        return;
    }
    const auto chance_at = [&](const map_mark& mark, const user_data::reference_subject& one, const guide_rank rank) {
        const std::optional<int> item = zone_places::item_of(one);
        return item && mark.layer == map_layer::gathering ? zone.point(mark.id).chance_of(*item, rank) : 0;
    };
    // a point has a chance in some ranks, a monster stands there in some
    std::set<guide_rank> shown;
    for (const user_data::reference_subject& one : sought) {
        for (const map_mark& mark : found) {
            std::ranges::copy(places.ranks_at(mark, one), std::inserter(shown, shown.end()));
            std::ranges::copy_if(places.get_ranks(), std::inserter(shown, shown.end()), [&](const guide_rank rank) { return chance_at(mark, one, rank) > 0; });
        }
    }
    link_table* table = new_table(2 + static_cast<int>(shown.size()));
    table->setObjectName("sought_places");
    table->set_giving({{1, link_table::LEAST_NAME}});
    if (!shown.empty()) {
        std::vector head{table_cell::quiet({}), table_cell::left_head(qtTrId("table.place"))};
        for (const guide_rank rank : shown) {
            head.push_back(table_cell::head(rank_words::short_name(rank)));
        }
        add_table_head(table, table_kind::sought, std::move(head));
    }
    for (const user_data::reference_subject& one : sought) {
        if (sought.size() > 1) {
            add_table_heading(table, look_of(get_data(), one).get_name());
        }
        bool nowhere = true;
        for (std::size_t number = 0; number < found.size(); number++) {
            const map_mark& mark = found[number];
            if (!places.is_at(mark, one)) {
                continue;
            }
            nowhere = false;
            QString place = zone_words::area_name(zone, mark.area);
            QString numbers = QString::number(number + 1);
            if (mark.layer == map_layer::gathering) {
                place += u", "_s + zone_words::way_name(zone.point(mark.id).get_way());
            }
            else if (mark.layer == map_layer::veggie_elder) {
                // he is in one of his places, they come last
                place += u", "_s + qtTrId("zone.veggie-elder");
                numbers = qtTrId("zone.either").arg(number + 1).arg(found.size());
                number = found.size();
            }
            else if (zone_places::item_of(one)) {
                place += u", "_s + mark.look.get_name();
            }
            std::vector row{table_cell::number(numbers), table_cell::quiet(place)};
            const std::vector<guide_rank> stands = places.ranks_at(mark, one);
            for (const guide_rank rank : shown) {
                const int chance = chance_at(mark, one, rank);
                row.push_back(chance > 0 ? table_cell::number(source_words::chance(chance), chance) : table_cell::number(std::ranges::contains(stands, rank) ? u"✓"_s : QString()));
            }
            add_table_row(table, std::move(row));
        }
        if (nowhere) {
            std::vector row(2 + shown.size(), table_cell::quiet({}));
            row[1] = table_cell::quiet(qtTrId("reference.none-in-rank"));
            add_table_row(table, std::move(row));
        }
    }
    table->finish();
    to->addWidget(table);
}
