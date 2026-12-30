//
// The weapons of one class with their values in a set, for the window that chooses the weapon of a card
//

#ifndef SETSMITH_WEAPON_TABLE_MODEL_H
#define SETSMITH_WEAPON_TABLE_MODEL_H

#include <compare>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractTableModel>
#include <QIcon>
#include <QString>

#include "damage_worker.h"
#include "damage/target.h"
#include "data_structures/weapon.h"
#include "game_icons.h"
#include "hunter_kind.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_attribute.h"
#include "search_session/weapon_in_set.h"
#include "shown_gear.h"
#include "user_data/cost_choices.h"
#include "user_data/hunted_monster.h"
#include "user_data/owned_list.h"

// a cell is drawn from these one after another
class cell_piece {
public:
    enum class look { plain, muted, good, bad };

private:
    QString text;
    look colour;
    bool bold;
    QIcon icon; // in front of the text, may be null

public:
    explicit cell_piece(QString text, const look colour = look::plain, const bool bold = false, QIcon icon = {})
        : text(std::move(text)), colour(colour), bold(bold), icon(std::move(icon)) {
    }

    [[nodiscard]] const QString& get_text() const {
        return text;
    }

    [[nodiscard]] look get_look() const {
        return colour;
    }

    [[nodiscard]] bool is_bold() const {
        return bold;
    }

    [[nodiscard]] const QIcon& get_icon() const {
        return icon;
    }
};

class weapon_table_model : public QAbstractTableModel {
    Q_OBJECT

public:
    enum class column { name, slots, attack, damage, notes, attribute, affinity, defence, sharpness, shots, reload, recoil };

    // the weapon id, in every column
    static constexpr int ID_ROLE = Qt::UserRole;

    class entry {
    private:
        data_structures::weapon weapon;
        user_data::weapon_in_set values;
        data_structures::bowgun_state state; // of a bowgun, nothing fitted for the rest
        bool owned;
        std::optional<shown_songs> songs; // of a hunting horn
        // nothing until it is counted
        std::optional<user_data::weapon_damage> damage;

    public:
        entry(data_structures::weapon weapon, user_data::weapon_in_set values, const data_structures::bowgun_state& state, const bool owned, std::optional<shown_songs> songs)
            : weapon(std::move(weapon)), values(std::move(values)), state(state), owned(owned), songs(std::move(songs)) {
        }

        [[nodiscard]] const data_structures::weapon& get_weapon() const {
            return weapon;
        }

        [[nodiscard]] const user_data::weapon_in_set& get_values() const {
            return values;
        }

        [[nodiscard]] const data_structures::bowgun_state& get_state() const {
            return state;
        }

        [[nodiscard]] bool is_owned() const {
            return owned;
        }

        [[nodiscard]] const std::optional<shown_songs>& get_songs() const {
            return songs;
        }

        [[nodiscard]] const std::optional<user_data::weapon_damage>& get_damage() const {
            return damage;
        }

        // nothing when it could not be counted
        void set_damage(std::optional<user_data::weapon_damage> counted) {
            damage = std::move(counted);
        }
    };

private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    std::vector<data_structures::weapon> weapons;
    std::set<int> thresholds;
    user_data::owned_list owned;
    user_data::cost_choices choices;
    // of the rows shown
    data_structures::weapon_class shown_class{};
    std::vector<column> columns;
    // only of the shown class
    std::vector<entry> entries;
    user_data::hunted_monster monster;
    user_data::target against = user_data::target::none();
    damage_worker* worker;
    // the damage shown is of another monster, or not counted yet
    bool counting = false;
    std::map<std::pair<data_structures::weapon_class, user_data::hunted_monster>, std::shared_ptr<const damage_worker::results>> counted;
    // Blademaster and Gunner in the first rows, whatever the class
    bool with_kinds = false;

    [[nodiscard]] int kind_rows() const {
        return with_kinds ? HUNTER_KINDS : 0;
    }

    // the monster without what changes nothing for the shown class
    [[nodiscard]] user_data::hunted_monster counted_for() const;
    // of the entries against the monster, at once when it was counted before
    void count_damage();
    void take_damage(const damage_worker::results& damage);
    void tell_damage_changed();

    [[nodiscard]] QVariant kind_data(hunter_kind kind, column of, int role) const;

public:
    // armor as in damage_worker
    weapon_table_model(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, std::vector<data_structures::weapon> weapons,
                       std::set<int> thresholds, user_data::owned_list owned, user_data::cost_choices choices, QObject* parent,
                       const std::optional<user_data::worn_defence>& armor = std::nullopt);

    // the weapons and columns of this class
    void show_class(data_structures::weapon_class kind);

    // the damage against it, none before it is simulated
    void show_monster(const user_data::hunted_monster& hunted, const user_data::target& target);

    // before the first show_class
    void show_hunter_kinds();

    [[nodiscard]] const game_icons& get_icons() const {
        return *icons;
    }

    // nothing for a row of a weapon
    [[nodiscard]] std::optional<hunter_kind> kind_at(const int row) const {
        return row < kind_rows() ? std::optional(static_cast<hunter_kind>(row)) : std::nullopt;
    }

    // only of a row without a kind
    [[nodiscard]] const entry& entry_at(const int row) const {
        return entries.at(static_cast<std::size_t>(row - kind_rows()));
    }

    [[nodiscard]] int rarity_of(const entry& one) const {
        return game->weapon_rarity_of(one.get_weapon().get_id());
    }

    [[nodiscard]] weapon_pick pick_at(int row) const;

    [[nodiscard]] column column_at(const int section) const {
        return columns.at(static_cast<std::size_t>(section));
    }

    // nothing when the shown class has no such column
    [[nodiscard]] std::optional<int> section_of(column wanted) const;
    [[nodiscard]] std::optional<int> row_of(const weapon_pick& pick) const;

    [[nodiscard]] bool has_attribute(user_data::weapon_attribute kind) const;
    // what the cell shows, empty for the sharpness and the notes, which are pictures
    [[nodiscard]] std::vector<cell_piece> pieces_of(const QModelIndex& index) const;
    // by the value of the column alone, of two weapons
    [[nodiscard]] std::strong_ordering compare(int section, int left_row, int right_row) const;

    [[nodiscard]] int rowCount(const QModelIndex& parent) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

Q_SIGNALS:
    // of every row, after a while of counting
    void damage_shown();
};

#endif //SETSMITH_WEAPON_TABLE_MODEL_H
