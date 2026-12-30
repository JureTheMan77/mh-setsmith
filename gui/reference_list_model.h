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

#include "reference/reference_catalog.h"
#include "search_session/loaded_game.h"

class game_icons;

class reference_list_model : public QAbstractListModel {
    Q_OBJECT

private:
    // the text of a heading, or an entry of the catalog
    using list_row = std::variant<QString, const user_data::reference_entry*>;

    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    std::shared_ptr<const user_data::reference_catalog> catalog;
    std::vector<list_row> rows;
    std::map<int, QString> piece_types; // by the id of the piece
    mutable std::map<user_data::reference_subject, QIcon> drawn;

    [[nodiscard]] QIcon icon_of(const user_data::reference_subject& subject) const;

public:
    static constexpr int ICON_SIZE = 16;

    enum role {
        heading_role = Qt::UserRole + 1, // whether the row is a heading
        note_role // on the right of the row, may be empty
    };

    using QAbstractListModel::QAbstractListModel;

    // the name of a kind as its tab has it
    [[nodiscard]] static QString kind_name(user_data::reference_kind kind);

    // empties the list, nothing for no game
    void set_catalog(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons, std::shared_ptr<const user_data::reference_catalog> new_catalog);

    void show_kind(user_data::reference_kind kind);
    void show_hits(const std::vector<user_data::reference_hits>& hits);

    // nothing for a heading
    [[nodiscard]] std::optional<user_data::reference_subject> subject_at(const QModelIndex& index) const;
    // invalid for what the list does not show
    [[nodiscard]] QModelIndex row_of(const user_data::reference_subject& subject) const;

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;
};

#endif //SETSMITH_REFERENCE_LIST_MODEL_H
