#include "zone_words.h"

#include <optional>

#include <QStringList>

#include "source_words.h"

using namespace Qt::Literals::StringLiterals;

QString zone_words::area_name(const user_data::zone_page& zone, const int area) {
    return areas(zone, {area});
}

QString zone_words::areas(const user_data::zone_page& zone, const std::set<int>& all) {
    std::set<int> labels;
    bool hidden = false;
    for (const int area : all) {
        const std::optional<int> label = zone.label_of(area);
        hidden = hidden || !label;
        if (label) {
            labels.insert(*label);
        }
    }
    QStringList out;
    if (labels.erase(0) > 0) {
        out << qtTrId("zone.camp");
    }
    if (!labels.empty()) {
        QStringList numbers;
        for (const int label : labels) {
            numbers << QString::number(label);
        }
        out << qtTrId("zone.areas", static_cast<int>(numbers.size())).arg(numbers.join(u", "_s));
    }
    if (hidden) {
        out << qtTrId("zone.secret");
    }
    return out.join(u", "_s);
}

QString zone_words::route(const user_data::zone_page& zone, const user_data::creature_route& route) {
    QStringList out;
    for (const int area : route.get_round()) {
        const std::optional<int> label = zone.label_of(area);
        out << (!label ? qtTrId("zone.secret") : *label == 0 ? qtTrId("zone.camp") : QString::number(*label));
    }
    return out.join(u" › "_s);
}

QString zone_words::way_name(const user_data::gather_way way) {
    switch (way) {
        case user_data::gather_way::gather: return qtTrId("zone.gather");
        case user_data::gather_way::mine: return qtTrId("zone.mine");
        case user_data::gather_way::bugs: return qtTrId("zone.bugs");
    }
    return {};
}

QString zone_words::chance(const user_data::gather_share& share) {
    return share.get_least() == share.get_most() ? source_words::chance(share.get_most()) : u"%1–%2"_s.arg(share.get_least()).arg(source_words::chance(share.get_most()));
}
