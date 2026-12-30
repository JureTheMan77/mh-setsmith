#include "weapon_dialog.h"

#include <algorithm>
#include <array>
#include <set>
#include <utility>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScreen>
#include <QSignalBlocker>
#include <QStyle>
#include <QTreeView>
#include <QVBoxLayout>

#include "card_parts.h"
#include "icons.h"
#include "long_name_box.h"
#include "monster_state.h"
#include "rarity_colors.h"
#include "search_session/weapon_in_set.h"
#include "search_session/weapon_words.h"
#include "weapon_delegate.h"
#include "weapon_filter.h"
#include "weapon_table_model.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using data_structures::weapon_class;
    using user_data::hunt_rank;
    using user_data::weapon_attribute;

    constexpr std::array all_ranks = {hunt_rank::low, hunt_rank::high, hunt_rank::g};

    // the names of the skills that change a weapon of this class
    QStringList names_of(const std::vector<data_structures::skill_threshold>& thresholds, const weapon_class kind) {
        QStringList out;
        for (const data_structures::skill_threshold& threshold : thresholds) {
            if (user_data::changes_weapon(threshold.get_threshold_id(), kind)) {
                out.append(QString::fromStdString(threshold.get_name()));
            }
        }
        return out;
    }
}

weapon_dialog::weapon_dialog(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons,
                             const std::vector<data_structures::weapon>& weapons, const std::vector<data_structures::skill_threshold>& thresholds,
                             const user_data::owned_list& owned, const user_data::cost_choices& choices, monster_state* monster, const std::optional<int> current,
                             const bool offer_none, QWidget* parent, const std::optional<user_data::worn_defence>& armor)
    : weapon_dialog(game, icons, weapons, thresholds, owned, choices, monster, current.transform([](const int id) { return weapon_pick(id); }), offer_none ? use::card_or_none : use::card,
                    parent, armor) {
}

weapon_dialog* weapon_dialog::for_search(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons,
                                         const std::vector<data_structures::weapon>& weapons, const user_data::owned_list& owned, monster_state* monster,
                                         const weapon_pick& current, QWidget* parent) {
    return new weapon_dialog(game, icons, weapons, {}, owned, {}, monster, current, use::search, parent, std::nullopt);
}

weapon_dialog::weapon_dialog(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons,
                             const std::vector<data_structures::weapon>& weapons, const std::vector<data_structures::skill_threshold>& thresholds,
                             const user_data::owned_list& owned, const user_data::cost_choices& choices, monster_state* monster,
                             const std::optional<weapon_pick>& current, const use opened_for, QWidget* parent, const std::optional<user_data::worn_defence>& armor)
    : QDialog(parent), icons(card_parts::or_none(icons)), thresholds(thresholds), picked(current), searching(opened_for == use::search) {
    setWindowTitle(qtTrId("weapon.choose-title"));
    setAttribute(Qt::WA_DeleteOnClose);
    std::set<int> ids;
    for (const data_structures::skill_threshold& threshold : thresholds) {
        ids.insert(threshold.get_threshold_id());
    }
    table = new weapon_table_model(game, icons, weapons, std::move(ids), owned, choices, this, armor);
    if (opened_for == use::search) {
        table->show_hunter_kinds();
    }
    filter = new weapon_filter(table, this);
    // of the weapon chosen now, or the first one a gunner has
    const auto now = std::ranges::find_if(weapons, [&](const data_structures::weapon& weapon) { return current == weapon_pick(weapon.get_id()); });
    std::optional<weapon_class> first_class = now != weapons.end() ? std::optional(now->get_class()) : std::nullopt;
    if (current == weapon_pick(hunter_kind::gunner)) {
        for (const data_structures::weapon& weapon : weapons) {
            if (weapon.is_ranged() && (!first_class || weapon.get_class() < *first_class)) {
                first_class = weapon.get_class();
            }
        }
    }
    std::set<weapon_class> kinds;
    for (const data_structures::weapon& weapon : weapons) {
        kinds.insert(weapon.get_class());
    }

    auto* layout = new QVBoxLayout(this);
    skills = new QLabel(this);
    skills->setObjectName("weapon_skills");
    skills->setTextFormat(Qt::PlainText);
    skills->setWordWrap(true);
    layout->addWidget(skills);

    auto* filters = new QHBoxLayout();
    name = new QLineEdit(this);
    name->setObjectName("find_weapon");
    name->setPlaceholderText(qtTrId("weapon.find"));
    name->setAccessibleName(qtTrId("weapon.find"));
    name->setClearButtonEnabled(true);
    // on a narrow screen the monster gives way first
    name->setMinimumWidth(fontMetrics().averageCharWidth() * 16);
    filters->addWidget(name, 1);
    classes = new QComboBox(this);
    classes->setObjectName("weapon_class");
    classes->setAccessibleName(qtTrId("weapon.class"));
    classes->setIconSize(QSize(card_parts::PIECE_ICON, card_parts::PIECE_ICON));
    for (const weapon_class kind : kinds) {
        classes->addItem(QIcon(this->icons->weapon(kind, rarity_color(1), card_parts::PIECE_ICON, devicePixelRatioF())), QString::fromStdString(user_data::class_name(kind)),
                         std::to_underlying(kind));
        if (first_class == kind) {
            classes->setCurrentIndex(classes->count() - 1);
        }
    }
    classes->setMaxVisibleItems(classes->count());
    filters->addWidget(classes);
    attributes = new QComboBox(this);
    attributes->setObjectName("weapon_attributes");
    attributes->setAccessibleName(qtTrId("stat.element"));
    filters->addWidget(attributes);
    auto* ranks = new QComboBox(this);
    ranks->setObjectName("weapon_rank");
    ranks->setAccessibleName(qtTrId("weapon.rank"));
    ranks->setToolTip(qtTrId("weapon.rank"));
    ranks->addItem(qtTrId("weapon.any-rank"));
    for (const hunt_rank rank : all_ranks) {
        ranks->addItem(QString::fromStdString(user_data::rank_name(rank)), std::to_underlying(rank));
    }
    filters->addWidget(ranks);
    auto* only_owned = new QCheckBox(qtTrId("weapon.owned-only"), this);
    only_owned->setObjectName("owned_only");
    only_owned->setEnabled(!owned.get_weapons().empty());
    filters->addWidget(only_owned);
    if (monster == nullptr) {
        monster = new monster_state(this);
        monster->set_monsters(game->get_monster_list());
    }
    fill_monsters(game, monster);
    filters->addWidget(monsters);
    filters->addWidget(monster_ranks);
    filters->addWidget(monster_attacks);
    filters->addWidget(close_coating);
    // as high as those with the icons of the game
    for (QWidget* one : std::initializer_list<QWidget*>{name, classes, attributes, ranks, monsters, monster_ranks}) {
        QSizePolicy policy = one->sizePolicy();
        policy.setVerticalPolicy(QSizePolicy::Preferred);
        one->setSizePolicy(policy);
    }
    layout->addLayout(filters);
    auto* fights = new QLabel(this);
    fights->setObjectName("weapon_fights");
    fights->setTextFormat(Qt::PlainText);
    fights->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(fights);
    const auto show_fights = [fights, monster] {
        fights->setText(monster->get_target().is_simulated() ? QString() : monster->get_fight_line());
        fights->setVisible(!fights->text().isEmpty());
    };
    show_fights();
    connect(monster, &monster_state::fight_line_changed, fights, show_fights);
    connect(monster, &monster_state::changed, fights, show_fights);

    list = new QTreeView(this);
    list->setObjectName("weapon_list");
    list->setAccessibleName(qtTrId("owned.weapons"));
    list->setModel(filter);
    list->setItemDelegate(new weapon_delegate(table, filter, list));
    list->setRootIsDecorated(false);
    list->setUniformRowHeights(true);
    list->setAllColumnsShowFocus(true);
    list->setAlternatingRowColors(true);
    list->setIconSize(QSize(card_parts::PIECE_ICON, card_parts::PIECE_ICON));
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list->header()->setStretchLastSection(true);
    list->setSortingEnabled(true);
    layout->addWidget(list, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    buttons->setObjectName("weapon_buttons");
    choose = buttons->addButton(qtTrId("weapon.choose"), QDialogButtonBox::AcceptRole);
    choose->setObjectName("choose_weapon");
    choose->setIcon(QIcon::fromTheme("dialog-ok-apply"));
    choose->setDefault(true);
    if (opened_for == use::card_or_none) {
        QPushButton* none = buttons->addButton(qtTrId("weapon.none"), QDialogButtonBox::ActionRole);
        none->setObjectName("no_weapon");
        connect(none, &QPushButton::clicked, this, [this] { take(std::nullopt); });
    }
    layout->addWidget(buttons);

    connect(name, &QLineEdit::textChanged, this, [this](const QString& text) { change_rows([&] { filter->set_name(text); }); });
    connect(only_owned, &QCheckBox::toggled, this, [this](const bool only) { change_rows([&] { filter->set_only_owned(only); }); });
    connect(ranks, &QComboBox::currentIndexChanged, this, [this, ranks] {
        const QVariant rank = ranks->currentData();
        change_rows([&] { filter->set_rank(rank.isValid() ? std::optional(static_cast<hunt_rank>(rank.toInt())) : std::nullopt); });
    });
    connect(attributes, &QComboBox::currentIndexChanged, this, &weapon_dialog::show_attribute);
    connect(classes, &QComboBox::currentIndexChanged, this, &weapon_dialog::show_class);
    connect(table, &weapon_table_model::damage_shown, this, [this] {
        fit_damage();
        // the rows may have a new order
        if (table->column_at(filter->sortColumn()) == weapon_table_model::column::damage) {
            list->scrollTo(list->currentIndex(), QAbstractItemView::PositionAtCenter);
        }
    });
    connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
        if (!rows_change) {
            picked = selected();
            choose->setEnabled(picked.has_value());
        }
    });
    // the row under the mouse, with Ctrl it is no longer selected
    connect(list, &QTreeView::doubleClicked, this, [this](const QModelIndex& index) { take(table->pick_at(filter->mapToSource(index).row())); });
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (const std::optional<weapon_pick> pick = selected()) {
            take(pick);
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    resize(fontMetrics().averageCharWidth() * 78, fontMetrics().height() * 34);
    show_class();
    name->setFocus();
}

void weapon_dialog::show_class() {
    const auto kind = static_cast<weapon_class>(classes->currentData().toInt());
    const bool first = table->columnCount({}) == 0;
    const std::optional<weapon_table_model::column> sorted =
        first ? std::nullopt : std::optional(table->column_at(std::clamp(filter->sortColumn(), 0, table->columnCount({}) - 1)));
    const Qt::SortOrder order = filter->sortOrder();
    const QStringList names = names_of(thresholds, kind);
    skills->setText(qtTrId("weapon.with-skills").arg(names.join(", ")));
    skills->setVisible(!names.isEmpty());
    close_coating->setVisible(kind == weapon_class::bow);
    change_rows([&] {
        table->show_class(kind);
        // the same column as before, by the attack when this class does not have it
        const std::optional<int> section = sorted ? table->section_of(*sorted) : std::nullopt;
        list->sortByColumn(section.value_or(*table->section_of(weapon_table_model::column::attack)), section ? order : Qt::DescendingOrder);
        fill_attributes(kind);
        show_attribute();
    });
    int wanted = 0;
    for (int column = 0; column < table->columnCount({}); column++) {
        list->resizeColumnToContents(column);
        // numbers end where the texts of the next column start
        list->setColumnWidth(column, list->columnWidth(column) + fontMetrics().averageCharWidth());
        wanted += list->columnWidth(column);
    }
    // a bow has the widest rows
    const QMargins edges = layout()->contentsMargins();
    wanted += edges.left() + edges.right() + 2 * list->frameWidth() + style()->pixelMetric(QStyle::PM_ScrollBarExtent) + fontMetrics().averageCharWidth();
    resize(std::max(width(), std::min(wanted, screen()->availableGeometry().width() * 9 / 10)), height());
}

void weapon_dialog::fit_damage() {
    const int column = *table->section_of(weapon_table_model::column::damage);
    const int before = list->columnWidth(column);
    list->resizeColumnToContents(column);
    list->setColumnWidth(column, std::max(before, list->columnWidth(column) + fontMetrics().averageCharWidth()));
}

void weapon_dialog::show_ranks_of(const user_data::target& monster, const hunt_rank wanted) {
    const QSignalBlocker quiet(monster_ranks);
    monster_ranks->clear();
    const bool any = !monster.get_ranks().empty();
    for (const hunt_rank rank : all_ranks) {
        if (!any || std::ranges::contains(monster.get_ranks(), rank, &user_data::rank_effect::get_rank)) {
            monster_ranks->addItem(QString::fromStdString(user_data::rank_name(rank)), std::to_underlying(rank));
        }
    }
    monster_ranks->setCurrentIndex(monster_ranks->findData(std::to_underlying(any ? monster.in_rank(wanted).get_rank().get_rank() : wanted)));
    monster_ranks->setEnabled(any);
}

void weapon_dialog::fill_monsters(const std::shared_ptr<const user_data::loaded_game>& game, monster_state* chosen) {
    monster_ranks = new QComboBox(this);
    monster_ranks->setObjectName("monster_rank");
    monster_ranks->setAccessibleName(qtTrId("monster.rank"));
    monster_ranks->setToolTip(qtTrId("monster.rank"));
    monster_ranks->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    monster_attacks = new QCheckBox(qtTrId("monster.attacks"), this);
    monster_attacks->setObjectName("monster_attacks");
    monster_attacks->setToolTip(qtTrId("monster.attacks-tip"));
    close_coating = new QCheckBox(qtTrId("monster.close-coating"), this);
    close_coating->setObjectName("close_coating");
    monsters = new long_name_box(this);
    monsters->setObjectName("monster");
    monsters->setMaxVisibleItems(12);
    monsters->setIconSize(QSize(card_parts::PIECE_ICON, card_parts::PIECE_ICON));
    monsters->setAccessibleName(qtTrId("monster.monster"));
    monsters->setToolTip(qtTrId("monster.damage-against"));
    monsters->setMinimumWidth(card_parts::PIECE_ICON + fontMetrics().averageCharWidth() * 14);
    monsters->addItem(qtTrId("monster.none"));
    for (const user_data::target& one : game->get_monsters()) {
        monsters->addItem(card_parts::monster_icon(*icons, one.get_icon()), QString::fromStdString(one.get_name()), QString::fromStdString(one.get_name()));
    }
    // without a picture the row would be lower, a list of uneven rows scrolls under the mouse
    if (monsters->count() > 1) {
        monsters->setItemData(0, QSize(0, monsters->view()->sizeHintForRow(1)), Qt::SizeHintRole);
    }
    const auto show = [this, chosen, game] {
        const QSignalBlocker quiet(monsters);
        const QSignalBlocker quiet_attacks(monster_attacks);
        const QSignalBlocker quiet_coating(close_coating);
        const std::optional<std::string>& name = chosen->get().get_name();
        monsters->setCurrentIndex(name ? std::max(0, monsters->findData(QString::fromStdString(*name))) : 0);
        monster_attacks->setChecked(chosen->get().has_attacks());
        monster_attacks->setEnabled(monsters->currentIndex() > 0);
        close_coating->setChecked(chosen->get().uses_close_coating());
        close_coating->setEnabled(monsters->currentIndex() > 0);
        show_ranks_of(game->monster_named(name), chosen->get().get_rank());
        table->show_monster(chosen->get(), chosen->get_target());
    };
    show();
    connect(chosen, &monster_state::changed, this, show);
    connect(monsters, &QComboBox::currentIndexChanged, this, [this, chosen] {
        const QVariant name = monsters->currentData();
        chosen->choose(name.isValid() ? std::optional(name.toString().toStdString()) : std::nullopt);
    });
    connect(monster_ranks, &QComboBox::currentIndexChanged, this, [this, chosen] { chosen->choose_rank(static_cast<hunt_rank>(monster_ranks->currentData().toInt())); });
    connect(monster_attacks, &QCheckBox::toggled, chosen, &monster_state::choose_attacks);
    connect(close_coating, &QCheckBox::toggled, chosen, &monster_state::choose_close_coating);
}

void weapon_dialog::fill_attributes(const weapon_class kind) {
    attributes->setVisible(!data_structures::is_bowgun(kind));
    if (data_structures::is_bowgun(kind)) {
        // the choice stays for the next class
        return;
    }
    const QVariant before = attributes->currentData();
    const QSignalBlocker quiet(attributes);
    attributes->clear();
    attributes->addItem(qtTrId("weapon.any-element"), -1);
    for (const weapon_attribute one : {weapon_attribute::fire, weapon_attribute::water, weapon_attribute::thunder, weapon_attribute::ice, weapon_attribute::dragon,
                                       weapon_attribute::poison, weapon_attribute::paralysis, weapon_attribute::sleep}) {
        if (table->has_attribute(one)) {
            attributes->addItem(attribute_icon(one, *icons), QString::fromStdString(user_data::attribute_name(one)), std::to_underlying(one));
        }
    }
    attributes->setCurrentIndex(std::max(0, attributes->findData(before)));
}

void weapon_dialog::change_rows(const std::function<void()>& change) {
    {
        const QScopedValueRollback quiet(rows_change, true);
        change();
        const std::optional<int> row = picked ? table->row_of(*picked) : std::nullopt;
        QModelIndex index = row ? filter->mapFromSource(table->index(*row, 0)) : QModelIndex();
        if (row && table->kind_at(*row) && !name->text().isEmpty()) {
            // a typed name asks for a weapon, the first one found comes after the kinds
            index = filter->index(HUNTER_KINDS, 0);
        }
        if (index.isValid()) {
            list->setCurrentIndex(index);
            list->scrollTo(index, QAbstractItemView::PositionAtCenter);
        } else {
            // the view selects a neighbour of a row that goes
            list->selectionModel()->clear();
        }
    }
    choose->setEnabled(selected().has_value());
}

void weapon_dialog::show_attribute() {
    const int kind = attributes->currentData().toInt();
    // bowguns have none, their filter is hidden
    const bool bowgun = data_structures::is_bowgun(static_cast<weapon_class>(classes->currentData().toInt()));
    change_rows([&] { filter->set_attribute(kind < 0 || bowgun ? std::nullopt : std::optional(static_cast<weapon_attribute>(kind))); });
}

std::optional<weapon_pick> weapon_dialog::selected() const {
    const QModelIndexList rows = list->selectionModel()->selectedRows();
    return rows.isEmpty() ? std::nullopt : std::optional(table->pick_at(filter->mapToSource(rows.front()).row()));
}

void weapon_dialog::take(const std::optional<weapon_pick>& pick) {
    if (searching) {
        Q_EMIT chosen_for_search(*pick);
    }
    else {
        Q_EMIT chosen(pick.transform([](const weapon_pick& one) { return std::get<int>(one); }));
    }
    accept();
}
