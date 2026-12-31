#include "reference_panel.h"

#include <utility>

#include <QLayout>
#include <QScrollBar>

#include "creature_details.h"
#include "gear_details.h"
#include "item_details.h"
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

void reference_panel::show_again() {
    if (shown) {
        const user_data::reference_subject subject = *shown;
        show_subject(subject, filter, scroll(), std::optional(sought));
    }
}

void reference_panel::show_subject(const user_data::reference_subject& subject, const user_data::rank_filter new_filter, const int scroll, const std::optional<user_data::reference_subject>& new_sought) {
    filter = new_filter;
    sought = new_sought;
    if (data == nullptr) {
        return;
    }
    // a link that was clicked is a part of the old one
    if (QWidget* old = takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    shown = subject;
    const std::optional<shown_thing> thing = thing_of(subject);
    if (!thing && subject.get_kind() == user_data::reference_kind::quest) {
        details = new quest_details(data, subject.get_id(), cleared, nullptr);
    }
    else if (!thing && subject.get_kind() == user_data::reference_kind::zone) {
        auto* zone = new zone_details(data, subject.get_id(), filter, view, sought, nullptr);
        connect(zone, &zone_details::zoom_chosen, this, [this](const int zoom) { view.zoom = zoom; });
        connect(zone, &zone_details::sought_chosen, this, [this, subject](const user_data::reference_subject& wanted) { Q_EMIT sought_chosen(subject, wanted); });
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
        details = new creature_details(data, subject.get_id(), filter, nullptr);
    }
    else if (const int* item = std::get_if<int>(&*thing)) {
        details = new item_details(data, *item, filter, nullptr);
    }
    else {
        details = new gear_details(data, subject, std::get<user_data::gear_ref>(*thing), filter, nullptr);
    }
    connect(details, &thing_details::link_clicked, this, &reference_panel::link_clicked);
    details->fit(viewport()->width());
    setWidget(details);
    details->layout()->activate();
    verticalScrollBar()->setValue(scroll);
}

void reference_panel::resizeEvent(QResizeEvent* event) {
    if (details != nullptr) {
        details->fit(viewport()->width());
    }
    QScrollArea::resizeEvent(event);
}

int reference_panel::scroll() const {
    return verticalScrollBar()->value();
}

QStringList reference_panel::text_lines() const {
    return details != nullptr ? details->text_lines() : QStringList();
}
