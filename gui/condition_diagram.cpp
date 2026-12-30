#include "condition_diagram.h"

#include <algorithm>
#include <memory>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>

#include "card_colours.h"
#include "count_box.h"
#include "group_label.h"
#include "diagram_layout.h"
#include "user_data/condition_edit.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int MARGIN = 6;
    constexpr int COLUMN_GAP = 28;
    constexpr int ROW_GAP = 4;

    QString path_text(const user_data::group_path& path) {
        QStringList parts;
        for (const std::size_t index : path) {
            parts << QString::number(index);
        }
        return parts.join('/');
    }

    // a disabled group on the way down, the top excluded, turns everything below it off
    bool switched_off(const user_data::condition_group& tree, const user_data::group_path& path) {
        const user_data::condition_group* group = &tree;
        for (const std::size_t index : path) {
            group = &group->get_groups().at(index);
            if (!group->is_enabled()) {
                return true;
            }
        }
        return false;
    }

    QFrame* frame_named(const char* name, QWidget* parent) {
        auto* frame = new QFrame(parent);
        frame->setObjectName(name);
        auto* layout = new QHBoxLayout(frame);
        layout->setContentsMargins(6, 2, 4, 2);
        layout->setSpacing(4);
        return frame;
    }

    void mark_node(QFrame* frame, const bool group, const bool selected, const bool invalid, const bool dimmed) {
        const QPalette palette = QApplication::palette();
        const QColor border = invalid ? bad_colour(palette) : selected ? highlight_colour(palette) : line_colour(palette);
        const QColor text = dimmed ? palette.color(QPalette::Disabled, QPalette::WindowText) : palette.color(QPalette::WindowText);
        frame->setStyleSheet(u"QFrame#%1 { border: %2px solid %3; border-radius: %4px; } QLabel, QLineEdit { color: %5; background: transparent; border: none; }"_s
                                 .arg(frame->objectName())
                                 .arg(selected || invalid ? 2 : 1)
                                 .arg(border.name())
                                 .arg(group ? 11 : 4)
                                 .arg(text.name()));
        frame->setProperty("group", group);
        frame->setProperty("selected", selected);
        frame->setProperty("invalid", invalid);
        frame->setProperty("dimmed", dimmed);
    }

    // the text of a step
    QString switched(const bool on, const QString& name) {
        return (on ? qtTrId("step.switch-on") : qtTrId("step.switch-off")).arg(name);
    }

    QToolButton* remove_button(QWidget* parent) {
        auto* button = new QToolButton(parent);
        button->setObjectName("node_remove");
        button->setText(u"✕"_s);
        button->setToolTip(qtTrId("common.remove"));
        button->setAutoRaise(true);
        return button;
    }

    QCheckBox* switch_box(const bool enabled, QWidget* parent) {
        auto* box = new QCheckBox(parent);
        box->setObjectName("node_enabled");
        box->setChecked(enabled);
        box->setToolTip(qtTrId("skills.include"));
        return box;
    }
}

condition_diagram::condition_diagram(QWidget* parent) : QWidget(parent) {
    show_tree(tree, selected, {});
}

void condition_diagram::tell(const user_data::condition_group& new_tree, const user_data::group_path& new_selected, const QString& step) {
    Q_EMIT edited(new_tree, new_selected, step.isEmpty() ? pending_rename : step);
}

user_data::group_path condition_diagram::selection_without(const user_data::group_path& path) const {
    const user_data::group_path parent(path.begin(), path.end() - 1);
    if (selected.size() >= path.size() && std::equal(path.begin(), path.end(), selected.begin())) {
        return parent;
    }
    user_data::group_path out = selected;
    // a later sibling of the removed group moves up by one
    if (out.size() > parent.size() && std::equal(parent.begin(), parent.end(), out.begin()) && out.at(parent.size()) > path.back()) {
        out.at(parent.size())--;
    }
    return out;
}

QFrame* condition_diagram::group_node(const user_data::group_path& path, const user_data::condition_group& group, const bool dimmed, const bool invalid) {
    QFrame* frame = frame_named("diagram_group", this);
    frame->setProperty("path", path_text(path));
    auto* layout = static_cast<QHBoxLayout*>(frame->layout());
    // an old node may still send while it goes, it then speaks of another tree
    const std::shared_ptr<const bool> alive = live;
    if (path.empty()) {
        layout->addWidget(new QLabel(qtTrId("skills.all-of"), frame));
    }
    else {
        QCheckBox* on = switch_box(group.is_enabled(), frame);
        layout->addWidget(on);
        connect(on, &QCheckBox::clicked, this, [this, path, alive](const bool checked) {
            if (*alive) {
                tell(user_data::with_group_enabled(tree, path, checked), selected, switched(checked, group_label(tree, path)));
            }
        });
        auto* name = new QLineEdit(QString::fromStdString(group.get_name()), frame);
        name->setObjectName("node_name");
        name->setPlaceholderText(unnamed_group_label(path));
        name->setFrame(false);
        name->setFixedWidth(90);
        layout->addWidget(name);
        // the typed name is in the tree at once, so that the next action of any node keeps it
        connect(name, &QLineEdit::textEdited, this, [this, path, alive](const QString& text) {
            if (*alive) {
                tree = user_data::with_name(tree, path, text.toStdString());
                pending_rename = qtTrId("step.rename").arg(group_label(tree, path));
            }
        });
        connect(name, &QLineEdit::editingFinished, this, [this, path, alive, name, before = group.get_name()] {
            if (*alive && name->text().toStdString() != before) {
                tree = user_data::with_name(tree, path, name->text().toStdString());
                tell(tree, selected, qtTrId("step.rename").arg(group_label(tree, path)));
            }
        });
        auto* count = new count_box(frame);
        count->setObjectName("node_at_least");
        const std::size_t children = group.get_leaves().size() + group.get_groups().size();
        count->addItem(qtTrId("skills.all-of"), -1);
        for (std::size_t needed = 1; needed <= std::max(children, group.get_at_least().value_or(0)); needed++) {
            count->addItem(u"≥%1"_s.arg(needed), static_cast<int>(needed));
        }
        count->setCurrentIndex(count->findData(group.get_at_least().has_value() ? static_cast<int>(group.get_at_least().value()) : -1));
        layout->addWidget(count);
        connect(count, &QComboBox::currentIndexChanged, this, [this, path, alive, count] {
            if (*alive) {
                const int needed = count->currentData().toInt();
                tell(user_data::with_at_least(tree, path, needed < 0 ? std::nullopt : std::optional<std::size_t>(needed)), selected,
                     needed < 0 ? qtTrId("step.all-in").arg(group_label(tree, path)) : qtTrId("step.at-least-in").arg(QString::number(needed), group_label(tree, path)));
            }
        });
        QToolButton* remove = remove_button(frame);
        layout->addWidget(remove);
        connect(remove, &QToolButton::clicked, this, [this, path, alive] {
            if (*alive) {
                tell(user_data::without_group(tree, path), selection_without(path), qtTrId("step.remove").arg(group_label(tree, path)));
            }
        });
    }
    auto* add = new QToolButton(frame);
    add->setObjectName("diagram_add");
    add->setText("+");
    add->setToolTip(qtTrId("skills.add-to-this-group"));
    add->setAutoRaise(true);
    layout->addWidget(add);
    connect(add, &QToolButton::clicked, this, [this, path, alive] {
        if (*alive) {
            tell(tree, path, {});
            Q_EMIT add_requested();
        }
    });
    if (invalid) {
        frame->setToolTip(qtTrId("skills.not-enough"));
    }
    mark_node(frame, true, path == selected, invalid, dimmed);
    // a press anywhere on the group selects it, also on its name, count or switch
    frame->installEventFilter(this);
    for (QWidget* part : frame->findChildren<QWidget*>()) {
        part->installEventFilter(this);
    }
    return frame;
}

QFrame* condition_diagram::leaf_node(const user_data::group_path& path, const std::size_t leaf, const bool dimmed) {
    const user_data::condition_leaf& one = user_data::group_at(tree, path).get_leaves().at(leaf);
    QFrame* frame = frame_named("diagram_leaf", this);
    frame->setProperty("path", path_text(path));
    frame->setProperty("leaf", static_cast<int>(leaf));
    auto* layout = static_cast<QHBoxLayout*>(frame->layout());
    const std::shared_ptr<const bool> alive = live;
    QCheckBox* on = switch_box(one.is_enabled(), frame);
    layout->addWidget(on);
    connect(on, &QCheckBox::clicked, this, [this, path, leaf, alive](const bool checked) {
        if (*alive) {
            tell(user_data::with_leaf_enabled(tree, path, leaf, checked), selected,
                 switched(checked, QString::fromStdString(user_data::group_at(tree, path).get_leaves().at(leaf).get_name())));
        }
    });
    layout->addWidget(new QLabel(QString::fromStdString(one.get_name()), frame));
    QToolButton* remove = remove_button(frame);
    layout->addWidget(remove);
    connect(remove, &QToolButton::clicked, this, [this, path, alive, name = one.get_name()] {
        if (*alive) {
            tell(user_data::with_leaf(tree, path, name, false), selected, qtTrId("step.remove").arg(QString::fromStdString(name)));
        }
    });
    mark_node(frame, false, false, false, dimmed);
    return frame;
}

void condition_diagram::show_tree(const user_data::condition_group& new_tree, const user_data::group_path& new_selected,
                                  const std::vector<user_data::group_path>& invalid) {
    if (!nodes.empty() && new_tree == tree) {
        // only the selection is new, the nodes stay, so that a press on one of them goes on
        selected = new_selected;
        for (const auto& [path, frame] : group_nodes) {
            mark_node(frame, true, path == selected, frame->property("invalid").toBool(), frame->property("dimmed").toBool());
        }
        return;
    }
    tree = new_tree;
    selected = new_selected;
    pending_rename.clear();
    // the old nodes may be in the middle of their own signal, so they go later and say nothing more
    *live = false;
    live = std::make_shared<bool>(true);
    for (QWidget* old : nodes) {
        old->hide();
        old->setParent(nullptr);
        old->deleteLater();
    }
    nodes.clear();
    group_nodes.clear();
    leaf_nodes.clear();

    const std::vector<diagram_place> places = layout_of(tree);
    std::vector<std::pair<QWidget*, const diagram_place*>> placed;
    for (const diagram_place& place : places) {
        QWidget* node = nullptr;
        const bool off = switched_off(tree, place.get_path());
        if (place.get_kind() == diagram_place::kind::group) {
            QFrame* frame = group_node(place.get_path(), user_data::group_at(tree, place.get_path()), off, std::ranges::contains(invalid, place.get_path()));
            group_nodes.emplace(place.get_path(), frame);
            node = frame;
        }
        else if (place.get_kind() == diagram_place::kind::leaf) {
            const bool leaf_off = off || !user_data::group_at(tree, place.get_path()).get_leaves().at(place.get_leaf()).is_enabled();
            QFrame* frame = leaf_node(place.get_path(), place.get_leaf(), leaf_off);
            leaf_nodes.emplace(std::make_pair(place.get_path(), place.get_leaf()), frame);
            node = frame;
        }
        else {
            auto* add = new QPushButton(qtTrId("skills.add-group"), this);
            add->setObjectName("diagram_add_group");
            const std::shared_ptr<const bool> alive = live;
            connect(add, &QPushButton::clicked, this, [this, alive] {
                if (*alive) {
                    user_data::group_path added = selected;
                    added.push_back(user_data::group_at(tree, selected).get_groups().size());
                    tell(user_data::with_group_added(tree, selected), added, qtTrId("step.add-group"));
                }
            });
            node = add;
        }
        nodes.push_back(node);
        placed.emplace_back(node, &place);
    }

    // every column as wide as its widest node, every row as high as the highest node
    std::vector<int> widths;
    int row_height = 0;
    int rows = 0;
    for (const auto& [node, place] : placed) {
        const QSize size = node->sizeHint();
        if (static_cast<int>(widths.size()) <= place->get_column()) {
            widths.resize(place->get_column() + 1, 0);
        }
        widths.at(place->get_column()) = std::max(widths.at(place->get_column()), size.width());
        row_height = std::max(row_height, size.height() + ROW_GAP);
        rows = std::max(rows, place->get_row() + 1);
    }
    std::vector<int> lefts(widths.size(), MARGIN);
    for (std::size_t column = 1; column < widths.size(); column++) {
        lefts.at(column) = lefts.at(column - 1) + widths.at(column - 1) + COLUMN_GAP;
    }
    for (const auto& [node, place] : placed) {
        const QSize size = node->sizeHint();
        node->setGeometry(lefts.at(place->get_column()), MARGIN + place->get_row() * row_height + (row_height - size.height()) / 2, size.width(), size.height());
        node->show();
    }
    content = QSize(lefts.back() + widths.back() + MARGIN, MARGIN * 2 + rows * row_height);
    // a group node is higher than the top, it is measured on one made and thrown away, empty and so with the wide border of an invalid group
    const std::unique_ptr<QFrame> probe(group_node({0}, user_data::condition_group::all_of({}), false, true));
    two_rows = MARGIN * 2 + 2 * std::max(row_height, probe->sizeHint().height() + ROW_GAP);
    setMinimumSize(content);
    updateGeometry();
    update();
}

QSize condition_diagram::sizeHint() const {
    // at least two rows, the first group added to an empty tree does not scroll
    return {content.width(), std::max(content.height(), two_rows)};
}

bool condition_diagram::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress) {
        const auto* widget = qobject_cast<const QWidget*>(watched);
        for (const auto& [path, frame] : group_nodes) {
            if (frame == watched) {
                tell(tree, path, {});
                return true;
            }
            if (widget != nullptr && frame->isAncestorOf(widget)) {
                // the part does its own work after the selection
                tell(tree, path, {});
                return false;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void condition_diagram::refresh_colours() {
    const auto mark_again = [](QFrame* frame) {
        mark_node(frame, frame->property("group").toBool(), frame->property("selected").toBool(), frame->property("invalid").toBool(), frame->property("dimmed").toBool());
    };
    for (const auto& [path, frame] : group_nodes) {
        mark_again(frame);
    }
    for (const auto& [place, frame] : leaf_nodes) {
        mark_again(frame);
    }
}

void condition_diagram::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setPen(QPen(line_colour(QApplication::palette()), 1));
    const auto connect_nodes = [&painter](const QWidget* parent, const QWidget* child) {
        const QRect from = parent->geometry();
        const QRect to = child->geometry();
        const int middle = from.right() + COLUMN_GAP / 2;
        QPainterPath line(QPointF(from.right() + 1, from.center().y()));
        line.lineTo(middle, from.center().y());
        line.lineTo(middle, to.center().y());
        line.lineTo(to.left() - 1, to.center().y());
        painter.drawPath(line);
    };
    for (const auto& [path, frame] : group_nodes) {
        const user_data::condition_group& group = user_data::group_at(tree, path);
        for (std::size_t leaf = 0; leaf < group.get_leaves().size(); leaf++) {
            connect_nodes(frame, leaf_nodes.at({path, leaf}));
        }
        for (std::size_t index = 0; index < group.get_groups().size(); index++) {
            user_data::group_path sub = path;
            sub.push_back(index);
            connect_nodes(frame, group_nodes.at(sub));
        }
    }
    if (!nodes.empty() && group_nodes.contains({})) {
        connect_nodes(group_nodes.at({}), nodes.back());
    }
}
