#include "reference_panel.h"

#include <algorithm>
#include <utility>

#include <QLayout>
#include <QScrollBar>

#include "creature_details.h"
#include "gear_details.h"
#include "item_details.h"
#include "mapped_details.h"
#include "quest_details.h"
#include "reference_thing.h"
#include "vendor_details.h"
#include "zone_details.h"

reference_panel::reference_panel(QWidget* parent) : QScrollArea(parent) {
    setWidgetResizable(true);
}

void reference_panel::set_data(std::shared_ptr<const reference_data> new_data) {
    if (QWidget* old = takeWidget()) {
        old->deleteLater();
    }
    details = nullptr;
    shown.reset();
    data = std::move(new_data);
}

void reference_panel::set_filter(const user_data::rank_filter new_filter) {
    if (filter == new_filter) {
        return;
    }
    filter = new_filter;
    show_again();
}

void reference_panel::set_cleared(std::set<int> bits) {
    cleared = std::move(bits);
    if (shown && shown->get_kind() == user_data::reference_kind::quest) {
        show_again();
    }
}

void reference_panel::take_new_routes(const std::set<int>& creatures) {
    if (!shown) {
        return;
    }
    const auto is_new = [&](const user_data::reference_subject& one) { return one.get_kind() == user_data::reference_kind::large_monster && creatures.contains(one.get_id()); };
    const bool in_quest = shown->get_kind() == user_data::reference_kind::quest
                          && std::ranges::any_of(data->get_book().quest(shown->get_id()).get_creatures(), [&](const user_data::quest_creature& one) { return creatures.contains(one.get_creature_id()) && !one.get_routes().empty(); });
    if (in_quest || is_new(*shown) || std::ranges::any_of(sought, is_new)) {
        show_again();
    }
}

void reference_panel::show_again() {
    if (shown) {
        const user_data::reference_subject subject = *shown;
        show_subject(subject, filter, scroll(), std::vector(sought));
    }
}

void reference_panel::show_subject(const user_data::reference_subject& subject, const user_data::rank_filter new_filter, const int scroll, const std::vector<user_data::reference_subject>& new_sought) {
    filter = new_filter;
    sought = new_sought;
    if (data == nullptr) {
        return;
    }
    // the next name can be typed at once
    const auto* old_zone = qobject_cast<const zone_details*>(details);
    const bool typing = old_zone != nullptr && shown == subject && old_zone->is_finding();
    // a link that was clicked is a part of the old one
    if (QWidget* old = takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    shown = subject;
    const std::optional<shown_thing> thing = thing_of(subject);
    if (!thing && subject.get_kind() == user_data::reference_kind::quest) {
        details = new quest_details(data, subject.get_id(), cleared, nullptr, view);
    }
    else if (!thing && subject.get_kind() == user_data::reference_kind::zone) {
        auto* zone = new zone_details(data, subject.get_id(), filter, view, sought, nullptr);
        connect(zone, &zone_details::sought_changed, this, [this, subject](const std::vector<user_data::reference_subject>& wanted) { Q_EMIT sought_changed(subject, wanted); });
        connect(zone, &zone_details::layer_switched, this, [this](const map_layer layer, const bool on) {
            if (on) {
                view.layers.insert(layer);
            }
            else {
                view.layers.erase(layer);
            }
        });
        connect(zone, &zone_details::part_wanted, this, [this](QWidget* part) {
            // it is new, the panel does not know its place yet
            details->layout()->activate();
            details->adjustSize();
            ensureWidgetVisible(part, 0, 0);
        });
        details = zone;
    }
    else if (!thing && subject.get_kind() == user_data::reference_kind::vendor) {
        auto* vendor = new vendor_details(data, static_cast<user_data::vendor>(subject.get_id()), choices, nullptr);
        connect(vendor, &vendor_details::choices_changed, this, [this](const vendor_choices& changed) { choices = changed; });
        details = vendor;
    }
    else if (!thing) {
        details = new creature_details(data, subject.get_id(), filter, nullptr, view);
    }
    else if (const int* item = std::get_if<int>(&*thing)) {
        details = new item_details(data, *item, filter, nullptr, view);
    }
    else {
        details = new gear_details(data, subject, std::get<user_data::gear_ref>(*thing), filter, nullptr);
    }
    if (const auto* mapped = qobject_cast<const mapped_details*>(details)) {
        connect(mapped, &mapped_details::zoom_chosen, this, [this](const int zoom) { view.zoom = zoom; });
        connect(mapped, &mapped_details::frames_changed, this, [this](const zone_frames& frames) { view.frames = frames; });
        connect(mapped, &mapped_details::zone_chosen, this, [this](const int zone) { view.zone = zone; });
    }
    details->set_orders(orders);
    connect(details, &thing_details::orders_changed, this, [this](const table_orders& changed) { orders = changed; });
    connect(details, &thing_details::link_clicked, this, &reference_panel::link_clicked);
    details->fit(viewport()->width());
    setWidget(details);
    details->layout()->activate();
    verticalScrollBar()->setValue(scroll);
    if (typing) {
        static_cast<zone_details*>(details)->go_on_finding();
    }
}

void reference_panel::resizeEvent(QResizeEvent* event) {
    if (details != nullptr) {
        details->fit(viewport()->width());
        // the area asks for the width of the page next
        details->layout()->activate();
    }
    QScrollArea::resizeEvent(event);
}

int reference_panel::scroll() const {
    return verticalScrollBar()->value();
}

QStringList reference_panel::text_lines() const {
    return details != nullptr ? details->text_lines() : QStringList();
}
