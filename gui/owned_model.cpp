#include "owned_model.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "common/string_tools.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int ICON_SIZE = 16;

    // the attachments the smithy offers a bowgun of this class
    std::set<data_structures::bowgun_attachment> attachments_of(const data_structures::weapon_class kind) {
        if (kind == data_structures::weapon_class::light_bowgun) {
            return {data_structures::bowgun_attachment::silencer, data_structures::bowgun_attachment::long_barrel, data_structures::bowgun_attachment::zoom_scope};
        }
        return {data_structures::bowgun_attachment::shield, data_structures::bowgun_attachment::power_barrel, data_structures::bowgun_attachment::zoom_scope};
    }

    int bits_of(const data_structures::bowgun_state& state) {
        int bits = 0;
        for (const data_structures::bowgun_attachment attachment : state.get_attachments()) {
            bits |= 1 << std::to_underlying(attachment);
        }
        return bits;
    }

    // what the player owns comes first, then the most
    long amount_of(const owned_item& item) {
        switch (item.get_kind()) {
            case owned_kind::decoration: return item.get_count() + item.get_attached();
            case owned_kind::armor: return item.is_owned() ? item.get_level() + 1 : 0;
            case owned_kind::weapon: return item.is_owned() ? 1 : 0;
            default: return item.get_count();
        }
    }

    QString value_of(const owned_item& item) {
        switch (item.get_kind()) {
            case owned_kind::material: return QString::number(item.get_count());
            case owned_kind::decoration: return u"%1 + %2"_s.arg(item.get_count()).arg(item.get_attached());
            case owned_kind::armor: return item.is_owned() ? qtTrId("owned.level-of").arg(item.get_level() + 1) : QString();
            case owned_kind::weapon: return item.is_owned() && item.get_bowgun().has_value() ? qtTrId("stat.mod").arg(item.get_bowgun()->get_stage() + 1) : QString();
        }
        return {};
    }

    QString attachment_name(const data_structures::bowgun_attachment attachment) {
        switch (attachment) {
            case data_structures::bowgun_attachment::silencer: return qtTrId("attachment.silencer");
            case data_structures::bowgun_attachment::long_barrel: return qtTrId("attachment.long-barrel");
            case data_structures::bowgun_attachment::power_barrel: return qtTrId("attachment.power-barrel");
            case data_structures::bowgun_attachment::shield: return qtTrId("attachment.shield");
            case data_structures::bowgun_attachment::zoom_scope: return qtTrId("attachment.zoom-scope");
        }
        return {};
    }
}

owned_model::owned_model(const owned_kind kind, QObject* parent) : QAbstractListModel(parent), kind(kind) {
}

std::vector<std::pair<QString, owned_model::order>> owned_model::orders(const owned_kind kind) {
    std::vector<std::pair<QString, order>> out = {{qtTrId("owned.game-order"), order::game}, {qtTrId("common.name"), order::name}};
    switch (kind) {
        case owned_kind::material:
            out.emplace_back(qtTrId("owned.count"), order::count);
            out.emplace_back(qtTrId("owned.recipes"), order::recipes);
            break;
        case owned_kind::decoration: out.emplace_back(qtTrId("owned.count"), order::count); break;
        case owned_kind::armor: out.emplace_back(qtTrId("cost.level"), order::count); break;
        case owned_kind::weapon: break;
    }
    return out;
}

void owned_model::set_items(std::vector<owned_item> new_items, std::shared_ptr<const game_icons> new_icons) {
    beginResetModel();
    items = std::move(new_items);
    icons = std::move(new_icons);
    drawn.clear();
    refilter();
    endResetModel();
}

void owned_model::set_filter(const QString& new_find, const order new_sort) {
    beginResetModel();
    find = util::string_tools::fold_case(new_find.toStdString());
    sort = new_sort;
    refilter();
    endResetModel();
}

void owned_model::drop_lost() {
    if (std::ranges::all_of(shown, [this](const std::size_t item) { return items[item].is_owned(); })) {
        return;
    }
    beginResetModel();
    refilter();
    endResetModel();
}

void owned_model::refilter() {
    shown.clear();
    for (std::size_t item = 0; item < items.size(); item++) {
        if (items[item].is_owned() && items[item].get_folded_name().contains(find)) {
            shown.push_back(item);
        }
    }
    const auto key = [this](const std::size_t item) {
        const owned_item& it = items[item];
        switch (sort) {
            case order::name: return std::tuple<long, std::string, long>(0, it.get_folded_name(), it.get_order());
            case order::count: return std::tuple<long, std::string, long>(-amount_of(it), std::string(), it.get_order());
            case order::recipes: return std::tuple<long, std::string, long>(-it.get_recipes(), std::string(), it.get_order());
            case order::game: break;
        }
        return std::tuple<long, std::string, long>(0, std::string(), it.get_order());
    };
    std::ranges::stable_sort(shown, {}, key);
}

int owned_model::owned_count() const {
    return static_cast<int>(std::ranges::count_if(items, &owned_item::is_owned));
}

std::vector<std::pair<std::string, QIcon>> owned_model::missing() const {
    std::vector<std::size_t> lacking;
    for (std::size_t item = 0; item < items.size(); item++) {
        if (!items[item].is_owned()) {
            lacking.push_back(item);
        }
    }
    std::ranges::stable_sort(lacking, {}, [this](const std::size_t item) { return items[item].get_order(); });
    std::vector<std::pair<std::string, QIcon>> out;
    out.reserve(lacking.size());
    for (const std::size_t item : lacking) {
        out.emplace_back(items[item].get_name(), icons != nullptr ? icon_of(item) : QIcon());
    }
    return out;
}

QModelIndex owned_model::add_owned(const std::vector<std::pair<std::string, int>>& names) {
    const std::map<std::string, int> wanted(names.begin(), names.end());
    std::vector<owned_item> changed;
    beginResetModel();
    for (owned_item& item : items) {
        const auto amount = wanted.find(item.get_name());
        if (item.is_owned() || amount == wanted.end()) {
            continue;
        }
        if (kind == owned_kind::material || kind == owned_kind::decoration) {
            item.set_count(amount->second);
        }
        else {
            // as the smithy makes it, also when an earlier level or stage of this run is still kept
            item.set_level(0);
            item.set_bowgun(item.is_bowgun() ? std::optional(data_structures::bowgun_state()) : std::nullopt);
            item.set_owned(true);
        }
        changed.push_back(item);
    }
    refilter();
    endResetModel();
    if (!changed.empty()) {
        Q_EMIT added(changed);
    }
    for (std::size_t row = 0; row < shown.size(); row++) {
        if (wanted.contains(items[shown[row]].get_name())) {
            return index(static_cast<int>(row), 0);
        }
    }
    return {};
}

int owned_model::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(shown.size());
}

QIcon owned_model::icon_of(const std::size_t item) const {
    if (const auto kept = drawn.find(item); kept != drawn.end()) {
        return kept->second;
    }
    const owned_item& it = items[item];
    QIcon icon;
    for (const qreal ratio : {1.0, 2.0}) {
        switch (it.get_kind()) {
            case owned_kind::material: icon.addPixmap(icons->item(it.get_number(), it.get_colour(), ICON_SIZE, ratio)); break;
            case owned_kind::decoration: icon.addPixmap(icons->decoration(it.get_colour(), ICON_SIZE, ratio)); break;
            case owned_kind::armor:
                icon.addPixmap(icons->piece(data_structures::get_armor_piece_type(it.get_number()), it.get_colour(), ICON_SIZE, ratio));
                break;
            case owned_kind::weapon: icon.addPixmap(icons->weapon(it.get_weapon_class(), it.get_colour(), ICON_SIZE, ratio)); break;
        }
    }
    drawn.emplace(item, icon);
    return icon;
}

QVariant owned_model::data(const QModelIndex& index, const int role) const {
    if (!index.isValid() || index.row() >= rowCount()) {
        return {};
    }
    const std::size_t item = shown[static_cast<std::size_t>(index.row())];
    const owned_item& it = items[item];
    const bool checkable = kind == owned_kind::armor || kind == owned_kind::weapon;
    switch (role) {
        case Qt::DisplayRole: return QString::fromStdString(it.get_name());
        case Qt::DecorationRole: return icons != nullptr ? QVariant(icon_of(item)) : QVariant();
        case Qt::CheckStateRole: return checkable ? QVariant(it.is_owned() ? Qt::Checked : Qt::Unchecked) : QVariant();
        case Qt::ToolTipRole: {
            if (kind == owned_kind::decoration) {
                return qtTrId("owned.box-and-gear").arg(it.get_count()).arg(it.get_attached());
            }
            if (!it.get_bowgun().has_value() || it.get_bowgun()->get_attachments().empty()) {
                return {};
            }
            QStringList names;
            for (const data_structures::bowgun_attachment attachment : it.get_bowgun()->get_attachments()) {
                names.append(attachment_name(attachment));
            }
            return names.join(", ");
        }
        case GEAR_ROLE: return QVariant::fromValue(it.get_thing());
        case count_role: return it.get_count();
        case attached_role: return it.get_attached();
        case level_role: return it.get_level();
        case highest_level_role: return it.get_highest_level();
        case stage_role: return it.get_bowgun().has_value() ? QVariant(it.get_bowgun()->get_stage()) : QVariant();
        case attachments_role: return it.get_bowgun().has_value() ? QVariant(bits_of(*it.get_bowgun())) : QVariant();
        case weapon_class_role: return it.is_bowgun() ? QVariant(std::to_underlying(*it.get_weapon_class())) : QVariant();
        case kind_role: return std::to_underlying(kind);
        case owned_role: return it.is_owned();
        case value_role: return value_of(it);
        default: return {};
    }
}

bool owned_model::setData(const QModelIndex& index, const QVariant& value, const int role) {
    if (!index.isValid() || index.row() >= rowCount()) {
        return false;
    }
    owned_item& it = items[shown[static_cast<std::size_t>(index.row())]];
    const int number = value.toInt();
    switch (role) {
        case Qt::CheckStateRole:
            if (kind != owned_kind::armor && kind != owned_kind::weapon) {
                return false;
            }
            it.set_owned(number == Qt::Checked);
            break;
        case count_role:
        case attached_role:
            if ((kind != owned_kind::material && kind != owned_kind::decoration) || (role == attached_role && kind != owned_kind::decoration) || number < 0 ||
                number > HIGHEST_COUNT) {
                return false;
            }
            role == count_role ? it.set_count(number) : it.set_attached(number);
            break;
        case level_role:
            if (kind != owned_kind::armor || number < 0 || number > it.get_highest_level()) {
                return false;
            }
            it.set_level(number);
            break;
        case stage_role:
        case attachments_role: {
            if (!it.is_bowgun() || !it.get_bowgun().has_value()) {
                return false;
            }
            const int stage = role == stage_role ? number : it.get_bowgun()->get_stage();
            std::set<data_structures::bowgun_attachment> attachments = it.get_bowgun()->get_attachments();
            if (role == attachments_role) {
                attachments.clear();
                int known = 0;
                for (const data_structures::bowgun_attachment attachment : attachments_of(*it.get_weapon_class())) {
                    if ((number & 1 << std::to_underlying(attachment)) != 0) {
                        attachments.insert(attachment);
                        known |= 1 << std::to_underlying(attachment);
                    }
                }
                // an attachment of the other class
                if (known != number) {
                    return false;
                }
            }
            try {
                it.set_bowgun(data_structures::bowgun_state(stage, attachments));
            }
            catch (const std::invalid_argument&) {
                return false;
            }
            break;
        }
        default:
            return false;
    }
    Q_EMIT dataChanged(index, index);
    Q_EMIT edited(it);
    return true;
}

Qt::ItemFlags owned_model::flags(const QModelIndex& index) const {
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }
    Qt::ItemFlags flags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    // a weapon other than a bowgun has nothing to change but its box
    if (kind != owned_kind::weapon || items[shown[static_cast<std::size_t>(index.row())]].is_bowgun()) {
        flags |= Qt::ItemIsEditable;
    }
    if (kind == owned_kind::armor || kind == owned_kind::weapon) {
        flags |= Qt::ItemIsUserCheckable;
    }
    return flags;
}
