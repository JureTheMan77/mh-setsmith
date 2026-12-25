#include "weapon_section.h"

#include <optional>
#include <ranges>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QEvent>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStringList>
#include <QVBoxLayout>

#include "bowgun_attachment_boxes.h"
#include "cost_section.h"
#include "cost_text.h"
#include "fitted_scroll_area.h"
#include "owned_state.h"
#include "search_session/weapon_choice.h"
#include "user_data/weapon_paths.h"
#include "search_session/weapon_tree_layout.h"
#include "weapon_dialog.h"
#include "weapon_tree_view.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    QString kind_name(const data_structures::weapon_tree& weapons, const int weapon_id, const data_structures::step_kind kind) {
        return kind == data_structures::step_kind::upgrade ? u"→"_s : QString::fromStdString(user_data::start_text(weapons, weapon_id, kind));
    }

    QString button_name(const data_structures::step_kind kind) {
        return kind == data_structures::step_kind::draw ? u"start_draw"_s : "start_" + QString::fromStdString(user_data::start_kind_text(kind)).toLower();
    }

    // where the only ways to the weapon begin when all of them wait for the player
    std::optional<int> waiting_start(const user_data::cost_row* row) {
        if (row == nullptr || row->get_chosen() || row->get_options().empty()) {
            return std::nullopt;
        }
        const auto& path = std::get<user_data::weapon_path>(row->get_options().front().get_way());
        return path.get_chain().at(path.get_start_index());
    }

    const user_data::cost_row* weapon_row(const std::optional<user_data::set_cost>& computed) {
        const user_data::cost_row* row = nullptr;
        if (computed) {
            for (const user_data::cost_row& each : computed->get_rows()) {
                row = each.get_kind() == user_data::cost_row_kind::weapon ? &each : row;
            }
        }
        return row;
    }
}

weapon_section::weapon_section(cost_section* cost, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons,
                               const bool blademaster, const int set_slots, const std::optional<QString>& no_weapon,
                               const std::vector<data_structures::skill_threshold>& thresholds, owned_state* owned, QWidget* parent)
    : QWidget(parent), cost(cost), game(std::move(game)), icons(std::move(icons)), no_weapon(no_weapon), thresholds(thresholds),
      offered(user_data::swap_weapons(this->game->get_weapons(), !blademaster, set_slots)), owned(owned) {
    setObjectName("weapon_section");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 4, 0, 4);
    layout->setSpacing(6);
    auto* top = new QHBoxLayout();
    top->setSpacing(8);
    top->addWidget(new QLabel("Weapon", this));
    chosen = new QLabel(this);
    chosen->setObjectName("weapon_chosen");
    chosen->setTextFormat(Qt::PlainText);
    top->addWidget(chosen);
    change = new QPushButton("Change…", this);
    change->setObjectName("change_weapon");
    change->setAccessibleName("Change weapon");
    connect(change, &QPushButton::clicked, this, &weapon_section::open_dialog);
    top->addWidget(change);
    top->addStretch(1);
    auto* limits = new QLabel(u"%1, ≥ %2 %3"_s.arg(blademaster ? "blademaster" : "gunner").arg(set_slots).arg(set_slots == 1 ? "slot" : "slots"), this);
    limits->setObjectName("weapon_limits");
    limits->setEnabled(false);
    top->addWidget(limits);
    layout->addLayout(top);
    body = new QHBoxLayout();
    body->setSpacing(16);
    scroll = new fitted_scroll_area(this);
    scroll->setObjectName("weapon_tree_scroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(false);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    tree = new weapon_tree_view(this->game, this->icons, scroll);
    scroll->setWidget(tree);
    // setWidget fills the tree, it lies on the card instead
    tree->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    scroll->installEventFilter(this);
    connect(tree, &weapon_tree_view::clicked, this, &weapon_section::click_node);
    body->addWidget(scroll, 0, Qt::AlignTop);
    layout->addLayout(body);
    show_name();
    connect(cost, &cost_section::computed, this, [this] {
        shown.reset();
        show_name();
        if (isHidden()) {
            stale = true;
            return;
        }
        redraw();
    });
}

void weapon_section::show_name() {
    const std::optional<int> id = cost->get_weapon_id();
    chosen->setText(id ? QString::fromStdString(user_data::weapon_by_id(game->get_weapons(), *id).get_name()) : no_weapon.value_or(QString()));
}

void weapon_section::open_dialog() {
    const user_data::owned_list nothing({}, {}, {}, {});
    auto* dialog = new weapon_dialog(game, icons, offered, thresholds, owned != nullptr ? owned->get() : nothing, cost->get_choices(), cost->get_weapon_id(), no_weapon.has_value(), this);
    connect(dialog, &weapon_dialog::chosen, this, [this](const std::optional<int> id) {
        if (id != cost->get_weapon_id()) {
            cost->choose_weapon(id);
        }
    });
    dialog->open();
}

void weapon_section::keep_weapon() {
    change->setEnabled(false);
    change->setToolTip("After the search");
}

void weapon_section::setVisible(const bool visible) {
    QWidget::setVisible(visible);
    if (visible && stale) {
        redraw();
    }
}

void weapon_section::redraw() {
    stale = false;
    if (content != nullptr) {
        body->removeWidget(content);
        content->hide();
        content->deleteLater();
    }
    content = new QWidget(this);
    body->addWidget(content, 1, Qt::AlignTop);
    QStringList out = {"Weapon " + chosen->text()};
    const std::optional<int> weapon_id = cost->get_weapon_id();
    const std::optional<user_data::set_cost>& computed = cost->get_cost();
    if (!weapon_id) {
        scroll->hide();
        lines = out.join("\n");
        return;
    }
    const user_data::cost_row* row = weapon_row(computed);
    auto* grid = new QGridLayout(content);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(4);
    grid->setColumnStretch(1, 1);
    const data_structures::weapon_tree& weapons = game->get_weapons();
    std::optional<user_data::weapon_path> path;
    if (row != nullptr && row->is_owned()) {
        path = user_data::weapon_path({*weapon_id}, 0, data_structures::step_kind::owned);
    }
    else if (row != nullptr && row->get_chosen()) {
        path = std::get<user_data::weapon_path>(row->get_options().at(*row->get_chosen()).get_way());
    }
    const user_data::weapon_tree_layout shape = user_data::layout_chains(weapons.chains_to(*weapon_id));
    std::set<int> owned_ids;
    for (const user_data::weapon_tree_node& node : shape.get_nodes()) {
        if (owned != nullptr && user_data::owned_copy(owned->get(), user_data::weapon_by_id(weapons, node.get_weapon_id()))) {
            owned_ids.insert(node.get_weapon_id());
        }
    }
    // a node with no way of its own, or one that waits for the player, stands in for the start until a way from it is taken
    const std::optional<int> offered_start = shown ? shown : waiting_start(row);
    const bool only_offered = offered_start && (row == nullptr || !row->is_owned()) && (!path || *offered_start != path->get_chain().at(path->get_start_index()));
    std::vector<int> path_ids;
    if (path) {
        path_ids.assign(path->get_chain().begin() + path->get_start_index(), path->get_chain().end());
    }
    tree->show_tree(shape, only_offered ? *offered_start : path ? path_ids.front() : -1, path_ids, owned_ids);
    scroll->show();
    fit_scroll();
    if (!path && !only_offered) {
        grid->addWidget(new QLabel("Cost unknown", content), 0, 0);
        out.append("Cost unknown");
        lines = out.join("\n");
        return;
    }
    const int start_id = only_offered ? *offered_start : path->get_chain().at(path->get_start_index());
    const QString start_name = QString::fromStdString(user_data::weapon_by_id(weapons, start_id).get_name());
    auto* start = new QLabel("Start: " + start_name, content);
    start->setObjectName("weapon_start");
    grid->addWidget(start, 0, 0);
    out.append(start->text());
    auto* kinds = new QHBoxLayout();
    kinds->setSpacing(14);
    std::vector<data_structures::step_kind> offered = weapons.starts_of(start_id);
    offered.push_back(data_structures::step_kind::owned);
    QStringList kind_texts;
    for (const data_structures::step_kind kind : offered) {
        const QString text = kind_name(weapons, start_id, kind);
        auto* button = new QRadioButton(text, content);
        button->setObjectName(button_name(kind));
        button->setChecked(!only_offered && kind == path->get_start());
        button->setEnabled(row == nullptr || !row->is_owned());
        connect(button, &QRadioButton::clicked, this, [this, start_id, kind] { pick_start(start_id, kind); });
        kinds->addWidget(button);
        kind_texts.append(text + (button->isChecked() ? "*" : ""));
    }
    kinds->addStretch(1);
    grid->addLayout(kinds, 0, 1);
    out.append(kind_texts.join(" "));
    if (only_offered && !path) {
        grid->addWidget(new QLabel("Cost unknown", content), 1, 0, 1, 2);
        out.append("Cost unknown");
        lines = out.join("\n");
        return;
    }
    int line = 1;
    // the start above is only offered, the steps below are of the way the card counts
    if (only_offered) {
        const data_structures::weapon& from = user_data::weapon_by_id(weapons, path->get_chain().at(path->get_start_index()));
        auto* way = new QLabel(u"Way: from %1, %2"_s.arg(QString::fromStdString(from.get_name()), kind_name(weapons, from.get_id(), path->get_start())), content);
        way->setObjectName("weapon_way");
        grid->addWidget(way, line, 0, 1, 2);
        out.append(way->text());
        line++;
    }
    std::size_t steps = 0;
    std::uint64_t money = 0;
    if (!row->is_owned()) {
        const data_structures::weapon_cost cost = weapons.cost(path->get_chain(), path->get_start_index(), path->get_start());
        steps = cost.get_bought_step_count();
        money = cost.get_total_price();
        for (const data_structures::weapon_step& step : cost.get_steps()) {
            if (step.get_kind() == data_structures::step_kind::owned) {
                continue;
            }
            const QString what = kind_name(weapons, step.get_weapon().get_id(), step.get_kind()) + " " + QString::fromStdString(step.get_weapon().get_name());
            grid->addWidget(new QLabel(what, content), line, 0);
            grid->addWidget(new QLabel(money_text(step.get_price()), content), line, 1);
            out.append(what + "  " + money_text(step.get_price()));
            line++;
        }
    }
    auto* total = new QLabel(u"%1 %2  %3"_s.arg(steps).arg(steps == 1 ? "step" : "steps").arg(money_text(money)), content);
    total->setObjectName("weapon_total");
    QFont bold = total->font();
    bold.setBold(true);
    total->setFont(bold);
    grid->addWidget(total, line, 0, 1, 2);
    out.append(total->text());
    if (row->get_refit()) {
        line++;
        grid->addLayout(mod_row(*weapon_id, *row->get_refit(), out), line, 0, 1, 2);
    }
    grid->addWidget(cost_section::materials_area(row->get_materials(), game, icons, owned, content), line + 1, 0, 1, 2);
    out.append("Materials " + needs_text(row->get_materials()));
    lines = out.join("\n");
}

void weapon_section::pick_start(const int start_id, const data_structures::step_kind kind) {
    const std::optional<int> weapon_id = cost->get_weapon_id();
    if (!weapon_id) {
        return;
    }
    const data_structures::weapon_tree& weapons = game->get_weapons();
    if (kind == data_structures::step_kind::owned) {
        const data_structures::weapon& start = user_data::weapon_by_id(weapons, start_id);
        const user_data::owned_list nothing({}, {}, {}, {});
        if (!user_data::owned_copy(owned != nullptr ? owned->get() : nothing, start)) {
            // nothing written, the way stays
            if (owned == nullptr || !owned->set_weapon(start.is_ranged(), start.get_name(), true, data_structures::is_bowgun(start.get_class()))) {
                redraw();
                return;
            }
        }
    }
    if (const std::optional<user_data::weapon_path> path = user_data::path_from(weapons, *weapon_id, start_id, kind)) {
        cost->choose_way(user_data::cost_row_kind::weapon, *weapon_id, *path);
    }
}

void weapon_section::click_node(const int weapon_id) {
    const std::optional<int> set_weapon = cost->get_weapon_id();
    const user_data::cost_row* row = weapon_row(cost->get_cost());
    // the hunter has the weapon of the set, there is no way to choose
    if (!set_weapon || (row != nullptr && row->is_owned())) {
        return;
    }
    const data_structures::weapon_tree& weapons = game->get_weapons();
    const user_data::owned_list nothing({}, {}, {}, {});
    if (user_data::owned_copy(owned != nullptr ? owned->get() : nothing, user_data::weapon_by_id(weapons, weapon_id))) {
        pick_start(weapon_id, data_structures::step_kind::owned);
        return;
    }
    // the draw comes last and is never taken by a click on the node
    if (const std::vector<data_structures::step_kind> starts = weapons.starts_of(weapon_id); !starts.empty() && starts.front() != data_structures::step_kind::draw) {
        pick_start(weapon_id, starts.front());
        return;
    }
    shown = weapon_id;
    redraw();
}

void weapon_section::fit_scroll() {
    const int frame = 2 * scroll->frameWidth();
    const bool too_wide = tree->width() + frame > scroll->width();
    scroll->setMaximumWidth(tree->width() + frame);
    scroll->setMinimumWidth(std::min(tree->width() + frame, 160));
    scroll->setFixedHeight(tree->height() + frame + (too_wide ? scroll->horizontalScrollBar()->sizeHint().height() : 0));
    scroll->updateGeometry();
}

bool weapon_section::eventFilter(QObject* watched, QEvent* event) {
    if (watched == scroll && event->type() == QEvent::Resize) {
        fit_scroll();
    }
    return QWidget::eventFilter(watched, event);
}

QHBoxLayout* weapon_section::mod_row(const int weapon_id, const user_data::bowgun_upgrade& refit, QStringList& out) {
    using data_structures::bowgun_state;
    auto* mod = new QHBoxLayout();
    mod->setSpacing(8);
    mod->addWidget(new QLabel("Mod", content));
    auto* target = new QComboBox(content);
    target->setObjectName("mod_target");
    for (int stage = refit.get_from().get_stage(); stage <= bowgun_state::highest_stage; stage++) {
        target->addItem(u"Mod %1"_s.arg(stage + 1), stage);
    }
    target->setCurrentIndex(target->findData(refit.get_to().get_stage()));
    mod->addWidget(target);
    const std::vector<std::pair<QString, data_structures::bowgun_attachment>> boxes =
        bowgun_attachment_boxes(user_data::weapon_by_id(game->get_weapons(), weapon_id).get_class());
    std::vector<QCheckBox*> checks;
    QStringList on_text;
    for (const auto& [text, attachment] : boxes) {
        auto* box = new QCheckBox(text, content);
        box->setObjectName(u"mod_attachment_%1"_s.arg(std::to_underlying(attachment)));
        box->setChecked(refit.get_to().get_attachments().contains(attachment));
        mod->addWidget(box);
        checks.push_back(box);
        if (box->isChecked()) {
            on_text.append(text);
        }
    }
    auto* price = new QLabel(money_text(refit.get_price()), content);
    price->setObjectName("mod_price");
    mod->addWidget(price);
    mod->addStretch(1);
    out.append(QStringList{target->currentText(), on_text.join(", "), price->text()}.join("  "));
    const auto send = [this, weapon_id, target, checks, boxes] {
        std::set<data_structures::bowgun_attachment> on;
        for (const auto& [check, box] : std::views::zip(checks, boxes)) {
            if (check->isChecked()) {
                on.insert(box.second);
            }
        }
        cost->choose_bowgun_target(weapon_id, bowgun_state(target->currentData().toInt(), on));
    };
    connect(target, &QComboBox::currentIndexChanged, this, send);
    for (std::size_t index = 0; index < checks.size(); index++) {
        connect(checks.at(index), &QCheckBox::clicked, this, [checks, index, send](const bool checked) {
            // the game takes one barrel off when the other goes on
            if (checked && index < 2) {
                checks.at(1 - index)->setChecked(false);
            }
            send();
        });
    }
    return mod;
}
