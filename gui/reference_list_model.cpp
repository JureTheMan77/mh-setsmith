#include "reference_list_model.h"

#include <algorithm>
#include <ranges>
#include <utility>

#include "icons.h"
#include "rank_words.h"
#include "reference/weak_elements.h"
#include "reference_thing.h"
#include "target_mark.h"
#include "thing_look.h"

namespace {
    using data_structures::armor_piece_type;
    using user_data::reference_entry;
    using user_data::reference_kind;
    using user_data::reference_subject;

    // of a row that is in no group, the others have the number of their group and one
    constexpr quintptr TOP = 0;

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
    groups.clear();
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

void reference_list_model::set_cleared(std::set<int> bits) {
    cleared = std::move(bits);
    for (int number = 0; folds && number < rowCount(); number++) {
        const QModelIndex group = index(number, 0);
        if (const int count = rowCount(group); count > 0) {
            Q_EMIT dataChanged(index(0, 0, group), index(count - 1, 0, group), {cleared_role});
        }
    }
}

void reference_list_model::show_kind(const reference_kind kind, const user_data::reference_order order, const user_data::rank_filter filter) {
    beginResetModel();
    groups.clear();
    of_search = false;
    folds = kind == reference_kind::quest;
    if (source != nullptr && folds) {
        add_quests(source->get_catalog().entries_by(kind, user_data::reference_order::game, filter));
    }
    else if (source != nullptr) {
        groups.push_back({{}, source->get_catalog().entries_by(kind, order, filter)});
    }
    endResetModel();
}

void reference_list_model::add_quests(const std::vector<const reference_entry*>& quests) {
    const auto section_of = [this](const reference_entry* entry) { return source->get_book().quest(entry->get_subject().get_id()).get_sign().get_section(); };
    for (const auto section : quests | std::views::chunk_by([&](const reference_entry* one, const reference_entry* next) { return section_of(one) == section_of(next); })) {
        groups.push_back({rank_words::section_name(section_of(section.front())), {section.begin(), section.end()}});
    }
}

void reference_list_model::show_hits(const std::vector<user_data::reference_hits>& hits) {
    beginResetModel();
    groups.clear();
    of_search = true;
    folds = true;
    for (const user_data::reference_hits& kind : hits) {
        groups.push_back({kind_name(kind.get_kind()), {kind.get_entries().begin(), kind.get_entries().end()}});
    }
    endResetModel();
}

const reference_entry* reference_list_model::entry_at(const QModelIndex& index) const {
    if (!index.isValid() || (folds && index.internalId() == TOP)) {
        return nullptr;
    }
    const std::vector<const reference_entry*>& entries = groups.at(folds ? static_cast<std::size_t>(index.internalId() - 1) : 0).entries;
    return entries.at(static_cast<std::size_t>(index.row()));
}

std::optional<reference_subject> reference_list_model::subject_at(const QModelIndex& index) const {
    const reference_entry* entry = entry_at(index);
    return entry != nullptr ? std::optional(entry->get_subject()) : std::nullopt;
}

std::optional<reference_subject> reference_list_model::first_subject() const {
    const auto found = std::ranges::find_if(groups, [](const entry_group& group) { return !group.entries.empty(); });
    return found != groups.end() ? std::optional(found->entries.front()->get_subject()) : std::nullopt;
}

QModelIndex reference_list_model::row_of(const reference_subject& subject) const {
    for (std::size_t number = 0; number < groups.size(); number++) {
        const std::vector<const reference_entry*>& entries = groups[number].entries;
        const auto found = std::ranges::find(entries, subject, &reference_entry::get_subject);
        if (found != entries.end()) {
            return createIndex(static_cast<int>(found - entries.begin()), 0, folds ? static_cast<quintptr>(number + 1) : TOP);
        }
    }
    return {};
}

QModelIndex reference_list_model::index(const int row, const int column, const QModelIndex& parent) const {
    if (!hasIndex(row, column, parent)) {
        return {};
    }
    return createIndex(row, column, parent.isValid() ? static_cast<quintptr>(parent.row() + 1) : TOP);
}

QModelIndex reference_list_model::parent(const QModelIndex& index) const {
    return !index.isValid() || index.internalId() == TOP ? QModelIndex() : createIndex(static_cast<int>(index.internalId() - 1), 0, TOP);
}

int reference_list_model::columnCount(const QModelIndex&) const {
    return 1;
}

int reference_list_model::rowCount(const QModelIndex& parent) const {
    if (!parent.isValid()) {
        return static_cast<int>(folds ? groups.size() : groups.empty() ? 0 : groups.front().entries.size());
    }
    return folds && parent.internalId() == TOP ? static_cast<int>(groups.at(static_cast<std::size_t>(parent.row())).entries.size()) : 0;
}

QVariant reference_list_model::data(const QModelIndex& index, const int role) const {
    if (!index.isValid()) {
        return {};
    }
    const reference_entry* found = entry_at(index);
    if (found == nullptr) {
        const entry_group& group = groups.at(static_cast<std::size_t>(index.row()));
        return role == Qt::DisplayRole ? QVariant(qtTrId("reference.hits").arg(group.name).arg(group.entries.size())) : role == heading_role ? QVariant(true) : role == group_role ? QVariant(group.name) : QVariant();
    }
    const reference_entry& entry = *found;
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
        case targets_role: return targets_of(entry.get_subject());
        case cleared_role: {
            const std::optional<int> bit = entry.get_subject().get_kind() == reference_kind::quest ? source->get_book().quest(entry.get_subject().get_id()).get_clear_bit() : std::nullopt;
            return bit && cleared.contains(*bit);
        }
        case tall_role: return entry.get_subject().get_kind() == reference_kind::quest;
        default: return {};
    }
}

Qt::ItemFlags reference_list_model::flags(const QModelIndex& index) const {
    // a heading takes the keys that fold it
    return !index.isValid() ? Qt::NoItemFlags : entry_at(index) != nullptr ? Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemNeverHasChildren : Qt::ItemFlags(Qt::ItemIsEnabled);
}

QString reference_list_model::note_of(const reference_subject& subject) const {
    switch (subject.get_kind()) {
        case reference_kind::armor: return piece_types.at(subject.get_id());
        case reference_kind::quest: {
            const user_data::quest_page& quest = source->get_book().quest(subject.get_id());
            if (of_search) {
                return rank_words::place(quest.get_sign());
            }
            return (rank_words::short_type(quest.get_type()) + u' ' + rank_words::stars(quest.get_sign())).trimmed();
        }
        default: return {};
    }
}

QVariant reference_list_model::targets_of(const reference_subject& subject) const {
    if (subject.get_kind() != reference_kind::quest) {
        return {};
    }
    std::vector<target_mark> out;
    for (const user_data::quest_target& target : source->get_book().quest(subject.get_id()).get_targets()) {
        out.emplace_back(icon_of(source->get_book().subject_of_creature(target.get_creature_id())), target.get_count());
    }
    return QVariant::fromValue(out);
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
            icon.addPixmap(look.draw(TARGET_SIZE, ratio));
        }
    }
    drawn.emplace(subject, icon);
    return icon;
}
