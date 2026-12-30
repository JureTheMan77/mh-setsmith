//
// The upgrade tree around one weapon: every way to it above, everything it becomes below; a wide one is pulled sideways or scrolled
//

#ifndef SETSMITH_WEAPON_FAMILY_H
#define SETSMITH_WEAPON_FAMILY_H

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QScrollArea>

#include "reference_data.h"

class weapon_tree_view;

class weapon_family : public QScrollArea {
    Q_OBJECT

private:
    weapon_tree_view* tree = nullptr;
    int weapon;
    // the weapon stays in the middle until the user scrolls
    bool scrolled = false;
    // where the background is held
    std::optional<int> held;

    void let_go();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

public:
    weapon_family(const std::shared_ptr<const reference_data>& data, int weapon, QWidget* parent);

    // from a weapon to the one it upgrades into
    [[nodiscard]] const std::vector<std::pair<int, int>>& edges() const;

Q_SIGNALS:
    // another weapon than its own
    void clicked(int weapon_id);
};

#endif //SETSMITH_WEAPON_FAMILY_H
