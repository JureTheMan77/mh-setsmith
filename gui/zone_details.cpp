#include "zone_details.h"

#include <algorithm>
#include <array>
#include <climits>
#include <iterator>
#include <map>
#include <ranges>
#include <utility>

#include <QAbstractItemView>
#include <QCheckBox>
#include <QCompleter>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QStandardItemModel>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>

#include "flow_layout.h"
#include "link_table.h"
#include "rank_words.h"
#include "ratio_label.h"
#include "reference_thing.h"
#include "source_words.h"
#include "zone_map.h"
#include "zone_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::gather_way;
    using user_data::guide_rank;

    constexpr std::array RANKS{guide_rank::first, guide_rank::low, guide_rank::high, guide_rank::g, guide_rank::treasure, guide_rank::training};

    // the item whose icon the elder has
    const std::string ELDER_ITEM = "VeggieElderTcket";
    constexpr int SOUGHT_ICON = 24;
    constexpr int FIND_WIDTH = 200;
    constexpr int NAMES_SHOWN = 12;
    // of the names that can be looked for
    constexpr int KIND_ROLE = Qt::UserRole + 1;
    constexpr int ID_ROLE = Qt::UserRole + 2;

    // the item that stands for the way
    const std::string& tool_of(const gather_way way) {
        static const std::string herb = "Herb";
        static const std::string pickaxe = "Iron Pickaxe";
        static const std::string net = "Bugnet";
        return way == gather_way::gather ? herb : way == gather_way::mine ? pickaxe : net;
    }

    QString layer_name(const map_layer layer) {
        switch (layer) {
            case map_layer::gathering: return qtTrId("zone.gathering");
            case map_layer::large_monsters: return qtTrId("reference.large-monsters");
            case map_layer::small_monsters: return qtTrId("reference.small-monsters");
            case map_layer::veggie_elder: return qtTrId("zone.veggie-elder");
        }
        return {};
    }
}

zone_details::zone_details(std::shared_ptr<const reference_data> data_arg, const int zone_id, const user_data::rank_filter filter, const zone_view& view, const std::vector<user_data::reference_subject>& sought_arg, QWidget* parent)
    : thing_details(data_arg, {user_data::reference_kind::zone, zone_id}, {}, parent), zone_id(zone_id), zone(get_data().get_book().zone(zone_id)), filter(filter), sought(sought_arg) {
    for (const guide_rank rank : RANKS) {
        const std::vector<user_data::gather_share> shares = zone.shares_in(rank);
        // the first quests of the guild mostly give what the low rank does
        if (user_data::shows(filter, rank) && !shares.empty() && !(rank == guide_rank::first && shares == zone.shares_in(guide_rank::low))) {
            ranks.push_back(rank);
        }
    }
    top.emplace(rows());
    top->get_left()->addSpacing(PART_GAP);
    add_map(view);
    add_creatures(true);
    add_creatures(false);
    top->get_right()->addStretch(1);
    add_gathering_part();
    add_other_quests();
    add_quests();
    add_veggie_elder();
    rows()->addStretch(1);
    end_text();
}

std::vector<const user_data::zone_creature*> zone_details::shown_creatures(const bool large) const {
    std::vector<const user_data::zone_creature*> out;
    for (const user_data::zone_creature& one : zone.get_creatures()) {
        if (user_data::shows(filter, one.get_rank()) && get_data().get_book().creature(one.get_creature_id()).is_large() == large) {
            out.push_back(&one);
        }
    }
    return out;
}

std::vector<map_mark> zone_details::marks() const {
    std::vector<map_mark> out;
    // first, the points near him move aside
    const auto& elders = get_data().get_book().get_vendors().get_veggie_spots();
    if (const auto places = elders.find(zone_id); places != elders.end()) {
        const int ticket = get_data().get_game().find_item(ELDER_ITEM).value_or(0);
        const sheet_part where({}, {sheet_line(std::nullopt, zone_words::area_name(zone, places->second.front().get_area())), sheet_line(std::nullopt, qtTrId("zone.one-of-places"))});
        for (int number = 0; const user_data::veggie_spot& one : places->second) {
            out.push_back({map_layer::veggie_elder, number++, one.get_area(), {one.get_spot().get_x(), one.get_spot().get_y()}, thing_look(get_data().get_game(), get_data().get_icons(), ticket),
                           shown_sheet({sheet_line(ticket, qtTrId("zone.veggie-elder"))}, {where})});
        }
    }
    for (const user_data::gather_point& point : zone.get_points()) {
        const bool shown = std::ranges::any_of(point.get_lists() | std::views::keys, [this](const guide_rank rank) { return user_data::shows(filter, rank); });
        if (!shown) {
            continue;
        }
        const int tool = get_data().get_game().find_item(tool_of(point.get_way())).value_or(0);
        out.push_back({map_layer::gathering, point.get_id(), point.get_area(), {point.get_spot().get_x(), point.get_spot().get_y()}, thing_look(get_data().get_game(), get_data().get_icons(), tool), sheet_of(point, tool)});
    }
    const QRectF frame(0, 0, zone.get_picture().get_width(), zone.get_picture().get_height());
    for (const bool large : {true, false}) {
        std::set<std::pair<int, int>> seen;
        for (const user_data::zone_creature* one : shown_creatures(large)) {
            // the ranks have it in the same place or near it
            const user_data::picture_spot& spot = one->get_spot();
            // some come from outside of the picture
            if (!frame.contains(QPointF(spot.get_x(), spot.get_y())) || !seen.emplace(one->get_creature_id(), one->get_area()).second) {
                continue;
            }
            const thing_look look = look_of(get_data(), get_data().get_book().subject_of_creature(one->get_creature_id()));
            out.push_back({large ? map_layer::large_monsters : map_layer::small_monsters, one->get_creature_id(), one->get_area(), {spot.get_x(), spot.get_y()}, look,
                           shown_sheet({sheet_line(std::nullopt, look.get_name())}, {sheet_part({}, {sheet_line(std::nullopt, qtTrId("zone.starts-in").arg(zone_words::area_name(zone, one->get_area())))})})});
        }
    }
    return out;
}

QRectF zone_details::secret_place() const {
    QRectF out;
    const auto widen = [&](const int area, const user_data::picture_spot& spot) {
        if (!zone.label_of(area)) {
            // united leaves out a place without a size
            out = out.united(QRectF(spot.get_x() - 1, spot.get_y() - 1, 2, 2));
        }
    };
    for (const user_data::gather_point& point : zone.get_points()) {
        widen(point.get_area(), point.get_spot());
    }
    for (const user_data::zone_creature& one : zone.get_creatures()) {
        widen(one.get_area(), one.get_spot());
    }
    return out;
}

std::optional<int> zone_details::item_of(const user_data::reference_subject& subject) {
    const std::optional<shown_thing> thing = thing_of(subject);
    const int* item = thing ? std::get_if<int>(&*thing) : nullptr;
    return item != nullptr ? std::optional(*item) : std::nullopt;
}

shown_sheet zone_details::sheet_of(const user_data::gather_point& point, const int tool) const {
    std::vector<sheet_part> parts;
    std::vector<guide_rank> told;
    for (const guide_rank rank : ranks) {
        const auto list = point.get_lists().find(rank);
        if (list == point.get_lists().end() || std::ranges::contains(told, rank)) {
            continue;
        }
        QStringList names;
        for (const guide_rank other : ranks) {
            if (const auto same = point.get_lists().find(other); same != point.get_lists().end() && same->second == list->second) {
                names << rank_words::rank_name(other);
                told.push_back(other);
            }
        }
        std::vector<sheet_line> lines;
        for (const user_data::chance_row& row : list->second) {
            const int item = row.get_item_id();
            lines.emplace_back(item, QString::fromStdString(get_data().get_game().get_item_names().at(item)), source_words::chance(row.get_chance()), std::ranges::contains(sought, std::optional(item), &item_of) ? sheet_tone::good : sheet_tone::plain);
        }
        parts.emplace_back(names.join(u", "_s), std::move(lines));
    }
    return {{sheet_line(tool, zone_words::area_name(zone, point.get_area()) + u", "_s + zone_words::way_name(point.get_way()))}, std::move(parts)};
}

std::map<int, int> zone_details::trades_for(const int item) const {
    using user_data::vendor_book;
    const vendor_book& vendors = get_data().get_book().get_vendors();
    std::map<int, int> out;
    const auto trades = vendors.get_veggie_trades().find(zone_id);
    if (trades == vendors.get_veggie_trades().end()) {
        return out;
    }
    for (const user_data::veggie_trade& trade : trades->second) {
        const int chance = (trade.get_first_id() == item ? 100 - vendor_book::SECOND_CHANCE : 0) + (trade.get_second_id() == item ? vendor_book::SECOND_CHANCE : 0);
        if (chance > 0) {
            // his list has everything he takes once
            out.emplace(trade.get_given_id(), chance);
        }
    }
    for (const user_data::chance_row& gift : vendors.get_veggie_gifts()) {
        if (gift.get_item_id() == item) {
            out[0] += gift.get_chance();
        }
    }
    return out;
}

bool zone_details::is_at(const map_mark& mark, const user_data::reference_subject& subject) const {
    const std::optional<int> item = item_of(subject);
    switch (mark.layer) {
        case map_layer::gathering: return item && std::ranges::any_of(ranks, [&](const guide_rank rank) { return zone.point(mark.id).chance_of(*item, rank) > 0; });
        case map_layer::veggie_elder: return item && !trades_for(*item).empty();
        case map_layer::large_monsters:
        case map_layer::small_monsters: return !item && get_data().get_book().subject_of_creature(mark.id) == subject;
    }
    return false;
}

std::vector<std::size_t> zone_details::sought_of(const std::vector<map_mark>& all) const {
    std::vector<std::size_t> out;
    for (std::size_t number = 0; number < all.size(); number++) {
        if (std::ranges::any_of(sought, [&](const user_data::reference_subject& one) { return is_at(all[number], one); })) {
            out.push_back(number);
        }
    }
    // the elder after the points, the secret area after the others
    std::ranges::stable_sort(out, {}, [&](const std::size_t number) { return std::pair(all[number].layer == map_layer::veggie_elder, zone.label_of(all[number].area).value_or(INT_MAX)); });
    return out;
}

void zone_details::add_sought_head() {
    auto* head = new flow_layout(PART_GAP);
    for (const user_data::reference_subject& one : sought) {
        const thing_look look = look_of(get_data(), one);
        auto* chip = new QWidget(this);
        chip->setObjectName("sought_chip");
        auto* row = new QHBoxLayout(chip);
        row->setContentsMargins({});
        row->setSpacing(GAP);
        add_heading(row, look.get_name());
        if (look.has_icon()) {
            row->insertWidget(0, new ratio_label([look](const qreal ratio) { return look.draw(SOUGHT_ICON, ratio); }, SOUGHT_ICON, this));
        }
        auto* remove = new QToolButton(chip);
        remove->setObjectName("sought_remove");
        remove->setText(u"✕"_s);
        remove->setToolTip(qtTrId("common.remove"));
        remove->setAutoRaise(true);
        connect(remove, &QToolButton::clicked, this, [this, one] { toggle_sought(one); });
        row->addWidget(remove);
        head->addWidget(chip);
        add_text_line(look.get_name());
    }
    auto* whole = new QToolButton(this);
    whole->setObjectName("whole_zone");
    whole->setText(qtTrId("zone.whole-zone"));
    connect(whole, &QToolButton::clicked, this, [this] { Q_EMIT link_clicked({user_data::reference_kind::zone, zone_id}); });
    head->addWidget(whole);
    top->get_left()->addLayout(head);
    top->get_left()->addSpacing(GAP);
}

void zone_details::add_sought_table(const std::vector<map_mark>& found) {
    top->get_left()->addSpacing(GAP);
    if (found.empty()) {
        top->get_left()->addWidget(quiet(qtTrId("reference.none-in-rank")));
        add_text_line(qtTrId("reference.none-in-rank"));
        return;
    }
    const auto chance_at = [&](const map_mark& mark, const user_data::reference_subject& one, const guide_rank rank) {
        const std::optional<int> item = item_of(one);
        return item && mark.layer == map_layer::gathering ? zone.point(mark.id).chance_of(*item, rank) : 0;
    };
    std::vector<guide_rank> shown;
    std::ranges::copy_if(ranks, std::back_inserter(shown), [&](const guide_rank rank) {
        return std::ranges::any_of(sought, [&](const user_data::reference_subject& one) { return std::ranges::any_of(found, [&](const map_mark& mark) { return chance_at(mark, one, rank) > 0; }); });
    });
    link_table* table = new_table(2 + static_cast<int>(shown.size()));
    table->setObjectName("sought_places");
    table->set_giving({{1, link_table::LEAST_NAME}});
    if (!shown.empty()) {
        std::vector head{table_cell::quiet({}), table_cell::quiet({})};
        for (const guide_rank rank : shown) {
            head.push_back(table_cell::head(rank_words::short_name(rank)));
        }
        add_table_row(table, std::move(head));
    }
    for (const user_data::reference_subject& one : sought) {
        if (sought.size() > 1) {
            add_table_heading(table, look_of(get_data(), one).get_name());
        }
        bool nowhere = true;
        for (std::size_t number = 0; number < found.size(); number++) {
            const map_mark& mark = found[number];
            if (!is_at(mark, one)) {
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
            std::vector row{table_cell::number(numbers), table_cell::quiet(place)};
            for (const guide_rank rank : shown) {
                const int chance = chance_at(mark, one, rank);
                row.push_back(table_cell::number(chance > 0 ? source_words::chance(chance) : QString()));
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
    top->get_left()->addWidget(table);
    add_sought_trades();
}

void zone_details::add_sought_trades() {
    link_table* traded = finding_table(2);
    traded->setObjectName("sought_trades");
    for (const user_data::reference_subject& one : sought) {
        const std::optional<int> item = item_of(one);
        const std::map<int, int> trades = item ? trades_for(*item) : std::map<int, int>();
        if (trades.empty()) {
            continue;
        }
        add_table_heading(traded, sought.size() > 1 ? qtTrId("zone.veggie-elder") + u": "_s + look_of(get_data(), one).get_name() : qtTrId("zone.veggie-elder"));
        for (const auto& [given, chance] : trades) {
            add_table_row(traded, {given == 0 ? table_cell::quiet(qtTrId("zone.no-trade")) : item_cell(given), table_cell::number(source_words::chance(chance))});
        }
    }
    if (traded->get_rows().rowCount() == 0) {
        delete traded;
        return;
    }
    traded->finish();
    top->get_left()->addSpacing(PART_GAP);
    top->get_left()->addWidget(traded);
}

namespace {
    // the whole name, then one that begins so, then any
    QModelIndex closest(const QAbstractItemModel& names, const QString& words) {
        for (const Qt::MatchFlag way : {Qt::MatchFixedString, Qt::MatchStartsWith}) {
            if (const QModelIndexList found = names.match(names.index(0, 0), Qt::DisplayRole, words, 1, way); !found.isEmpty()) {
                return found.front();
            }
        }
        return names.index(0, 0);
    }
}

std::map<QString, user_data::reference_subject> zone_details::names_to_find(const std::vector<map_mark>& all) const {
    std::map<QString, user_data::reference_subject> named;
    const auto add_item = [&](const int item) {
        if (const std::optional<user_data::reference_subject> subject = get_data().get_catalog().of_item(item)) {
            named.emplace(name_of(item), *subject);
        }
    };
    for (const user_data::gather_point& point : zone.get_points()) {
        for (const guide_rank rank : ranks) {
            if (const auto list = point.get_lists().find(rank); list != point.get_lists().end()) {
                std::ranges::for_each(list->second, add_item, &user_data::chance_row::get_item_id);
            }
        }
    }
    const user_data::vendor_book& vendors = get_data().get_book().get_vendors();
    if (const auto trades = vendors.get_veggie_trades().find(zone_id); trades != vendors.get_veggie_trades().end()) {
        std::ranges::for_each(trades->second, add_item, &user_data::veggie_trade::get_first_id);
        std::ranges::for_each(trades->second, add_item, &user_data::veggie_trade::get_second_id);
        std::ranges::for_each(vendors.get_veggie_gifts(), add_item, &user_data::chance_row::get_item_id);
    }
    for (const map_mark& mark : all) {
        if (mark.layer == map_layer::large_monsters || mark.layer == map_layer::small_monsters) {
            named.emplace(mark.look.get_name(), get_data().get_book().subject_of_creature(mark.id));
        }
    }
    return named;
}

link_table* zone_details::finding_table(const int columns) {
    link_table* table = new_table(columns);
    table->set_finding(findable, {sought.begin(), sought.end()});
    connect(table, &link_table::find_clicked, this, &zone_details::toggle_sought);
    return table;
}

void zone_details::change_sought(std::vector<user_data::reference_subject> wanted) {
    // Enter in the list of names comes from the field too
    if (!std::exchange(leaving, true)) {
        // the names are filtered again before the panel is done with the field
        QMetaObject::invokeMethod(this, [this, wanted = std::move(wanted)] { Q_EMIT sought_changed(wanted); }, Qt::QueuedConnection);
    }
}

void zone_details::toggle_sought(const user_data::reference_subject& subject) {
    std::vector<user_data::reference_subject> wanted = sought;
    if (std::erase(wanted, subject) == 0) {
        wanted.push_back(subject);
    }
    change_sought(std::move(wanted));
}

void zone_details::seek(const QModelIndex& index) {
    if (!index.isValid()) {
        return;
    }
    const user_data::reference_subject one(static_cast<user_data::reference_kind>(index.data(KIND_ROLE).toInt()), index.data(ID_ROLE).toInt());
    std::vector<user_data::reference_subject> wanted = sought;
    if (!std::ranges::contains(wanted, one)) {
        wanted.push_back(one);
    }
    typed = true;
    change_sought(std::move(wanted));
}

void zone_details::go_on_finding() {
    find->setFocus();
}

void zone_details::add_finder(const std::map<QString, user_data::reference_subject>& names_of_all) {
    auto* row = new QHBoxLayout();
    row->setSpacing(GAP);
    find = new QLineEdit(this);
    find->setObjectName("zone_find");
    find->setPlaceholderText(qtTrId("zone.find"));
    find->setClearButtonEnabled(true);
    find->setFixedWidth(FIND_WIDTH);
    auto* names = new QCompleter(find);
    auto* offered = new QStandardItemModel(names);
    for (const auto& [name, subject] : names_of_all) {
        auto* one = new QStandardItem(name);
        if (const thing_look look = look_of(get_data(), subject); look.has_icon()) {
            one->setIcon(QIcon(look.draw(link_table::ICON_SIZE, devicePixelRatioF())));
        }
        one->setData(static_cast<int>(subject.get_kind()), KIND_ROLE);
        one->setData(subject.get_id(), ID_ROLE);
        offered->appendRow(one);
    }
    names->setModel(offered);
    names->setCaseSensitivity(Qt::CaseInsensitive);
    names->setFilterMode(Qt::MatchContains);
    names->setMaxVisibleItems(NAMES_SHOWN);
    find->setCompleter(names);
    connect(names, qOverload<const QModelIndex&>(&QCompleter::activated), this, &zone_details::seek);
    connect(find, &QLineEdit::returnPressed, this, [this, names] {
        if (!find->text().trimmed().isEmpty()) {
            names->setCompletionPrefix(find->text().trimmed());
            seek(closest(*names->completionModel(), find->text().trimmed()));
        }
    });
    row->addWidget(find);
    QWidget* nothing = quiet(qtTrId("reference.nothing"));
    nothing->setObjectName("zone_find_nothing");
    nothing->hide();
    // the list filters itself, a second time here would move the row away under a click
    connect(find, &QLineEdit::textChanged, this, [names, nothing](const QString& words) {
        const QAbstractItemModel& all_names = *names->model();
        nothing->setVisible(!words.trimmed().isEmpty() && all_names.match(all_names.index(0, 0), Qt::DisplayRole, words.trimmed(), 1, Qt::MatchContains).isEmpty());
    });
    row->addWidget(nothing);
    row->addStretch(1);
    top->get_left()->addLayout(row);
    top->get_left()->addSpacing(GAP);
}

void zone_details::add_zoom() {
    auto* row = new QHBoxLayout();
    row->setSpacing(GAP);
    const auto step = [&](const char* name, const char* icon, const QString& sign, const QString& tip, const bool near) {
        auto* button = new QToolButton(this);
        button->setObjectName(name);
        button->setIcon(QIcon::fromTheme(icon));
        if (button->icon().isNull()) {
            button->setText(sign);
        }
        button->setToolTip(tip);
        connect(button, &QToolButton::clicked, this, [this, near] { map->step_zoom(near, QRectF(map->rect()).center()); });
        row->addWidget(button);
        return button;
    };
    farther = step("zoom_out", "zoom-out", u"−"_s, qtTrId("zone.zoom-out"), false);
    nearer = step("zoom_in", "zoom-in", u"+"_s, qtTrId("zone.zoom-in"), true);
    QWidget* told = quiet(qtTrId("zone.zoom-wheel"));
    told->setObjectName("zoom_told");
    row->addWidget(told);
    row->addStretch(1);
    top->get_left()->addLayout(row);
    top->get_left()->addSpacing(GAP);
}

void zone_details::add_map(zone_view view) {
    std::vector<map_mark> all = marks();
    const std::map<QString, user_data::reference_subject> names = names_to_find(all);
    std::ranges::copy(names | std::views::values, std::inserter(findable, findable.end()));
    // some monsters come from outside of the picture
    std::erase_if(sought, [&](const user_data::reference_subject& one) { return !item_of(one) && std::ranges::none_of(all, [&](const map_mark& mark) { return is_at(mark, one); }); });
    std::vector<std::size_t> wanted = sought_of(all);
    std::vector<map_mark> found;
    for (const std::size_t number : wanted) {
        found.push_back(all[number]);
        // for this page only
        view.layers.insert(all[number].layer);
    }
    add_finder(names);
    if (!sought.empty()) {
        add_sought_head();
    }
    auto* boxes = new flow_layout(PART_GAP);
    std::vector<QCheckBox*> switches;
    for (const map_layer layer : {map_layer::gathering, map_layer::large_monsters, map_layer::small_monsters, map_layer::veggie_elder}) {
        auto* box = new QCheckBox(layer_name(layer), this);
        box->setObjectName(QString("zone_layer_%1").arg(static_cast<int>(layer)));
        box->setChecked(view.layers.contains(layer));
        box->setEnabled(std::ranges::contains(all, layer, &map_mark::layer));
        boxes->addWidget(box);
        switches.push_back(box);
    }
    top->get_left()->addLayout(boxes);
    top->get_left()->addSpacing(GAP);
    add_zoom();
    map = new zone_map(zone.get_picture(), std::move(all), view, this);
    map->frame_secret(secret_place());
    map->setObjectName("zone_map");
    map->seek(std::move(wanted));
    top->get_left()->addWidget(map);
    if (!sought.empty()) {
        add_sought_table(found);
    }
    point_place = new QVBoxLayout();
    top->get_left()->addLayout(point_place);
    top->get_left()->addStretch(1);
    for (std::size_t number = 0; number < switches.size(); number++) {
        connect(switches[number], &QCheckBox::toggled, this, [this, layer = static_cast<map_layer>(number)](const bool shown) {
            map->show_layer(layer, shown);
            Q_EMIT layer_switched(layer, shown);
        });
    }
    connect(map, &zone_map::zoom_chosen, this, [this](const int zoom) {
        fit(width);
        Q_EMIT zoom_chosen(zoom);
    });
    connect(map, &zone_map::point_clicked, this, &zone_details::tell_point);
    connect(map, &zone_map::creature_clicked, this, [this](const int creature) { Q_EMIT link_clicked(get_data().get_book().subject_of_creature(creature)); });
}

void zone_details::add_creatures(const bool large) {
    std::map<int, std::set<int>> areas;
    for (const user_data::zone_creature* one : shown_creatures(large)) {
        areas[one->get_creature_id()].insert(one->get_area());
    }
    if (areas.empty()) {
        return;
    }
    const user_data::reference_book& book = get_data().get_book();
    std::vector<int> named;
    std::ranges::copy(areas | std::views::keys, std::back_inserter(named));
    std::ranges::sort(named, {}, [&book](const int id) { return book.creature(id).get_name(); });
    link_table* table = finding_table(2);
    table->setObjectName(large ? "zone_large" : "zone_small");
    add_table_heading(table, qtTrId("reference.hits").arg(layer_name(large ? map_layer::large_monsters : map_layer::small_monsters)).arg(named.size()));
    for (const int id : named) {
        add_table_row(table, {table_cell::link(QString::fromStdString(book.creature(id).get_name()), book.subject_of_creature(id)), table_cell::quiet(zone_words::areas(zone, areas.at(id)))});
    }
    table->finish();
    top->get_right()->addSpacing(PART_GAP);
    top->get_right()->addWidget(table);
}

void zone_details::add_gathering_part() {
    if (zone.get_points().empty()) {
        return;
    }
    auto* head = new QHBoxLayout();
    head->setSpacing(PART_GAP);
    add_heading(head, {});
    gathering_heading = static_cast<QLabel*>(head->itemAt(head->count() - 1)->widget());
    gathering_heading->setObjectName("gathering_heading");
    all_areas = new QToolButton(this);
    all_areas->setObjectName("all_areas");
    all_areas->setText(qtTrId("zone.all-areas"));
    connect(all_areas, &QToolButton::clicked, this, [this] { fill_gathering(std::nullopt); });
    head->addWidget(all_areas);
    head->addStretch(1);
    rows()->addSpacing(PART_GAP);
    rows()->addLayout(head);
    add_text_line(qtTrId("zone.gathering"));
    gathering_place = new QVBoxLayout();
    rows()->addLayout(gathering_place);
    if (ranks.empty()) {
        gathering_heading->setText(qtTrId("zone.gathering"));
        all_areas->hide();
        gathering_place->addWidget(quiet(qtTrId("reference.none-in-rank")));
        add_text_line(qtTrId("reference.none-in-rank"));
        return;
    }
    fill_gathering(std::nullopt);
}

void zone_details::fill_gathering(const std::optional<int> area) {
    const QString name = area ? zone_words::area_name(zone, *area) : QString();
    gathering_heading->setText(name.isEmpty() ? qtTrId("zone.gathering") : qtTrId("zone.gathering-in").arg(name));
    all_areas->setVisible(area.has_value());
    if (gathering != nullptr) {
        gathering->hide();
        gathering->deleteLater();
    }
    std::vector<gather_column> columns;
    for (const guide_rank rank : ranks) {
        columns.push_back({rank_words::short_name(rank), zone.shares_in(rank)});
    }
    gathering = finding_table(2 + static_cast<int>(columns.size()));
    gathering->setObjectName("gathering");
    add_gathering(gathering, zone, columns, area);
    gathering->finish();
    gathering_place->addWidget(gathering);
    // a hidden one has no place yet
    gathering->show();
}

void zone_details::tell_point(const int point_id) {
    const user_data::gather_point& point = zone.point(point_id);
    map->choose(point_id);
    if (point_told != nullptr) {
        point_told->hide();
        point_told->deleteLater();
    }
    point_told = new QWidget(this);
    point_told->setObjectName("point_told");
    auto* column = new QVBoxLayout(point_told);
    column->setContentsMargins({});
    column->setSpacing(ROW_GAP);
    auto* head = new QHBoxLayout();
    head->setSpacing(PART_GAP);
    add_heading(head, zone_words::area_name(zone, point.get_area()) + u", "_s + zone_words::way_name(point.get_way()));
    auto* whole = new QToolButton(point_told);
    whole->setObjectName("whole_area");
    whole->setText(qtTrId("zone.whole-area"));
    connect(whole, &QToolButton::clicked, this, [this, area = point.get_area()] {
        fill_gathering(area);
        Q_EMIT part_wanted(gathering);
        // more than the panel holds is read from its start
        Q_EMIT part_wanted(gathering_heading);
    });
    head->addWidget(whole);
    head->addStretch(1);
    column->addSpacing(PART_GAP);
    column->addLayout(head);
    std::vector<const std::vector<user_data::chance_row>*> lists;
    std::vector head_row{table_cell::quiet({})};
    std::map<int, std::vector<int>> chances;
    for (const guide_rank rank : ranks) {
        const auto list = point.get_lists().find(rank);
        if (list == point.get_lists().end()) {
            continue;
        }
        head_row.push_back(table_cell::head(rank_words::short_name(rank)));
        lists.push_back(&list->second);
    }
    for (std::size_t number = 0; number < lists.size(); number++) {
        int left = 100;
        for (const user_data::chance_row& row : *lists[number]) {
            std::vector<int>& of_item = chances[row.get_item_id()];
            of_item.resize(lists.size());
            of_item[number] += row.get_chance();
            left -= row.get_chance();
        }
        if (left > 0) {
            // after every item
            std::vector<int>& nothing = chances[INT_MAX];
            nothing.resize(lists.size());
            nothing[number] = left;
        }
    }
    link_table* table = finding_table(1 + static_cast<int>(lists.size()));
    table->setObjectName("point_items");
    add_table_row(table, std::move(head_row));
    for (auto& [item, of_item] : chances) {
        of_item.resize(lists.size());
        std::vector row{item == INT_MAX ? table_cell::quiet(qtTrId("zone.nothing")) : item_cell(item)};
        for (const int chance : of_item) {
            row.push_back(table_cell::number(chance > 0 ? source_words::chance(chance) : QString()));
        }
        add_table_row(table, std::move(row));
    }
    table->finish();
    column->addWidget(table);
    point_place->addWidget(point_told);
    point_told->show();
}

// the quests whose points give something else
void zone_details::add_other_quests() {
    std::vector<const user_data::quest_page*> others;
    for (const int id : zone.get_quests()) {
        const user_data::quest_page& quest = get_data().get_book().quest(id);
        if (!quest.get_changes().empty() && user_data::shows(filter, quest.get_sign().get_rank())) {
            others.push_back(&quest);
        }
    }
    if (others.empty()) {
        return;
    }
    link_table* table = new_table(2);
    add_table_heading(table, qtTrId("zone.different-in"));
    for (const user_data::quest_page* quest : others) {
        add_table_row(table, {table_cell::link(QString::fromStdString(quest->get_texts().get_name()), {user_data::reference_kind::quest, quest->get_id()}), table_cell::quiet(rank_words::place(quest->get_sign()))});
    }
    table->finish();
    rows()->addSpacing(PART_GAP);
    rows()->addWidget(table);
}

void zone_details::add_quests() {
    std::vector<const user_data::quest_page*> shown;
    for (const int id : zone.get_quests()) {
        if (const user_data::quest_page& quest = get_data().get_book().quest(id); user_data::shows(filter, quest.get_sign().get_rank())) {
            shown.push_back(&quest);
        }
    }
    link_table* table = new_table(2);
    add_table_heading(table, shown.empty() ? qtTrId("reference.quests") : qtTrId("reference.hits").arg(qtTrId("reference.quests")).arg(shown.size()));
    for (const user_data::quest_page* quest : shown) {
        add_table_row(table, {table_cell::link(QString::fromStdString(quest->get_texts().get_name()), {user_data::reference_kind::quest, quest->get_id()}), table_cell::quiet(rank_words::place(quest->get_sign()))});
    }
    if (shown.empty()) {
        add_table_row(table, {table_cell::quiet(qtTrId("reference.none-in-rank")), table_cell::quiet({})});
    }
    table->finish();
    rows()->addSpacing(PART_GAP);
    rows()->addWidget(table);
}

void zone_details::add_veggie_elder() {
    using user_data::vendor_book;
    const vendor_book& vendors = get_data().get_book().get_vendors();
    const auto trades = vendors.get_veggie_trades().find(zone_id);
    if (trades == vendors.get_veggie_trades().end()) {
        return;
    }
    veggie_elder.emplace(rows());
    link_table* traded = finding_table(4);
    traded->setObjectName("veggie_trades");
    traded->set_giving({{3, link_table::LEAST_NAME}, {2, link_table::LEAST_NAME}, {0, link_table::LEAST_NAME}});
    add_table_heading(traded, qtTrId("zone.veggie-trades").arg(zone_words::area_name(zone, vendors.get_veggie_spots().at(zone_id).front().get_area())));
    add_table_row(traded, {table_cell::quiet(qtTrId("zone.veggie-give")), table_cell::quiet({}), table_cell::quiet(qtTrId("zone.veggie-get").arg(source_words::chance(100 - vendor_book::SECOND_CHANCE))),
                           table_cell::quiet(qtTrId("zone.veggie-or").arg(source_words::chance(vendor_book::SECOND_CHANCE)))});
    for (const user_data::veggie_trade& trade : trades->second) {
        add_table_row(traded, {item_cell(trade.get_given_id()), table_cell::quiet(u"→"_s), item_cell(trade.get_first_id()), item_cell(trade.get_second_id())});
    }
    traded->finish();
    link_table* given = finding_table(2);
    given->setObjectName("veggie_gifts");
    add_table_heading(given, qtTrId("zone.veggie-gifts"));
    for (const user_data::chance_row& gift : vendors.get_veggie_gifts()) {
        add_table_row(given, {item_cell(gift.get_item_id()), table_cell::number(source_words::chance(gift.get_chance()))});
    }
    given->finish();
    for (const auto& [column, table] : {std::pair(veggie_elder->get_left(), traded), std::pair(veggie_elder->get_right(), given)}) {
        column->addSpacing(PART_GAP);
        column->addWidget(table);
        column->addStretch(1);
    }
}

void zone_details::fit(const int new_width) {
    width = new_width;
    const QMargins edges = rows()->contentsMargins();
    const int room = width - edges.left() - edges.right();
    map->fit(room);
    nearer->setEnabled(map->can_step(true));
    farther->setEnabled(map->can_step(false));
    column_pair::fit({&*top, 1}, room);
    if (veggie_elder) {
        column_pair::fit({&*veggie_elder, 1}, room);
    }
}
