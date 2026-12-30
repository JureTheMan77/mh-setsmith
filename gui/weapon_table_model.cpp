#include "weapon_table_model.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <ranges>
#include <utility>

#include <QStringList>

#include "card_parts.h"
#include "damage_words.h"
#include "icons.h"
#include "rarity_colors.h"
#include "shown_gear.h"
#include "song_words.h"
#include "search_session/set_costing.h"
#include "search_session/weapon_words.h"
#include "user_data/weapon_paths.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using column = weapon_table_model::column;

    cell_piece::look tone(const int value, const int plain) {
        return value == plain ? cell_piece::look::plain : value > plain ? cell_piece::look::good : cell_piece::look::bad;
    }

    int strongest(const user_data::weapon_values& values) {
        int out = 0;
        for (const user_data::attribute_value& one : values.get_attributes()) {
            out = std::max(out, one.get_value());
        }
        return out;
    }

    // the colour the bar reaches, then how much of it there is
    std::pair<int, int> sharpness_rank(const user_data::weapon_in_set& weapon) {
        const auto& lengths = weapon.get_with_skills().get_sharpness();
        return lengths ? std::pair(weapon.top_colour(), lengths->at(static_cast<std::size_t>(weapon.top_colour()))) : std::pair(-1, 0);
    }

    int last_shot(const user_data::weapon_values& values) {
        return values.get_shots().empty() ? -1 : values.get_shots().back().get_kind();
    }

    int damage_total(const weapon_table_model::entry& weapon) {
        return weapon.get_damage() ? weapon.get_damage()->get_with_skills().get_per_minute() : -1;
    }

    bool is_number(const column kind) {
        return kind == column::attack || kind == column::damage || kind == column::affinity || kind == column::defence;
    }

    QString colour_name(const int colour) {
        constexpr std::array names = {QT_TRID_NOOP("sharpness.red"),   QT_TRID_NOOP("sharpness.orange"), QT_TRID_NOOP("sharpness.yellow"), QT_TRID_NOOP("sharpness.green"),
                                      QT_TRID_NOOP("sharpness.blue"), QT_TRID_NOOP("sharpness.white"),  QT_TRID_NOOP("sharpness.purple")};
        return colour < 0 ? QString() : qtTrId(names.at(static_cast<std::size_t>(colour)));
    }
}

weapon_table_model::weapon_table_model(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons,
                                       std::vector<data_structures::weapon> weapons, std::set<int> thresholds, user_data::owned_list owned, user_data::cost_choices choices,
                                       QObject* parent, const std::optional<user_data::worn_defence>& armor)
    : QAbstractTableModel(parent), game(std::move(game)), icons(card_parts::or_none(std::move(icons))), weapons(std::move(weapons)), thresholds(std::move(thresholds)),
      owned(std::move(owned)), choices(std::move(choices)), worker(new damage_worker(this->game, this->thresholds, armor, this)) {
    connect(worker, &damage_worker::counted, this, [this](const std::shared_ptr<const damage_worker::results>& damage) {
        counting = false;
        if (damage != nullptr) {
            counted.emplace(std::pair(shown_class, counted_for()), damage);
            take_damage(*damage);
        } else {
            for (entry& one : entries) {
                one.set_damage(std::nullopt);
            }
        }
        tell_damage_changed();
        Q_EMIT damage_shown();
    });
}

void weapon_table_model::show_class(const data_structures::weapon_class kind) {
    beginResetModel();
    shown_class = kind;
    if (data_structures::is_bowgun(kind)) {
        columns = {column::name, column::slots, column::attack, column::damage, column::affinity, column::defence, column::reload, column::recoil};
    } else {
        columns = {column::name, column::slots, column::attack, column::damage, column::attribute, column::affinity, column::defence,
                   kind == data_structures::weapon_class::bow ? column::shots : column::sharpness};
        if (kind == data_structures::weapon_class::hunting_horn) {
            columns.insert(std::next(std::ranges::find(columns, column::damage)), column::notes);
        }
    }
    entries.clear();
    for (const data_structures::weapon& weapon : weapons) {
        if (weapon.get_class() == kind) {
            const data_structures::bowgun_state state = user_data::bowgun_goal(weapon, owned, choices);
            entries.emplace_back(weapon, user_data::weapon_with_skills(game->weapon_stats_of(weapon.get_id()), thresholds, state), state,
                                 user_data::owned_copy(owned, weapon).has_value(), songs_of(*game, weapon.get_id()));
        }
    }
    count_damage();
    endResetModel();
}

void weapon_table_model::show_monster(const user_data::hunted_monster& hunted, const user_data::target& target) {
    if (hunted == monster && target.is_simulated() == against.is_simulated()) {
        return;
    }
    monster = hunted;
    against = target;
    if (!columns.empty()) {
        count_damage();
        tell_damage_changed();
        Q_EMIT headerDataChanged(Qt::Horizontal, *section_of(column::damage), *section_of(column::damage));
        if (!counting) {
            Q_EMIT damage_shown();
        }
    }
}

user_data::hunted_monster weapon_table_model::counted_for() const {
    return {monster.get_name(), monster.get_rank(), monster.uses_close_coating() && monster.get_name() && shown_class == data_structures::weapon_class::bow, monster.has_attacks() || !monster.get_name()};
}

void weapon_table_model::count_damage() {
    if (!against.is_simulated()) {
        counting = false;
        worker->stop();
        for (entry& one : entries) {
            one.set_damage(std::nullopt);
        }
        return;
    }
    const auto known = counted.find(std::pair(shown_class, counted_for()));
    counting = known == counted.end();
    if (!counting) {
        worker->stop();
        take_damage(*known->second);
        return;
    }
    std::vector<damage_worker::job> jobs;
    for (const entry& one : entries) {
        jobs.emplace_back(one.get_weapon().get_id(), one.get_state());
    }
    worker->start(std::move(jobs), against, counted_for().uses_close_coating());
}

void weapon_table_model::take_damage(const damage_worker::results& damage) {
    for (std::size_t at = 0; at < entries.size(); at++) {
        entries.at(at).set_damage(damage.at(at));
    }
}

void weapon_table_model::tell_damage_changed() {
    if (!entries.empty()) {
        const int section = *section_of(column::damage);
        Q_EMIT dataChanged(index(kind_rows(), section), index(rowCount({}) - 1, section));
    }
}

std::optional<int> weapon_table_model::section_of(const column wanted) const {
    const auto found = std::ranges::find(columns, wanted);
    return found != columns.end() ? std::optional(static_cast<int>(found - columns.begin())) : std::nullopt;
}

void weapon_table_model::show_hunter_kinds() {
    with_kinds = true;
}

weapon_pick weapon_table_model::pick_at(const int row) const {
    const std::optional<hunter_kind> kind = kind_at(row);
    return kind ? weapon_pick(*kind) : weapon_pick(entry_at(row).get_weapon().get_id());
}

std::optional<int> weapon_table_model::row_of(const weapon_pick& pick) const {
    if (const auto* kind = std::get_if<hunter_kind>(&pick)) {
        return with_kinds ? std::optional(std::to_underlying(*kind)) : std::nullopt;
    }
    const int weapon_id = std::get<int>(pick);
    const auto found = std::ranges::find_if(entries, [weapon_id](const entry& one) { return one.get_weapon().get_id() == weapon_id; });
    return found != entries.end() ? std::optional(static_cast<int>(found - entries.begin()) + kind_rows()) : std::nullopt;
}

bool weapon_table_model::has_attribute(const user_data::weapon_attribute kind) const {
    return std::ranges::any_of(entries, [kind](const entry& one) {
        return std::ranges::contains(one.get_values().get_plain().get_attributes(), kind, &user_data::attribute_value::get_kind);
    });
}

std::vector<cell_piece> weapon_table_model::pieces_of(const QModelIndex& index) const {
    using look = cell_piece::look;
    if (const std::optional<hunter_kind> kind = kind_at(index.row())) {
        return column_at(index.column()) == column::name ? std::vector{cell_piece(hunter_kind_name(*kind))} : std::vector<cell_piece>{};
    }
    const entry& one = entry_at(index.row());
    const user_data::weapon_values& now = one.get_values().get_with_skills();
    const user_data::weapon_values& plain = one.get_values().get_plain();
    switch (column_at(index.column())) {
    case column::name:
        return {cell_piece(QString::fromStdString(one.get_weapon().get_name()))};
    case column::slots:
        return {cell_piece(one.get_weapon().get_decoration_slots() > 0 ? QString(one.get_weapon().get_decoration_slots(), u'○') : u"−"_s)};
    case column::attack: {
        std::vector<cell_piece> out;
        // the header names the highest stage
        if (data_structures::is_bowgun(one.get_weapon().get_class()) && one.get_state().get_stage() != data_structures::bowgun_state::highest_stage) {
            out.emplace_back(u"(%1)"_s.arg(qtTrId("stat.mod").arg(one.get_state().get_stage() + 1)), look::muted);
        }
        out.emplace_back(QString::number(now.get_attack()), tone(now.get_attack(), plain.get_attack()));
        return out;
    }
    case column::damage:
        if (!against.is_simulated()) {
            return {};
        }
        if (counting) {
            return {cell_piece(u"…"_s, look::muted)};
        }
        // it failed
        if (!one.get_damage()) {
            return {cell_piece(u"−"_s)};
        }
        return {cell_piece(QString::number(damage_total(one)), tone(damage_total(one), one.get_damage()->get_plain().get_per_minute()))};
    case column::attribute: {
        std::vector<cell_piece> out;
        for (const auto& [value, before] : std::views::zip(now.get_attributes(), plain.get_attributes())) {
            out.emplace_back(QString::number(value.get_value()), tone(value.get_value(), before.get_value()), false, attribute_icon(value.get_kind(), *icons));
        }
        return out;
    }
    case column::affinity:
        return {cell_piece(now.get_affinity() < 0 ? u"−%1%"_s.arg(-now.get_affinity()) : u"%1%"_s.arg(now.get_affinity()), tone(now.get_affinity(), plain.get_affinity()))};
    case column::defence:
        return {cell_piece(now.get_defence() != 0 ? card_parts::signed_number(now.get_defence()) : QString())};
    case column::notes:
    case column::sharpness:
        return {};
    case column::shots: {
        // as on the card: the last shot is the one that counts
        std::vector<cell_piece> out;
        const std::vector<user_data::bow_shot>& shots = now.get_shots();
        for (std::size_t at = 0; at < shots.size(); at++) {
            const bool last = at + 1 == shots.size();
            const bool better = shots.at(at).is_from_skill() || shots.at(at).get_bonus() > 0;
            out.emplace_back(QString::fromStdString(user_data::shot_name(shots.at(at).get_kind())), !last ? look::muted : better ? look::good : look::plain, last);
            if (shots.at(at).get_bonus() > 0) {
                out.emplace_back(u"(+%1%)"_s.arg(shots.at(at).get_bonus()), look::muted);
            }
            if (!last) {
                out.emplace_back(u"·"_s, look::muted);
            }
        }
        return out;
    }
    case column::reload:
        return {cell_piece(QString::fromStdString(user_data::reload_name(now.get_reload().value())), tone(now.get_reload().value(), plain.get_reload().value()))};
    case column::recoil:
        return {cell_piece(QString::fromStdString(user_data::recoil_name(now.get_recoil().value())), tone(now.get_recoil().value(), plain.get_recoil().value()))};
    }
    return {};
}

std::strong_ordering weapon_table_model::compare(const int section, const int left_row, const int right_row) const {
    const entry& left = entry_at(left_row);
    const entry& right = entry_at(right_row);
    const user_data::weapon_values& of_left = left.get_values().get_with_skills();
    const user_data::weapon_values& of_right = right.get_values().get_with_skills();
    switch (column_at(section)) {
    case column::name:
        return left.get_weapon().get_name() <=> right.get_weapon().get_name();
    case column::slots:
        return left.get_weapon().get_decoration_slots() <=> right.get_weapon().get_decoration_slots();
    case column::attack:
        return of_left.get_attack() <=> of_right.get_attack();
    case column::damage:
        // while it is counted the rows stay as they were
        return damage_total(left) <=> damage_total(right);
    case column::notes:
        return game->weapon_stats_of(left.get_weapon().get_id()).get_notes() <=> game->weapon_stats_of(right.get_weapon().get_id()).get_notes();
    case column::attribute:
        return strongest(of_left) <=> strongest(of_right);
    case column::affinity:
        return of_left.get_affinity() <=> of_right.get_affinity();
    case column::defence:
        return of_left.get_defence() <=> of_right.get_defence();
    case column::sharpness:
        return sharpness_rank(left.get_values()) <=> sharpness_rank(right.get_values());
    case column::shots:
        return last_shot(of_left) <=> last_shot(of_right);
    case column::reload:
        return of_left.get_reload().value() <=> of_right.get_reload().value();
    case column::recoil:
        return of_left.get_recoil().value() <=> of_right.get_recoil().value();
    }
    return std::strong_ordering::equal;
}

int weapon_table_model::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(entries.size()) + kind_rows();
}

int weapon_table_model::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(columns.size());
}

QVariant weapon_table_model::kind_data(const hunter_kind kind, const column of, const int role) const {
    if (of != column::name) {
        return {};
    }
    switch (role) {
    case Qt::DisplayRole:
    case Qt::AccessibleTextRole:
        return hunter_kind_name(kind);
    case Qt::DecorationRole:
        return card_parts::weapon_icon(*icons, icon_class_of(kind), rarity_color(1));
    default:
        return {};
    }
}

QVariant weapon_table_model::data(const QModelIndex& index, const int role) const {
    if (!index.isValid()) {
        return {};
    }
    const column kind = column_at(index.column());
    if (const std::optional<hunter_kind> hunter = kind_at(index.row())) {
        return kind_data(*hunter, kind, role);
    }
    const entry& one = entry_at(index.row());
    switch (role) {
    case ID_ROLE:
        return one.get_weapon().get_id();
    case GEAR_ROLE:
        return kind == column::name ? QVariant::fromValue(shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, one.get_weapon().get_id()))) : QVariant();
    case Qt::DisplayRole: {
        QStringList texts;
        std::ranges::transform(pieces_of(index), std::back_inserter(texts), &cell_piece::get_text);
        return texts.join(' ');
    }
    case Qt::DecorationRole:
        if (kind == column::name) {
            return card_parts::weapon_icon(*icons, one.get_weapon().get_class(), rarity_color(rarity_of(one)));
        }
        return {};
    case Qt::TextAlignmentRole:
        return QVariant::fromValue(Qt::Alignment(is_number(kind) ? Qt::AlignRight | Qt::AlignVCenter : Qt::AlignLeft | Qt::AlignVCenter));
    case Qt::AccessibleTextRole:
        if (kind == column::sharpness) {
            return colour_name(one.get_values().top_colour());
        }
        if (kind == column::attribute) {
            QStringList texts;
            for (const user_data::attribute_value& value : one.get_values().get_with_skills().get_attributes()) {
                texts.append(u"%1 %2"_s.arg(QString::fromStdString(user_data::attribute_name(value.get_kind()))).arg(value.get_value()));
            }
            return texts.join(", ");
        }
        return data(index, Qt::DisplayRole);
    case Qt::ToolTipRole:
        return kind == column::affinity ? QVariant(affinity_tip(one.get_values())) : QVariant();
    case DAMAGE_ROLE:
        return kind == column::damage && !counting && one.get_damage()
                   ? QVariant::fromValue(damage_of(*one.get_damage(), against).of_weapon(one.get_weapon().get_id())) : QVariant();
    case SONGS_ROLE:
        return kind == column::notes && one.get_songs() ? QVariant::fromValue(*one.get_songs()) : QVariant();
    default:
        return {};
    }
}

QVariant weapon_table_model::headerData(const int section, const Qt::Orientation orientation, const int role) const {
    if (orientation != Qt::Horizontal || section < 0 || section >= static_cast<int>(columns.size())) {
        return {};
    }
    if (role == Qt::TextAlignmentRole) {
        return QVariant::fromValue(Qt::Alignment(is_number(column_at(section)) ? Qt::AlignRight | Qt::AlignVCenter : Qt::AlignLeft | Qt::AlignVCenter));
    }
    if (role == Qt::InitialSortOrderRole) {
        // the first click has the best on top
        return column_at(section) == column::name ? Qt::AscendingOrder : Qt::DescendingOrder;
    }
    if (role == Qt::ToolTipRole && column_at(section) == column::damage) {
        return against.is_simulated() ? QVariant(damage_header(against)) : QVariant();
    }
    if (role != Qt::DisplayRole) {
        return {};
    }
    constexpr std::array names = {QT_TRID_NOOP("hunter.weapon"),  QT_TRID_NOOP("stat.slots"),    QT_TRID_NOOP("stat.attack"),   QT_TRID_NOOP("stat.simulated-dpm"),
                                  QT_TRID_NOOP("stat.notes"),     QT_TRID_NOOP("stat.element"),  QT_TRID_NOOP("stat.affinity"), QT_TRID_NOOP("stat.defence"),
                                  QT_TRID_NOOP("stat.sharpness"), QT_TRID_NOOP("stat.shots"),    QT_TRID_NOOP("stat.reload"),   QT_TRID_NOOP("stat.recoil")};
    // the bowgun columns are the ones with the reload
    if (column_at(section) == column::attack && section_of(column::reload)) {
        return u"%1 (%2)"_s.arg(qtTrId("stat.attack"), qtTrId("stat.mod").arg(data_structures::bowgun_state::highest_stage + 1));
    }
    return qtTrId(names.at(static_cast<std::size_t>(std::to_underlying(column_at(section)))));
}
