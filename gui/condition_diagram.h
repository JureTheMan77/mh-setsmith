//
// The condition tree as a diagram: the top on the left, lines to the thresholds and groups on the right, laid out by layout_of
//

#ifndef SETSMITH_CONDITION_DIAGRAM_H
#define SETSMITH_CONDITION_DIAGRAM_H

#include <cstddef>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include <QString>
#include <QWidget>

#include "recolourable.h"
#include "user_data/condition_group.h"
#include "user_data/condition_tree.h"

class QFrame;

// a click on a group selects it, the buttons of a node change the tree; the diagram tells the new tree and shows it after show_tree
class condition_diagram : public QWidget, public recolourable {
    Q_OBJECT

private:
    user_data::condition_group tree = user_data::condition_group::all_of({});
    user_data::group_path selected;
    // the nodes of the shown tree, a leaf by its group and index
    std::map<user_data::group_path, QFrame*> group_nodes;
    std::map<std::pair<user_data::group_path, std::size_t>, QFrame*> leaf_nodes;
    // the frames of the nodes and Add Group, rebuilt by show_tree
    std::vector<QWidget*> nodes;
    QSize content;
    // two rows, one of them with a group, also while the tree has no group
    int two_rows = 0;
    // false once the nodes it was handed to are replaced
    std::shared_ptr<bool> live = std::make_shared<bool>(true);
    // the step of a name typed but not finished, which the next action of any node carries
    QString pending_rename;

    QFrame* group_node(const user_data::group_path& path, const user_data::condition_group& group, bool dimmed, bool invalid);
    QFrame* leaf_node(const user_data::group_path& path, std::size_t leaf, bool dimmed);
    // step is the text of the change for the history, empty for a selection
    void tell(const user_data::condition_group& new_tree, const user_data::group_path& new_selected, const QString& step);
    // the selection after the group at path is gone
    [[nodiscard]] user_data::group_path selection_without(const user_data::group_path& path) const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

public:
    explicit condition_diagram(QWidget* parent = nullptr);

    void refresh_colours() override;

    // selected is the group the list adds to, invalid ones are marked
    void show_tree(const user_data::condition_group& new_tree, const user_data::group_path& new_selected, const std::vector<user_data::group_path>& invalid);

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    // the + of a group, after it selected the group
    void add_requested();
    void edited(const user_data::condition_group& tree, const user_data::group_path& selected, const QString& step);
};

#endif //SETSMITH_CONDITION_DIAGRAM_H
