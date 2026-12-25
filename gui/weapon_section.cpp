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
#include "card_parts.h"
#include "cost_section.h"
#include "cost_text.h"
#include "fitted_scroll_area.h"
#include "owned_state.h"
#include "search_session/set_costing.h"
#include "search_session/weapon_choice.h"
#include "user_data/weapon_paths.h"
#include "search_session/weapon_tree_layout.h"
#include "weapon_dialog.h"
#include "weapon_tree_view.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using data_structures::step_kind;

    QString way_name(const data_structures::weapon_tree& weapons, const int weapon_id, const step_kind kind) {
        QString text = QString::fromStdString(user_data::start_text(weapons, weapon_id, kind));
        text[0] = text[0].toUpper();
        return text;
    }

    QString button_name(const step_kind kind) {
        return kind == step_kind::draw ? u"start_draw"_s : "start_" + QString::fromStdString(user_data::start_kind_text(kind)).toLower();
    }

    // where the only ways to the weapon begin when all of them wait for the player
    std::optional<int> waiting_start(const user_data::cost_row* row) {
        if (row == nullptr || row->get_chosen() || row->get_options().empty()) {
            return std::nullopt;
        }
        const auto& path = std::get<user_data::weapon_path>(row->get_options().front().get_way());
        return path.get_chain().at(path.get_start_index());
    }

    QLabel* bold_label(const QString& text, QWidget* parent) {
        QLabel* label = card_parts::text_label(text, parent);
        QFont bold = label->font();
        bold.setBold(true);
        label->setFont(bold);
        return label;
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
            selected.reset();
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
    if (!weapon_id) {
        scroll->hide();
        lines = out.join("\n");
        return;
    }
    const user_data::cost_row* row = weapon_row(cost->get_cost());
    std::optional<user_data::weapon_path> path;
    if (row != nullptr && row->is_owned()) {
        path = user_data::weapon_path({*weapon_id}, 0, step_kind::owned);
    }
    else if (row != nullptr && row->get_chosen()) {
        path = std::get<user_data::weapon_path>(row->get_options().at(*row->get_chosen()).get_way());
    }
    const user_data::weapon_tree_layout shape = user_data::layout_chains(game->get_weapons().chains_to(*weapon_id));
    std::set<int> owned_ids;
    for (const user_data::weapon_tree_node& node : shape.get_nodes()) {
        if (is_owned(node.get_weapon_id())) {
            owned_ids.insert(node.get_weapon_id());
        }
    }
    std::vector<int> path_ids;
    if (path) {
        path_ids.assign(path->get_chain().begin() + path->get_start_index(), path->get_chain().end());
    }
    const int shown = selected && shape.find(*selected) != nullptr ? *selected : waiting_start(row).value_or(*weapon_id);
    tree->show_tree(shape, path ? path_ids.front() : -1, path_ids, owned_ids, shown);
    scroll->show();
    fit_scroll();

    auto* column = new QVBoxLayout(content);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(6);
    column->addLayout(stage_part(shape, shown, path, row != nullptr && row->is_owned(), out));
    if (row != nullptr && (!row->is_owned() || row->get_refit())) {
        column->addWidget(card_parts::rule(content));
        column->addLayout(total_part(*row, path, out));
    }
    lines = out.join("\n");
}

bool weapon_section::is_owned(const int weapon_id) const {
    return owned != nullptr && user_data::owned_copy(owned->get(), user_data::weapon_by_id(game->get_weapons(), weapon_id));
}

QVBoxLayout* weapon_section::stage_part(const user_data::weapon_tree_layout& shape, const int stage, const std::optional<user_data::weapon_path>& path, const bool done,
                                        QStringList& out) {
    const data_structures::weapon_tree& weapons = game->get_weapons();
    const auto name_of = [&weapons](const int id) { return QString::fromStdString(user_data::weapon_by_id(weapons, id).get_name()); };
    auto* part = new QVBoxLayout();
    part->setSpacing(4);
    auto* head = new QHBoxLayout();
    head->setSpacing(14);
    QLabel* name = bold_label(name_of(stage), content);
    name->setObjectName("weapon_stage");
    head->addWidget(name);
    auto* have = new QCheckBox("Owned", content);
    have->setObjectName("weapon_owned");
    have->setChecked(is_owned(stage));
    have->setEnabled(owned != nullptr);
    connect(have, &QCheckBox::clicked, this, [this, stage](const bool checked) { set_owned(stage, checked); });
    head->addWidget(have);
    head->addStretch(1);
    part->addLayout(head);
    out.append(name->text() + (have->isChecked() ? " (Owned)" : ""));

    const auto add_way = [&](QWidget* what, const QString& text, const std::optional<data_structures::weapon_cost>& price) {
        auto* line = new QHBoxLayout();
        line->setSpacing(12);
        line->addWidget(what);
        QString said = text;
        if (price) {
            line->addWidget(card_parts::text_label(money_text(price->get_total_price()), content));
            said += "  " + money_text(price->get_total_price());
        }
        line->addStretch(1);
        part->addLayout(line);
        if (price && !price->get_total_materials().empty()) {
            const std::vector<user_data::material_need> needs = user_data::needs_of(price->get_total_materials(), owned != nullptr ? owned->get() : user_data::owned_list({}, {}, {}, {}));
            auto* room = new QHBoxLayout();
            room->setContentsMargins(20, 0, 0, 0);
            room->addWidget(cost_section::materials_area(needs, game, icons, owned, content));
            part->addLayout(room);
            said += "  " + needs_text(needs);
        }
        out.append(said);
    };

    std::vector<step_kind> starts = weapons.starts_of(stage);
    if (is_owned(stage) && !done) {
        starts.insert(starts.begin(), step_kind::owned);
    }
    const auto counts = [&](const step_kind kind) { return path && path->get_start() == kind && path->get_chain().at(path->get_start_index()) == stage; };
    // nothing to choose where the one start is the one taken
    const bool choice = !done && !(starts.size() == 1 && counts(starts.front()));
    if (!choice) {
        std::erase(starts, step_kind::owned);
    }
    if (!starts.empty() && choice) {
        part->addWidget(card_parts::muted_label("Start here", content));
    }
    for (const step_kind kind : starts) {
        const QString text = way_name(weapons, stage, kind);
        const std::optional<data_structures::weapon_cost> price = kind == step_kind::owned ? std::nullopt : std::optional(weapons.cost({stage}, 0, kind));
        if (!choice) {
            add_way(card_parts::text_label(text, content), text, price);
            continue;
        }
        auto* button = new QRadioButton(text, content);
        button->setObjectName(button_name(kind));
        button->setChecked(counts(kind));
        connect(button, &QRadioButton::clicked, this, [this, stage, kind] { pick_start(stage, kind); });
        add_way(button, text + (button->isChecked() ? "*" : ""), price);
    }
    QStringList parents;
    int parent = 0;
    for (const auto& [from, to] : shape.get_edges()) {
        if (to == stage) {
            parents.append(name_of(from));
            parent = from;
        }
    }
    if (!parents.empty()) {
        const QString text = "Upgrade from " + parents.join(" or ");
        add_way(card_parts::text_label(text, content), text, weapons.cost({parent, stage}, 0, step_kind::owned));
    }
    return part;
}

QVBoxLayout* weapon_section::total_part(const user_data::cost_row& row, const std::optional<user_data::weapon_path>& path, QStringList& out) {
    auto* part = new QVBoxLayout();
    part->setSpacing(4);
    if (!row.is_owned()) {
        QString text = row.get_options().empty() ? "Cost unknown" : "Choose a start";
        if (path) {
            const int start = path->get_chain().at(path->get_start_index());
            const std::size_t steps = path->get_chain().size() - 1 - path->get_start_index();
            text = u"From %1 (%2), %3 %4  %5"_s.arg(QString::fromStdString(user_data::weapon_by_id(game->get_weapons(), start).get_name()),
                                                    way_name(game->get_weapons(), start, path->get_start()))
                       .arg(steps)
                       .arg(steps == 1 ? "step" : "steps", row.get_price() ? money_text(*row.get_price()) : u"?"_s);
        }
        QLabel* total = bold_label(text, content);
        total->setObjectName("weapon_total");
        part->addWidget(total);
        out.append(text);
    }
    if (row.get_refit()) {
        part->addLayout(mod_row(row.get_id(), *row.get_refit(), out));
    }
    if (path && !row.is_owned()) {
        part->addWidget(cost_section::materials_area(row.get_materials(), game, icons, owned, content));
        out.append("Materials " + needs_text(row.get_materials()));
    }
    return part;
}

void weapon_section::set_owned(const int weapon_id, const bool have) {
    selected = weapon_id;
    const data_structures::weapon& weapon = user_data::weapon_by_id(game->get_weapons(), weapon_id);
    const user_data::cost_row* row = weapon_row(cost->get_cost());
    bool starts_here = false;
    if (row != nullptr && row->get_chosen()) {
        const auto& path = std::get<user_data::weapon_path>(row->get_options().at(*row->get_chosen()).get_way());
        starts_here = path.get_chain().at(path.get_start_index()) == weapon_id;
    }
    if (owned == nullptr || !owned->set_weapon(weapon.is_ranged(), weapon.get_name(), have, data_structures::is_bowgun(weapon.get_class()))) {
        // nothing written, the box goes back
        redraw();
        return;
    }
    // what was to be made is there now
    if (have && starts_here && weapon_id != cost->get_weapon_id()) {
        pick_start(weapon_id, step_kind::owned);
    }
}

void weapon_section::pick_start(const int start_id, const step_kind kind) {
    const std::optional<int> weapon_id = cost->get_weapon_id();
    if (!weapon_id) {
        return;
    }
    selected = start_id;
    if (const std::optional<user_data::weapon_path> path = user_data::path_from(game->get_weapons(), *weapon_id, start_id, kind)) {
        cost->choose_way(user_data::cost_row_kind::weapon, *weapon_id, *path);
    }
}

void weapon_section::click_node(const int weapon_id) {
    selected = weapon_id;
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
