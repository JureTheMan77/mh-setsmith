#ifndef SETSMITH_OWNED_MODEL_H
#define SETSMITH_OWNED_MODEL_H

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractListModel>
#include <QIcon>
#include <QStringList>

#include "game_icons.h"
#include "owned_item.h"
#include "owned_kind.h"

// one list of the owned page; an edit leaves the shown rows as they are until the next filter
class owned_model : public QAbstractListModel {
    Q_OBJECT

public:
    enum role {
        count_role = Qt::UserRole + 1, // a material, a decoration in the box and pouch
        attached_role, // a decoration in the equipment
        level_role, // a piece as the save keeps it, the game shows one more
        highest_level_role,
        stage_role, // a bowgun, 0 to 4, the game shows one more
        attachments_role, // a bowgun, bit 1 << bowgun_attachment of each
        weapon_class_role, // a bowgun
        kind_role,
        owned_role,
        value_role // the text on the right of the row
    };

    enum class order { game, name, count, recipes };

private:
    owned_kind kind;
    std::vector<owned_item> items;
    // the rows by their place in items
    std::vector<std::size_t> shown;
    std::shared_ptr<const game_icons> icons;
    mutable std::map<std::size_t, QIcon> drawn;
    std::string find;
    order sort = order::game;

    void refilter();
    [[nodiscard]] QIcon icon_of(std::size_t item) const;

public:
    explicit owned_model(owned_kind kind, QObject* parent = nullptr);

    // the sorts this kind offers, in the order of the box
    [[nodiscard]] static std::vector<std::pair<QString, order>> orders(owned_kind kind);

    void set_items(std::vector<owned_item> items, std::shared_ptr<const game_icons> icons);

    // shows the owned rows anew, one whose mark or count was removed goes
    void set_filter(const QString& find, order sort);

    // the same without a change of the filter, nothing when every shown row is still owned
    void drop_lost();

    // of all items, shown or not
    [[nodiscard]] int owned_count() const;

    // the items not owned in game order, each with its icon, none without icons
    [[nodiscard]] std::vector<std::pair<std::string, QIcon>> missing() const;

    // owns the items of these names, so many of a material or decoration, and shows the rows anew, returns the first of them in the list
    QModelIndex add_owned(const std::vector<std::pair<std::string, int>>& names);

    // all items, shown or not, none without game data
    [[nodiscard]] std::size_t item_count() const {
        return items.size();
    }

    // nothing before the first items
    [[nodiscard]] const std::shared_ptr<const game_icons>& get_icons() const {
        return icons;
    }

    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

Q_SIGNALS:
    // a change of the player, to be written at once
    void edited(const owned_item& item);
    // items the player added, to be written at once in one write
    void added(const std::vector<owned_item>& items);
};

#endif //SETSMITH_OWNED_MODEL_H
