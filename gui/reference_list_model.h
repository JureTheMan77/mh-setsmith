//
// The list of the reference: everything of one kind, the quests and what a search found in groups that fold
//

#ifndef SETSMITH_REFERENCE_LIST_MODEL_H
#define SETSMITH_REFERENCE_LIST_MODEL_H

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <QAbstractItemModel>
#include <QIcon>
#include <QString>
#include <QVariant>

#include "reference_data.h"
#include "search_session/weapon_attribute.h"

class reference_list_model : public QAbstractItemModel {
    Q_OBJECT

private:
    struct entry_group {
        QString name;
        std::vector<const user_data::reference_entry*> entries;
    };

    std::shared_ptr<const reference_data> source;
    std::vector<entry_group> groups; // only one without a name when nothing folds
    bool folds = false;
    std::map<int, QString> piece_types; // by the id of the piece
    std::set<int> cleared; // the bits of the quests in the save
    bool of_search = false; // then a quest tells its giver too
    mutable std::map<user_data::reference_subject, QIcon> drawn;
    mutable std::map<user_data::weapon_attribute, QIcon> elements;

    [[nodiscard]] QIcon icon_of(const user_data::reference_subject& subject) const;
    [[nodiscard]] QString note_of(const user_data::reference_subject& subject) const;
    [[nodiscard]] QVariant targets_of(const user_data::reference_subject& subject) const;
    [[nodiscard]] QVariantList weakness_of(const user_data::reference_subject& subject) const;
    // nothing for a heading
    [[nodiscard]] const user_data::reference_entry* entry_at(const QModelIndex& index) const;
    void add_quests(const std::vector<const user_data::reference_entry*>& quests);

public:
    static constexpr int ICON_SIZE = 16;
    static constexpr int TARGET_SIZE = 24;

    enum role {
        heading_role = Qt::UserRole + 1, // whether the row is a heading
        group_role, // the name of a heading without its count
        note_role, // on the right of the row, may be empty
        weakness_role, // the icons of the elements a monster is weak to, there instead of a note
        targets_role, // the target_marks of a quest, empty for one that wants no monster
        cleared_role, // whether the hunter cleared the quest
        tall_role // whether the row has a second line for the icons and the note
    };

    using QAbstractItemModel::QAbstractItemModel;

    // the name of a kind as its tab has it
    [[nodiscard]] static QString kind_name(user_data::reference_kind kind);

    // empties the list, may be null
    void set_data(std::shared_ptr<const reference_data> new_source);

    // by user_data::quest_page::get_clear_bit
    void set_cleared(std::set<int> bits);

    // the quests are in a group for each section
    void show_kind(user_data::reference_kind kind, user_data::reference_order order, user_data::rank_filter filter);
    void show_hits(const std::vector<user_data::reference_hits>& hits);

    // nothing for a heading
    [[nodiscard]] std::optional<user_data::reference_subject> subject_at(const QModelIndex& index) const;
    // the first thing of the list, nothing for an empty one
    [[nodiscard]] std::optional<user_data::reference_subject> first_subject() const;
    // invalid for what the list does not show
    [[nodiscard]] QModelIndex row_of(const user_data::reference_subject& subject) const;

    // whether the rows are in groups
    [[nodiscard]] bool is_grouped() const {
        return folds;
    }

    [[nodiscard]] QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    using QObject::parent;
    [[nodiscard]] QModelIndex parent(const QModelIndex& index) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;
};

#endif //SETSMITH_REFERENCE_LIST_MODEL_H
