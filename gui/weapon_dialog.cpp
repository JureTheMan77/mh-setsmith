#include "weapon_dialog.h"

#include <algorithm>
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
#include <QScreen>
#include <QStyle>
#include <QTreeView>
#include <QVBoxLayout>

#include "card_parts.h"
#include "icons.h"
#include "rarity_colors.h"
#include "search_session/weapon_in_set.h"
#include "search_session/weapon_words.h"
#include "weapon_delegate.h"
#include "weapon_filter.h"
#include "weapon_table_model.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using data_structures::weapon_class;
    using user_data::weapon_attribute;

    // the names of the skills that change a weapon of these classes
    QStringList names_of(const std::vector<data_structures::skill_threshold>& thresholds, const std::set<weapon_class>& kinds) {
        QStringList out;
        for (const data_structures::skill_threshold& threshold : thresholds) {
            if (std::ranges::any_of(kinds, [&](const weapon_class kind) { return user_data::changes_weapon(threshold.get_threshold_id(), kind); })) {
                out.append(QString::fromStdString(threshold.get_name()));
            }
        }
        return out;
    }
}

weapon_dialog::weapon_dialog(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons,
                             const std::vector<data_structures::weapon>& weapons, const std::vector<data_structures::skill_threshold>& thresholds,
                             const user_data::owned_list& owned, const user_data::cost_choices& choices, const std::optional<int> current, const bool offer_none, QWidget* parent)
    : QDialog(parent), current(current) {
    setWindowTitle("Choose Weapon");
    setAttribute(Qt::WA_DeleteOnClose);
    std::set<int> ids;
    for (const data_structures::skill_threshold& threshold : thresholds) {
        ids.insert(threshold.get_threshold_id());
    }
    table = new weapon_table_model(game, icons, weapons, std::move(ids), owned, choices, this);
    filter = new weapon_filter(table, this);
    std::set<weapon_class> kinds;
    for (const data_structures::weapon& weapon : weapons) {
        kinds.insert(weapon.get_class());
    }

    auto* layout = new QVBoxLayout(this);
    if (const QStringList names = names_of(thresholds, kinds); !names.isEmpty()) {
        auto* skills = new QLabel("With " + names.join(", "), this);
        skills->setObjectName("weapon_skills");
        skills->setTextFormat(Qt::PlainText);
        skills->setWordWrap(true);
        layout->addWidget(skills);
    }

    auto* filters = new QHBoxLayout();
    auto* name = new QLineEdit(this);
    name->setObjectName("find_weapon");
    name->setPlaceholderText("Find a weapon");
    name->setAccessibleName("Find a weapon");
    name->setClearButtonEnabled(true);
    filters->addWidget(name, 1);
    classes = new QComboBox(this);
    classes->setObjectName("weapon_class");
    classes->setAccessibleName("Class");
    classes->setIconSize(QSize(card_parts::PIECE_ICON, card_parts::PIECE_ICON));
    const std::shared_ptr<const game_icons> drawn = card_parts::or_none(icons);
    for (const weapon_class kind : kinds) {
        classes->addItem(QIcon(drawn->weapon(kind, rarity_color(1), card_parts::PIECE_ICON, devicePixelRatioF())), QString::fromStdString(user_data::class_name(kind)),
                         std::to_underlying(kind));
        if (std::ranges::any_of(weapons, [&](const data_structures::weapon& weapon) { return weapon.get_id() == current && weapon.get_class() == kind; })) {
            classes->setCurrentIndex(classes->count() - 1);
        }
    }
    filters->addWidget(classes);
    attributes = new QComboBox(this);
    attributes->setObjectName("weapon_attributes");
    attributes->setAccessibleName("Element");
    attributes->addItem("Any element", -1);
    for (const weapon_attribute kind : {weapon_attribute::fire, weapon_attribute::water, weapon_attribute::thunder, weapon_attribute::ice, weapon_attribute::dragon,
                                        weapon_attribute::poison, weapon_attribute::paralysis, weapon_attribute::sleep}) {
        attributes->addItem(element_icon(element_of(kind)), QString::fromStdString(user_data::attribute_name(kind)), std::to_underlying(kind));
    }
    filters->addWidget(attributes);
    auto* only_owned = new QCheckBox("Owned only", this);
    only_owned->setObjectName("owned_only");
    only_owned->setEnabled(!owned.get_weapons().empty());
    filters->addWidget(only_owned);
    layout->addLayout(filters);

    list = new QTreeView(this);
    list->setObjectName("weapon_list");
    list->setAccessibleName("Weapons");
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
    choose = buttons->addButton("Choose", QDialogButtonBox::AcceptRole);
    choose->setObjectName("choose_weapon");
    choose->setIcon(QIcon::fromTheme("dialog-ok-apply"));
    choose->setDefault(true);
    if (offer_none) {
        QPushButton* none = buttons->addButton("No Weapon", QDialogButtonBox::ActionRole);
        none->setObjectName("no_weapon");
        connect(none, &QPushButton::clicked, this, [this] { take(std::nullopt); });
    }
    layout->addWidget(buttons);

    connect(name, &QLineEdit::textChanged, filter, &weapon_filter::set_name);
    connect(only_owned, &QCheckBox::toggled, filter, &weapon_filter::set_only_owned);
    connect(attributes, &QComboBox::currentIndexChanged, this, &weapon_dialog::show_attribute);
    connect(classes, &QComboBox::currentIndexChanged, this, &weapon_dialog::show_class);
    const auto update_choose = [this] { choose->setEnabled(selected().has_value()); };
    connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, this, update_choose);
    // rows that go take their selection with them without a word
    connect(filter, &QAbstractItemModel::rowsRemoved, this, update_choose);
    connect(filter, &QAbstractItemModel::modelReset, this, update_choose);
    connect(list, &QTreeView::doubleClicked, this, [this] { take(selected()); });
    connect(buttons, &QDialogButtonBox::accepted, this, [this] { take(selected()); });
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
    table->show_class(kind);
    // the same column as before, by the attack when this class does not have it
    const std::optional<int> section = sorted ? table->section_of(*sorted) : std::nullopt;
    list->sortByColumn(section.value_or(*table->section_of(weapon_table_model::column::attack)), section ? order : Qt::DescendingOrder);
    attributes->setVisible(!data_structures::is_bowgun(kind));
    show_attribute();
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
    if (const std::optional<int> row = current ? table->row_of(*current) : std::nullopt) {
        if (const QModelIndex index = filter->mapFromSource(table->index(*row, 0)); index.isValid()) {
            list->setCurrentIndex(index);
            list->scrollTo(index, QAbstractItemView::PositionAtCenter);
        }
    }
    choose->setEnabled(selected().has_value());
}

void weapon_dialog::show_attribute() {
    const int kind = attributes->currentData().toInt();
    // bowguns have none, their filter is hidden
    const bool bowgun = data_structures::is_bowgun(static_cast<weapon_class>(classes->currentData().toInt()));
    filter->set_attribute(kind < 0 || bowgun ? std::nullopt : std::optional(static_cast<weapon_attribute>(kind)));
}

std::optional<int> weapon_dialog::selected() const {
    const QModelIndexList rows = list->selectionModel()->selectedRows();
    return rows.isEmpty() ? std::nullopt : std::optional(rows.front().data(weapon_table_model::ID_ROLE).toInt());
}

void weapon_dialog::take(const std::optional<int> weapon_id) {
    Q_EMIT chosen(weapon_id);
    accept();
}
