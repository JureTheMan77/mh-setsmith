#include "reference_list_model.h"

#include <algorithm>
#include <ranges>
#include <utility>

#include "icons.h"
#include "rank_words.h"
#include "reference/weak_elements.h"
#include "reference_thing.h"
#include "thing_look.h"

namespace {
    using data_structures::armor_piece_type;
    using user_data::reference_entry;
    using user_data::reference_kind;
    using user_data::reference_subject;

    QString type_name(const armor_piece_type type) {
        switch (type) {
            case armor_piece_type::HELMET: return qtTrId("reference.head");
            case armor_piece_type::PLATE: return qtTrId("reference.chest");
            case armor_piece_type::GAUNTLETS: return qtTrId("reference.arms");
            case armor_piece_type::WAIST: return qtTrId("reference.waist");
            case armor_piece_type::LEGGINGS: return qtTrId("reference.legs");
        }
        return {};
    }
}

QString reference_list_model::kind_name(const reference_kind kind) {
    switch (kind) {
        case reference_kind::material: return qtTrId("cost.materials");
        case reference_kind::decoration: return qtTrId("owned.decorations");
        case reference_kind::armor: return qtTrId("owned.armor");
        case reference_kind::weapon: return qtTrId("owned.weapons");
        case reference_kind::quest: return qtTrId("reference.quests");
        case reference_kind::large_monster: return qtTrId("reference.large-monsters");
        case reference_kind::small_monster: return qtTrId("reference.small-monsters");
        case reference_kind::zone: return qtTrId("reference.zones");
        case reference_kind::vendor: return qtTrId("reference.vendors");
    }
    return {};
}

void reference_list_model::set_data(std::shared_ptr<const reference_data> new_source) {
    beginResetModel();
    rows.clear();
    drawn.clear();
    piece_types.clear();
    source = std::move(new_source);
    if (source != nullptr) {
        for (const data_structures::armor_piece_record& record : source->get_game().get_data().get_armor_pieces()) {
            piece_types.emplace(record.get_piece()->get_id(), type_name(record.get_piece()->get_type()));
        }
    }
    endResetModel();
}

void reference_list_model::show_kind(const reference_kind kind, const user_data::reference_order order, const user_data::rank_filter filter) {
    beginResetModel();
    rows.clear();
    of_search = false;
    if (source != nullptr && kind == reference_kind::quest) {
        add_quests(source->get_catalog().entries_by(kind, user_data::reference_order::game, filter));
    }
    else if (source != nullptr) {
        rows.append_range(source->get_catalog().entries_by(kind, order, filter));
    }
    endResetModel();
}

void reference_list_model::add_quests(const std::vector<const reference_entry*>& quests) {
    const auto section_of = [this](const reference_entry* entry) { return source->get_book().quest(entry->get_subject().get_id()).get_sign().get_section(); };
    for (const auto section : quests | std::views::chunk_by([&](const reference_entry* one, const reference_entry* next) { return section_of(one) == section_of(next); })) {
        rows.emplace_back(qtTrId("reference.hits").arg(rank_words::section_name(section_of(section.front()))).arg(std::ranges::distance(section)));
        rows.append_range(section);
    }
}

void reference_list_model::show_hits(const std::vector<user_data::reference_hits>& hits) {
    beginResetModel();
    rows.clear();
    of_search = true;
    for (const user_data::reference_hits& kind : hits) {
        rows.emplace_back(qtTrId("reference.hits").arg(kind_name(kind.get_kind())).arg(kind.get_entries().size()));
        rows.insert(rows.end(), kind.get_entries().begin(), kind.get_entries().end());
    }
    endResetModel();
}

std::optional<reference_subject> reference_list_model::subject_at(const QModelIndex& index) const {
    if (!index.isValid() || index.row() >= rowCount()) {
        return std::nullopt;
    }
    const auto* entry = std::get_if<const reference_entry*>(&rows[static_cast<std::size_t>(index.row())]);
    return entry != nullptr ? std::optional((*entry)->get_subject()) : std::nullopt;
}

std::optional<reference_subject> reference_list_model::first_subject() const {
    const auto found = std::ranges::find_if(rows, [](const list_row& row) { return std::holds_alternative<const reference_entry*>(row); });
    return found != rows.end() ? std::optional(std::get<const reference_entry*>(*found)->get_subject()) : std::nullopt;
}

QModelIndex reference_list_model::row_of(const reference_subject& subject) const {
    const auto found = std::ranges::find_if(rows, [&subject](const list_row& row) {
        const auto* entry = std::get_if<const reference_entry*>(&row);
        return entry != nullptr && (*entry)->get_subject() == subject;
    });
    return found != rows.end() ? index(static_cast<int>(found - rows.begin()), 0) : QModelIndex();
}

int reference_list_model::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows.size());
}

QVariant reference_list_model::data(const QModelIndex& index, const int role) const {
    if (!index.isValid() || index.row() >= rowCount()) {
        return {};
    }
    const list_row& row = rows[static_cast<std::size_t>(index.row())];
    if (const auto* heading = std::get_if<QString>(&row)) {
        return role == Qt::DisplayRole ? QVariant(*heading) : role == heading_role ? QVariant(true) : QVariant();
    }
    const reference_entry& entry = *std::get<const reference_entry*>(row);
    switch (role) {
        case Qt::DisplayRole: return QString::fromStdString(entry.get_name());
        case Qt::DecorationRole: {
            const QIcon icon = icon_of(entry.get_subject());
            return icon.isNull() ? QVariant() : QVariant(icon);
        }
        case GEAR_ROLE: {
            const std::optional<shown_thing> thing = thing_of(entry.get_subject());
            return thing ? QVariant::fromValue(*thing) : QVariant();
        }
        case heading_role: return false;
        case note_role: return note_of(entry.get_subject());
        case weakness_role: return weakness_of(entry.get_subject());
        default: return {};
    }
}

Qt::ItemFlags reference_list_model::flags(const QModelIndex& index) const {
    return subject_at(index) ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::NoItemFlags;
}

QString reference_list_model::note_of(const reference_subject& subject) const {
    switch (subject.get_kind()) {
        case reference_kind::armor: return piece_types.at(subject.get_id());
        case reference_kind::quest: {
            const user_data::quest_sign& sign = source->get_book().quest(subject.get_id()).get_sign();
            return of_search ? rank_words::place(sign) : rank_words::stars(sign);
        }
        default: return {};
    }
}

QVariantList reference_list_model::weakness_of(const reference_subject& subject) const {
    QVariantList out;
    if (subject.get_kind() == reference_kind::large_monster || subject.get_kind() == reference_kind::small_monster) {
        for (const user_data::weapon_attribute element : user_data::weakest_elements(source->get_book().creature(subject.get_id()).get_parts())) {
            const auto kept = elements.find(element);
            out << (kept != elements.end() ? kept->second : elements.emplace(element, attribute_icon(element, *source->get_icons())).first->second);
        }
    }
    return out;
}

QIcon reference_list_model::icon_of(const reference_subject& subject) const {
    if (const auto kept = drawn.find(subject); kept != drawn.end()) {
        return kept->second;
    }
    const thing_look look = look_of(*source, subject);
    QIcon icon;
    if (look.has_icon()) {
        for (const qreal ratio : {1.0, 2.0}) {
            icon.addPixmap(look.draw(ICON_SIZE, ratio));
        }
    }
    drawn.emplace(subject, icon);
    return icon;
}
