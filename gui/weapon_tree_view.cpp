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
#include "card_parts.h"
#include "condition_diagram.h"
#include "game_icons.h"
#include "icons.h"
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
    // between two lines that run side by side in one gap
    constexpr int TRACK_GAP = 6;
    constexpr int ICON = 24;
    constexpr int ATTRIBUTE_ICON = 16;
    constexpr int ARROW = 4;

    enum class mark { start, target, path, other, plain };

    void style_node(QFrame* frame, const mark how) {
        const QPalette palette = QApplication::palette();
        const QColor border = how == mark::start || how == mark::path ? highlight_colour(palette) : how == mark::target ? good_colour(palette) : line_colour(palette);
        // only the ways not taken are pale
        const QColor text = how == mark::other ? palette.color(QPalette::Disabled, QPalette::WindowText) : palette.color(QPalette::WindowText);
        QColor tint = highlight_colour(palette);
        tint.setAlphaF(frame->property("selected").toBool() ? 0.22F : 0.0F);
        frame->setStyleSheet(u"QFrame#%1 { border: %2px solid %3; border-radius: 4px; background: %5; } QLabel { color: %4; background: transparent; border: none; }"
                             " QLabel#node_mark { color: %6; }"_s
                                 .arg(frame->objectName())
                                 .arg(how == mark::other || how == mark::plain ? 1 : 2)
                                 .arg(border.name())
                                 .arg(text.name(), tint.name(QColor::HexArgb), muted_colour(palette).name()));
        frame->setProperty("mark", std::to_underlying(how));
    }
}

weapon_tree_view::weapon_tree_view(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, QWidget* parent)
    : QWidget(parent), game(std::move(game)), icons(std::move(icons)) {
    setObjectName("weapon_tree");
}

QFrame* weapon_tree_view::node_of(const int weapon_id, const bool owned, const bool target) {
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
    for (const user_data::attribute_value& value : game->weapon_stats_of(weapon_id).get_attributes()) {
        const QIcon icon = attribute_icon(value.get_kind(), *icons);
        QLabel* label = card_parts::pixmap_label([icon](const qreal ratio) { return icon.pixmap(QSize(ATTRIBUTE_ICON, ATTRIBUTE_ICON), ratio); }, QString(), ATTRIBUTE_ICON, frame);
        label->setObjectName("node_attribute");
        layout->addWidget(label);
    }
    const QStringList marks = (owned ? QStringList{qtTrId("owned.owned")} : QStringList()) + (target ? QStringList{qtTrId("weapon.goal")} : QStringList());
    if (!marks.empty()) {
        auto* word = new QLabel(u"(%1)"_s.arg(marks.join(", ")), frame);
        word->setObjectName("node_mark");
        layout->addWidget(word);
    }
    frame->installEventFilter(this);
    for (QWidget* part : frame->findChildren<QWidget*>()) {
        part->installEventFilter(this);
    }
    return frame;
}

void weapon_tree_view::show_tree(const user_data::weapon_tree_layout& layout, const int start_id, const std::vector<int>& path_ids, const std::set<int>& owned_ids, const int selected_id) {
    fill(layout, [&](const user_data::weapon_tree_node& node) {
        const int id = node.get_weapon_id();
        const bool target = node.get_level() == layout.get_target_level();
        QFrame* frame = node_of(id, owned_ids.contains(id), target);
        frame->setProperty("selected", id == selected_id);
        style_node(frame, target ? mark::target : id == start_id ? mark::start : std::ranges::contains(path_ids, id) ? mark::path : mark::other);
        return frame;
    });
}

void weapon_tree_view::show_family(const user_data::weapon_tree_layout& layout, const int weapon_id) {
    fill(layout, [&](const user_data::weapon_tree_node& node) {
        const bool own = node.get_weapon_id() == weapon_id;
        QFrame* frame = node_of(node.get_weapon_id(), false, false);
        frame->setProperty("selected", own);
        style_node(frame, own ? mark::start : mark::plain);
        return frame;
    });
}

int weapon_tree_view::centre_of(const int weapon_id) const {
    const auto found = nodes.find(weapon_id);
    return found != nodes.end() ? found->second->geometry().center().x() : 0;
}

void weapon_tree_view::fill(const user_data::weapon_tree_layout& layout, const std::function<QFrame*(const user_data::weapon_tree_node&)>& made) {
    // an old node may be in the middle of its click, so it goes later
    for (const auto& [id, frame] : nodes) {
        frame->hide();
        frame->setParent(nullptr);
        frame->deleteLater();
    }
    nodes.clear();
    rows.assign(static_cast<std::size_t>(layout.get_levels()), {});
    spans.clear();
    level_of.clear();
    edges = layout.get_edges();
    for (const user_data::weapon_tree_node& node : layout.get_nodes()) {
        QFrame* frame = made(node);
        nodes.emplace(node.get_weapon_id(), frame);
        rows.at(static_cast<std::size_t>(node.get_level())).push_back(frame);
        level_of.emplace(node.get_weapon_id(), node.get_level());
    }

    // the left edge of every node, the levels down to the weapon centred
    std::map<const QFrame*, int> lefts;
    const std::size_t upper = static_cast<std::size_t>(layout.get_target_level()) + 1;
    std::vector<int> widths;
    for (const std::vector<QFrame*>& level : rows | std::views::take(upper)) {
        widths.push_back(-NODE_GAP);
        for (const QFrame* frame : level) {
            widths.back() += frame->sizeHint().width() + NODE_GAP;
        }
    }
    const int upper_width = std::ranges::max(widths);
    for (const auto& [level, width] : std::views::zip(rows, widths)) {
        int left = (upper_width - width) / 2;
        for (const QFrame* frame : level) {
            lefts.emplace(frame, left);
            left += frame->sizeHint().width() + NODE_GAP;
        }
    }
    // below it each weapon stands over its own upgrades, one with two parents under the first
    std::map<int, std::vector<int>> below;
    std::set<int> placed;
    for (const auto& [from, to] : edges) {
        if (level_of.at(to) > layout.get_target_level() && level_of.at(to) == level_of.at(from) + 1 && placed.insert(to).second) {
            below[from].push_back(to);
        }
    }
    // one that comes only from a weapon higher up stands under the first of the level above
    for (const user_data::weapon_tree_node& node : layout.get_nodes()) {
        if (node.get_level() > layout.get_target_level() && !placed.contains(node.get_weapon_id())) {
            below[std::ranges::find(layout.get_nodes(), node.get_level() - 1, &user_data::weapon_tree_node::get_level)->get_weapon_id()].push_back(node.get_weapon_id());
        }
    }
    const auto children_width = [&](const auto& self, const int id) -> int {
        int out = -NODE_GAP;
        for (const int child : below[id]) {
            out += std::max(nodes.at(child)->sizeHint().width(), self(self, child)) + NODE_GAP;
        }
        return out;
    };
    const auto place_below = [&](const auto& self, const int id) -> void {
        int left = lefts.at(nodes.at(id)) + (nodes.at(id)->sizeHint().width() - children_width(children_width, id)) / 2;
        for (const int child : below[id]) {
            const int own = nodes.at(child)->sizeHint().width();
            const int whole = std::max(own, children_width(children_width, child));
            lefts.emplace(nodes.at(child), left + (whole - own) / 2);
            self(self, child);
            left += whole + NODE_GAP;
        }
    };
    for (const auto& [id, level] : level_of) {
        if (level == layout.get_target_level()) {
            place_below(place_below, id);
        }
    }

    const int first = std::ranges::min(lefts | std::views::values);
    int right = 0;
    for (const auto& [id, frame] : nodes) {
        const int left = MARGIN + lefts.at(frame) - first;
        frame->setGeometry(QRect(QPoint(left, 0), frame->sizeHint()));
        right = std::max(right, left + frame->width());
    }
    const std::vector<int> tracks = route_edges();
    int top = MARGIN;
    int bottom = 0;
    for (const auto& [level, count] : std::views::zip(rows, tracks)) {
        int height = 0;
        for (const QFrame* frame : level) {
            height = std::max(height, frame->sizeHint().height());
        }
        for (QFrame* frame : level) {
            frame->move(frame->x(), top + (height - frame->height()) / 2);
            frame->show();
        }
        spans.emplace_back(top, top + height - 1);
        bottom = top + height;
        top = bottom + LEVEL_GAP + TRACK_GAP * std::max(0, count - 1);
    }
    content = QSize(right + MARGIN, bottom + MARGIN);
    setFixedSize(content);
    updateGeometry();
    update();
}

QSize weapon_tree_view::sizeHint() const {
    return content;
}

bool weapon_tree_view::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress) {
        held_at = static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
        pulled = false;
    }
    if (event->type() == QEvent::MouseMove) {
        pulled = pulled || (static_cast<QMouseEvent*>(event)->globalPosition().toPoint() - held_at).manhattanLength() >= QApplication::startDragDistance();
    }
    if (event->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton && !pulled) {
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

std::vector<int> weapon_tree_view::route_edges() {
    // lines that lead to the same weapons share a track, all others keep apart
    struct bundle {
        qreal left;
        qreal right;
        std::vector<int*> tracks;
    };
    std::vector<std::map<std::set<int>, bundle>> gaps(rows.size());
    const auto run = [&gaps](const int gap, const std::set<int>& targets, const qreal from, const qreal to, int& track) {
        const auto [place, fresh] = gaps.at(gap).try_emplace(targets, std::min(from, to), std::max(from, to));
        place->second.left = std::min({place->second.left, from, to});
        place->second.right = std::max({place->second.right, from, to});
        place->second.tracks.push_back(&track);
    };
    std::map<int, std::set<int>> targets;
    for (const auto& [from, to] : edges) {
        if (level_of.at(to) > level_of.at(from)) {
            targets[from].insert(to);
            if (std::ranges::contains(edges, std::pair(to, from))) {
                targets[from].insert(from);
            }
        }
    }
    routes.clear();
    for (const auto& [from, to] : edges) {
        const int upper = level_of.at(from);
        const int lower = level_of.at(to);
        if (lower <= upper) {
            continue;
        }
        const qreal start = nodes.at(from)->geometry().center().x();
        const qreal end = nodes.at(to)->geometry().center().x();
        // a step of a pixel or two would only look crooked
        const qreal wanted = std::abs(start - end) <= 2 ? start : end;
        route& way = routes[{from, to}];
        way.lane = lower > upper + 1 ? free_lane(upper + 1, lower - 1, wanted) : wanted;
        run(upper, targets.at(from), start, way.lane, way.below);
        if (lower > upper + 1) {
            run(lower - 1, {to}, way.lane, end, way.above);
        }
        else {
            way.above = -1;
        }
    }
    std::vector<int> out;
    for (std::map<std::set<int>, bundle>& gap : gaps) {
        std::vector<bundle*> order;
        for (auto& [ends, one] : gap) {
            order.push_back(&one);
        }
        std::ranges::sort(order, {}, &bundle::left);
        std::vector<qreal> reached; // the right end of the last line on every track
        for (const bundle* one : order) {
            const auto free = std::ranges::find_if(reached, [&](const qreal end) { return end + TRACK_GAP <= one->left; });
            const auto track = static_cast<int>(free - reached.begin());
            if (free == reached.end()) {
                reached.push_back(one->right);
            }
            else {
                *free = one->right;
            }
            for (int* place : one->tracks) {
                *place = track;
            }
        }
        out.push_back(static_cast<int>(reached.size()));
    }
    return out;
}

std::vector<std::pair<std::pair<int, int>, QPainterPath>> weapon_tree_view::edge_paths() const {
    std::vector<std::pair<std::pair<int, int>, QPainterPath>> out;
    for (const auto& [from_id, to_id] : edges) {
        if (level_of.at(to_id) <= level_of.at(from_id)) {
            continue;
        }
        const QRect from = nodes.at(from_id)->geometry();
        const QRect to = nodes.at(to_id)->geometry();
        const int from_level = level_of.at(from_id);
        // down into the gap below the weapon, along a free lane past the levels between, then into the gap above the next one
        const route& way = routes.at({from_id, to_id});
        const auto height = [this](const int gap, const int track) { return spans.at(gap).second + 1 + LEVEL_GAP / 2.0 + TRACK_GAP * track; };
        QPainterPath line(QPointF(from.center().x(), from.bottom() + 1));
        line.lineTo(from.center().x(), height(from_level, way.below));
        line.lineTo(way.lane, height(from_level, way.below));
        if (way.above >= 0) {
            const qreal above = height(level_of.at(to_id) - 1, way.above);
            line.lineTo(way.lane, above);
            line.lineTo(to.center().x(), above);
        }
        line.lineTo(line.currentPosition().x(), to.top() - ARROW);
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
        const qreal end = line.currentPosition().x();
        QPainterPath head(QPointF(end, to.top() - 1));
        head.lineTo(end - ARROW, to.top() - 1 - ARROW);
        head.lineTo(end + ARROW, to.top() - 1 - ARROW);
        head.closeSubpath();
        painter.fillPath(head, colour);
        if (std::ranges::contains(edges, std::pair(edge.second, edge.first))) {
            const QRect from = nodes.at(edge.first)->geometry();
            QPainterPath tail(QPointF(from.center().x(), from.bottom() + 1));
            tail.lineTo(from.center().x() - ARROW, from.bottom() + 1 + ARROW);
            tail.lineTo(from.center().x() + ARROW, from.bottom() + 1 + ARROW);
            tail.closeSubpath();
            painter.fillPath(tail, colour);
        }
    }
}
