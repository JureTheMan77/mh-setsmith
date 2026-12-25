#include "weapon_tree_view.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <ranges>
#include <utility>

#include <QApplication>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "card_colours.h"
#include "condition_diagram.h"
#include "game_icons.h"
#include "rarity_colors.h"
#include "ratio_label.h"
#include "shown_gear.h"
#include "user_data/weapon_paths.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    constexpr int NODE_GAP = 16;
    // room for a line around the outer nodes
    constexpr int MARGIN = NODE_GAP / 2 + 2;
    constexpr int LEVEL_GAP = 22;
    constexpr int ICON = 24;
    constexpr int ARROW = 4;

    enum class mark { start, target, path, other };

    void style_node(QFrame* frame, const mark how) {
        const QPalette palette = QApplication::palette();
        const QColor border = how == mark::start ? highlight_colour(palette) : how == mark::target ? good_colour(palette) : line_colour(palette);
        const QColor text = how == mark::other ? palette.color(QPalette::Disabled, QPalette::WindowText) : palette.color(QPalette::WindowText);
        frame->setStyleSheet(u"QFrame#%1 { border: %2px solid %3; border-radius: 4px; } QLabel { color: %4; background: transparent; border: none; }"_s
                                 .arg(frame->objectName())
                                 .arg(how == mark::other ? 1 : 2)
                                 .arg(border.name())
                                 .arg(text.name()));
        frame->setProperty("mark", std::to_underlying(how));
    }
}

weapon_tree_view::weapon_tree_view(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, QWidget* parent)
    : QWidget(parent), game(std::move(game)), icons(std::move(icons)) {
    setObjectName("weapon_tree");
}

QFrame* weapon_tree_view::node_of(const int weapon_id, const bool owned) {
    const data_structures::weapon_tree& weapons = game->get_weapons();
    const data_structures::weapon& weapon = user_data::weapon_by_id(weapons, weapon_id);
    auto* frame = new QFrame(this);
    frame->setObjectName(u"weapon_node_%1"_s.arg(weapon_id));
    frame->setProperty("owned", owned);
    show_gear(frame, user_data::gear_ref(user_data::gear_kind::weapon, weapon_id));
    frame->setCursor(Qt::PointingHandCursor);
    auto* layout = new QHBoxLayout(frame);
    layout->setContentsMargins(4, 2, 6, 2);
    layout->setSpacing(4);
    layout->addWidget(new ratio_label(std::bind_front(&game_icons::weapon, icons, weapon.get_class(), rarity_color(game->weapon_rarity_of(weapon_id)), ICON),
                                      ICON, frame));
    layout->addWidget(new QLabel(QString::fromStdString(weapon.get_name()), frame));
    const std::vector<data_structures::step_kind> starts = weapons.starts_of(weapon_id);
    if (starts == std::vector{data_structures::step_kind::draw}) {
        layout->addWidget(new QLabel("?", frame));
    }
    else if (!starts.empty()) {
        auto* forge = new QLabel(u"⚒"_s, frame);
        forge->setToolTip("Forge");
        layout->addWidget(forge);
    }
    if (owned) {
        auto* have = new QLabel("Have", frame);
        have->setObjectName("node_have");
        layout->addWidget(have);
    }
    frame->installEventFilter(this);
    for (QWidget* part : frame->findChildren<QWidget*>()) {
        part->installEventFilter(this);
    }
    return frame;
}

void weapon_tree_view::show_tree(const user_data::weapon_tree_layout& layout, const int start_id, const std::vector<int>& path_ids, const std::set<int>& owned_ids) {
    // an old node may be in the middle of its click, so it goes later
    for (const auto& [id, frame] : nodes) {
        frame->hide();
        frame->setParent(nullptr);
        frame->deleteLater();
    }
    nodes.clear();
    rows.clear();
    spans.clear();
    level_of.clear();
    edges = layout.get_edges();
    std::vector<std::vector<QFrame*>> levels(layout.get_levels());
    int target = -1;
    for (const user_data::weapon_tree_node& node : layout.get_nodes()) {
        QFrame* frame = node_of(node.get_weapon_id(), owned_ids.contains(node.get_weapon_id()));
        nodes.emplace(node.get_weapon_id(), frame);
        levels.at(node.get_level()).push_back(frame);
        level_of.emplace(node.get_weapon_id(), node.get_level());
        target = node.get_level() == layout.get_levels() - 1 ? node.get_weapon_id() : target;
    }
    for (const auto& [id, frame] : nodes) {
        const mark how = id == target ? mark::target : id == start_id ? mark::start : std::ranges::contains(path_ids, id) ? mark::path : mark::other;
        style_node(frame, how);
        // the ends are told by a word too, not only by the colour of the border
        if (how == mark::start || how == mark::target) {
            auto* word = new QLabel(how == mark::start ? "Start" : "Goal", frame);
            word->setObjectName("node_mark");
            QFont bold = word->font();
            bold.setBold(true);
            word->setFont(bold);
            frame->layout()->addWidget(word);
            word->installEventFilter(this);
        }
    }

    // every level centred, as high as its highest node
    std::vector<int> widths;
    int widest = 0;
    for (const std::vector<QFrame*>& level : levels) {
        int width = 0;
        for (const QFrame* frame : level) {
            width += frame->sizeHint().width() + (width > 0 ? NODE_GAP : 0);
        }
        widths.push_back(width);
        widest = std::max(widest, width);
    }
    int top = MARGIN;
    for (const auto& [level, width] : std::views::zip(levels, widths)) {
        int left = MARGIN + (widest - width) / 2;
        int height = 0;
        for (const QFrame* frame : level) {
            height = std::max(height, frame->sizeHint().height());
        }
        for (QFrame* frame : level) {
            const QSize size = frame->sizeHint();
            frame->setGeometry(left, top + (height - size.height()) / 2, size.width(), size.height());
            frame->show();
            left += size.width() + NODE_GAP;
        }
        spans.emplace_back(top, top + height - 1);
        top += height + LEVEL_GAP;
    }
    rows = std::move(levels);
    content = QSize(widest + 2 * MARGIN, top - LEVEL_GAP + MARGIN);
    setFixedSize(content);
    updateGeometry();
    update();
}

QSize weapon_tree_view::sizeHint() const {
    return content;
}

bool weapon_tree_view::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
        const auto* widget = qobject_cast<const QWidget*>(watched);
        for (const auto& [id, frame] : nodes) {
            if (frame == watched || (widget != nullptr && frame->isAncestorOf(widget))) {
                Q_EMIT clicked(id);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

qreal weapon_tree_view::free_lane(const int first, const int last, const qreal wanted) const {
    std::vector<qreal> candidates = {wanted};
    for (int level = first; level <= last; level++) {
        for (const QFrame* frame : rows.at(level)) {
            candidates.push_back(frame->geometry().left() - NODE_GAP / 2.0);
            candidates.push_back(frame->geometry().right() + 1 + NODE_GAP / 2.0);
        }
    }
    const auto free = [this, first, last](const qreal x) {
        for (int level = first; level <= last; level++) {
            for (const QFrame* frame : rows.at(level)) {
                if (x >= frame->geometry().left() - 1 && x <= frame->geometry().right() + 1) {
                    return false;
                }
            }
        }
        return true;
    };
    qreal best = MARGIN / 2.0;
    for (const qreal x : candidates) {
        if (free(x) && (!free(best) || std::abs(x - wanted) < std::abs(best - wanted))) {
            best = x;
        }
    }
    return best;
}

std::vector<std::pair<std::pair<int, int>, QPainterPath>> weapon_tree_view::edge_paths() const {
    std::vector<std::pair<std::pair<int, int>, QPainterPath>> out;
    for (const auto& [from_id, to_id] : edges) {
        if (!nodes.contains(from_id) || !nodes.contains(to_id)) {
            continue;
        }
        const QRect from = nodes.at(from_id)->geometry();
        const QRect to = nodes.at(to_id)->geometry();
        const int from_level = level_of.at(from_id);
        const int to_level = level_of.at(to_id);
        // down into the gap below the weapon, along a free lane past the levels between, then into the gap above the next one
        const qreal below = spans.at(from_level).second + 1 + LEVEL_GAP / 2.0;
        const qreal above = spans.at(to_level).first - LEVEL_GAP / 2.0;
        const qreal lane = to_level > from_level + 1 ? free_lane(from_level + 1, to_level - 1, to.center().x()) : to.center().x();
        QPainterPath line(QPointF(from.center().x(), from.bottom() + 1));
        line.lineTo(from.center().x(), below);
        line.lineTo(lane, below);
        line.lineTo(lane, above);
        line.lineTo(to.center().x(), above);
        line.lineTo(to.center().x(), to.top() - ARROW);
        out.emplace_back(std::make_pair(from_id, to_id), line);
    }
    return out;
}

void weapon_tree_view::refresh_colours() {
    for (const auto& [id, frame] : nodes) {
        style_node(frame, static_cast<mark>(frame->property("mark").toInt()));
    }
}

void weapon_tree_view::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor colour = line_colour(QApplication::palette());
    painter.setPen(QPen(colour, 1));
    painter.setBrush(Qt::NoBrush);
    for (const auto& [edge, line] : edge_paths()) {
        painter.drawPath(line);
        const QRect to = nodes.at(edge.second)->geometry();
        QPainterPath head(QPointF(to.center().x(), to.top() - 1));
        head.lineTo(to.center().x() - ARROW, to.top() - 1 - ARROW);
        head.lineTo(to.center().x() + ARROW, to.top() - 1 - ARROW);
        head.closeSubpath();
        painter.fillPath(head, colour);
    }
}
