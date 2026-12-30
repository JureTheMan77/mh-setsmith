#include "reference_list_model.h"

#include <algorithm>
#include <utility>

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
    }
    return {};
}

void reference_list_model::set_catalog(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons,
                                       std::shared_ptr<const user_data::reference_catalog> new_catalog) {
    beginResetModel();
    rows.clear();
    drawn.clear();
    piece_types.clear();
    game = std::move(new_game);
    icons = std::move(new_icons);
    catalog = std::move(new_catalog);
    if (game != nullptr) {
        for (const data_structures::armor_piece_record& record : game->get_data().get_armor_pieces()) {
            piece_types.emplace(record.get_piece()->get_id(), type_name(record.get_piece()->get_type()));
        }
    }
    endResetModel();
}

void reference_list_model::show_kind(const reference_kind kind) {
    beginResetModel();
    rows.clear();
    if (catalog != nullptr) {
        for (const reference_entry& entry : catalog->entries(kind)) {
            rows.emplace_back(&entry);
        }
    }
    endResetModel();
}

void reference_list_model::show_hits(const std::vector<user_data::reference_hits>& hits) {
    beginResetModel();
    rows.clear();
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
        case Qt::DecorationRole: return icon_of(entry.get_subject());
        case GEAR_ROLE: return QVariant::fromValue(thing_of(entry.get_subject()));
        case heading_role: return false;
        case note_role: return entry.get_subject().get_kind() == reference_kind::armor ? piece_types.at(entry.get_subject().get_id()) : QString();
        default: return {};
    }
}

Qt::ItemFlags reference_list_model::flags(const QModelIndex& index) const {
    return subject_at(index) ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::NoItemFlags;
}

QIcon reference_list_model::icon_of(const reference_subject& subject) const {
    if (const auto kept = drawn.find(subject); kept != drawn.end()) {
        return kept->second;
    }
    const thing_look look(*game, icons, thing_of(subject));
    QIcon icon;
    for (const qreal ratio : {1.0, 2.0}) {
        icon.addPixmap(look.draw(ICON_SIZE, ratio));
    }
    drawn.emplace(subject, icon);
    return icon;
}
