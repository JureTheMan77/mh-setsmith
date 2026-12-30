//
// The upgrades around a weapon as a tree: the ways to it above, what it becomes below, a node per weapon.
//

#ifndef SETSMITH_WEAPON_TREE_VIEW_H
#define SETSMITH_WEAPON_TREE_VIEW_H

#include <functional>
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
    // for every drawn edge the x of its passage and its track in the gap under its weapon and in the one over the next
    struct route {
        qreal lane = 0;
        int below = 0;
        int above = 0;
    };
    std::map<std::pair<int, int>, route> routes;
    QSize content;
    // where a node is held; a pull that began on it is no click
    QPoint held_at;
    bool pulled = false;

    // new nodes for the layout, all in their places
    void fill(const user_data::weapon_tree_layout& layout, const std::function<QFrame*(const user_data::weapon_tree_node&)>& made);

    // the routes once every node has its x, gives the number of tracks in the gap under each level
    [[nodiscard]] std::vector<int> route_edges();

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

    // everything around the weapon, only it stands out
    void show_family(const user_data::weapon_tree_layout& layout, int weapon_id);

    [[nodiscard]] const std::vector<std::pair<int, int>>& get_edges() const {
        return edges;
    }

    // the middle of its node, nothing drawn gives 0
    [[nodiscard]] int centre_of(int weapon_id) const;

    [[nodiscard]] QSize sizeHint() const override;

    // the line of every edge as it is drawn, from the weapon to the one it upgrades into; an upgrade back up shares the line of its reverse
    [[nodiscard]] std::vector<std::pair<std::pair<int, int>, QPainterPath>> edge_paths() const;

Q_SIGNALS:
    void clicked(int weapon_id);
};

#endif //SETSMITH_WEAPON_TREE_VIEW_H
