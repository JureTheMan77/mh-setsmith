//
// The chains to the weapon of a card as a tree: the roots on top, the weapon at the bottom, a node per weapon.
//

#ifndef SETSMITH_WEAPON_TREE_VIEW_H
#define SETSMITH_WEAPON_TREE_VIEW_H

#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include <QSize>
#include <QWidget>

#include "recolourable.h"
#include "search_session/loaded_game.h"
#include "search_session/weapon_tree_layout.h"

class QFrame;
class QPainterPath;
class game_icons;

// a click on a node tells its weapon, the section decides what it means
class weapon_tree_view : public QWidget, public recolourable {
    Q_OBJECT

private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    std::map<int, QFrame*> nodes;
    std::vector<std::pair<int, int>> edges;
    // the nodes by level, each level's top and bottom and the level of each weapon
    std::vector<std::vector<QFrame*>> rows;
    std::vector<std::pair<int, int>> spans;
    std::map<int, int> level_of;
    QSize content;

    [[nodiscard]] QFrame* node_of(int weapon_id, bool owned, bool target);
    // the x nearest to wanted where a line passes the levels first to last without touching a node
    [[nodiscard]] qreal free_lane(int first, int last, qreal wanted) const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

public:
    weapon_tree_view(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, QWidget* parent = nullptr);

    void refresh_colours() override;

    // the weapon of the set and the path to it stand out, the rest is dimmed; the selected one lies on a tint
    void show_tree(const user_data::weapon_tree_layout& layout, int start_id, const std::vector<int>& path_ids, const std::set<int>& owned_ids, int selected_id = -1);

    [[nodiscard]] QSize sizeHint() const override;

    // the line of every edge as it is drawn, from the weapon to the one it upgrades into
    [[nodiscard]] std::vector<std::pair<std::pair<int, int>, QPainterPath>> edge_paths() const;

Q_SIGNALS:
    void clicked(int weapon_id);
};

#endif //SETSMITH_WEAPON_TREE_VIEW_H
