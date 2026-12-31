//
// The list of the reference: everything of one kind, or what a search found with a heading above each kind
//

#ifndef SETSMITH_REFERENCE_LIST_MODEL_H
#define SETSMITH_REFERENCE_LIST_MODEL_H

#include <map>
#include <memory>
#include <optional>
#include <variant>
#include <vector>

#include <QAbstractListModel>
#include <QIcon>
#include <QString>
#include <QVariant>

#include "reference_data.h"
#include "search_session/weapon_attribute.h"

class reference_list_model : public QAbstractListModel {
    Q_OBJECT

private:
    // the text of a heading, or an entry of the catalog
    using list_row = std::variant<QString, const user_data::reference_entry*>;

    std::shared_ptr<const reference_data> source;
    std::vector<list_row> rows;
    std::map<int, QString> piece_types; // by the id of the piece
    bool of_search = false; // then a quest tells its giver too
    mutable std::map<user_data::reference_subject, QIcon> drawn;
    mutable std::map<user_data::weapon_attribute, QIcon> elements;

    [[nodiscard]] QIcon icon_of(const user_data::reference_subject& subject) const;
    [[nodiscard]] QString note_of(const user_data::reference_subject& subject) const;
    [[nodiscard]] QVariantList weakness_of(const user_data::reference_subject& subject) const;
    void add_quests(const std::vector<const user_data::reference_entry*>& quests);

public:
    static constexpr int ICON_SIZE = 16;

    enum role {
        heading_role = Qt::UserRole + 1, // whether the row is a heading
        note_role, // on the right of the row, may be empty
        weakness_role // the icons of the elements a monster is weak to, there instead of a note
    };

    using QAbstractListModel::QAbstractListModel;

    // the name of a kind as its tab has it
    [[nodiscard]] static QString kind_name(user_data::reference_kind kind);

    // empties the list, may be null
    void set_data(std::shared_ptr<const reference_data> new_source);

    // the quests have a heading above each section
    void show_kind(user_data::reference_kind kind, user_data::reference_order order, user_data::rank_filter filter);
    void show_hits(const std::vector<user_data::reference_hits>& hits);

    // nothing for a heading
    [[nodiscard]] std::optional<user_data::reference_subject> subject_at(const QModelIndex& index) const;
    // the first thing of the list, nothing for an empty one
    [[nodiscard]] std::optional<user_data::reference_subject> first_subject() const;
    // invalid for what the list does not show
    [[nodiscard]] QModelIndex row_of(const user_data::reference_subject& subject) const;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;
};

#endif //SETSMITH_REFERENCE_LIST_MODEL_H
