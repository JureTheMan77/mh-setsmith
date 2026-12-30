
#include "search_form.h"

#include <algorithm>
#include <utility>

#include <QIcon>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QFontMetrics>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QUndoStack>
#include <QVBoxLayout>

#include "card_parts.h"
#include "condition_diagram.h"
#include "exclusion_list.h"
#include "group_label.h"
#include "history_buttons.h"
#include "name_picker.h"
#include "notices/text_of.h"
#include "owned_state.h"
#include "rarity_colors.h"
#include "weapon_dialog.h"
#include "skill_icons.h"
#include "reason_line.h"
#include "skills_state.h"
#include "snapshot_command.h"
#include "tinted_label.h"
#include "card_colours.h"
#include "user_data/threshold_choice.h"
#include "user_data/condition_edit.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    void add_missing(std::vector<user_data::missing_name>& missing, const std::string& kind, const std::vector<std::string>& names) {
        for (const std::string& name : names) {
            missing.emplace_back(kind, name);
        }
    }

    QSpinBox* spin(const char* name, const int low, const int high, const int value) {
        auto* box = new QSpinBox;
        box->setObjectName(name);
        box->setRange(low, high);
        box->setValue(value);
        return box;
    }
}

search_form::search_form(exclusion_list* exclusions, QWidget* parent) : QWidget(parent), exclusions(exclusions) {
    diagram = new condition_diagram;
    auto* diagram_scroll = new QScrollArea;
    diagram_scroll->setObjectName("diagram_scroll");
    diagram_scroll->setWidget(diagram);
    diagram_scroll->setWidgetResizable(true);
    skills = new name_picker(qtTrId("skills.find"));
    skills->setObjectName("skill_picker");
    // the diagram scrolls in its own area, so that the list below never moves
    skills_splitter = new QSplitter(Qt::Vertical);
    skills_splitter->setObjectName("skills_splitter");
    skills_splitter->setChildrenCollapsible(false);
    skills_steps = new QUndoStack(this);
    skills_steps->setUndoLimit(HISTORY_STEPS);
    // the buttons of the history stand under the diagram, in the part of the splitter that holds it
    diagram_part = new QWidget;
    auto* diagram_layout = new QVBoxLayout(diagram_part);
    diagram_layout->setContentsMargins(0, 0, 0, 0);
    diagram_layout->addWidget(diagram_scroll, 1);
    auto* history = new history_buttons(skills_steps, diagram_part);
    history->setObjectName("skills_history");
    diagram_layout->addWidget(history, 0, Qt::AlignLeft);
    skills_splitter->addWidget(diagram_part);
    // the list says where a checked name goes
    auto* list_part = new QWidget;
    auto* list_layout = new QVBoxLayout(list_part);
    list_layout->setContentsMargins(0, 0, 0, 0);
    add_target = new QLabel(list_part);
    add_target->setObjectName("add_target");
    list_layout->addWidget(add_target);
    list_layout->addWidget(skills, 1);
    skills_splitter->addWidget(list_part);
    connect(diagram, &condition_diagram::add_requested, skills, &name_picker::focus_filter);
    skills_splitter->setStretchFactor(0, 0);
    skills_splitter->setStretchFactor(1, 1);
    // the diagram keeps its height, the buttons under it come on top
    skills_splitter->setSizes({DIAGRAM_HEIGHT + diagram_layout->spacing() + history->sizeHint().height(), DIAGRAM_HEIGHT * 2});
    connect(skills_splitter, &QSplitter::splitterMoved, this, [this] { sized_by_player = true; });
    auto* skills_box = new QGroupBox(qtTrId("skills.skills"));
    auto* skills_layout = new QVBoxLayout(skills_box);
    skills_layout->addWidget(skills_splitter);

    male = new QRadioButton(qtTrId("hunter.male"));
    male->setObjectName("male_button");
    male->setChecked(true);
    female = new QRadioButton(qtTrId("hunter.female"));
    female->setObjectName("female_button");
    auto* sex = new QButtonGroup(this);
    sex->addButton(male);
    sex->addButton(female);
    weapon_button = new QPushButton;
    weapon_button->setObjectName("weapon_button");
    weapon_button->setIconSize(QSize(card_parts::JEWEL_ICON, card_parts::JEWEL_ICON));
    weapon_button->setAccessibleDescription(qtTrId("hunter.weapon"));
    connect(weapon_button, &QPushButton::clicked, this, &search_form::open_weapons);
    weapon_slots = spin("weapon_slots", 0, 3, 0);
    sex_source = new tinted_label(qtTrId("hunter.locked-to-save"), muted_colour, this);
    sex_source->setObjectName("sex_source");
    sex_source->hide();
    auto* sex_row = new QHBoxLayout;
    sex_row->addWidget(male);
    sex_row->addWidget(female);
    sex_row->addWidget(sex_source);
    sex_row->addStretch();
    auto* hunter_box = new QGroupBox(qtTrId("hunter.hunter"));
    auto* hunter = new QFormLayout(hunter_box);
    hunter->addRow(qtTrId("hunter.sex"), sex_row);
    auto* weapon_row = new QHBoxLayout;
    weapon_row->addWidget(weapon_button);
    weapon_row->addStretch();
    hunter->addRow(qtTrId("hunter.weapon"), weapon_row);
    hunter->addRow(qtTrId("hunter.weapon-slots"), weapon_slots);

    max_penalties = new QComboBox;
    max_penalties->setObjectName("max_penalties");
    max_penalties->addItem(qtTrId("limits.any-penalties"), ANY_PENALTIES);
    for (int count = 0; count <= 5; count++) {
        max_penalties->addItem(QString::number(count), count);
    }
    min_rarity = spin("min_rarity", 1, 10, 1);
    max_rarity = spin("max_rarity", 1, 10, 10);
    max_solutions = spin("max_solutions", 1, 1000000, 100);
    max_solutions->setGroupSeparatorShown(true);
    auto* rarity_row = new QHBoxLayout;
    rarity_row->addWidget(min_rarity);
    rarity_row->addWidget(new QLabel(qtTrId("limits.rarity-to")));
    rarity_row->addWidget(max_rarity);
    rarity_row->addStretch();
    auto* limits_box = new QGroupBox(qtTrId("limits.limits"));
    auto* limits = new QFormLayout(limits_box);
    limits->addRow(qtTrId("limits.penalties-label"), max_penalties);
    limits->addRow(qtTrId("stat.rarity"), rarity_row);
    only_reachable = new QCheckBox(qtTrId("search.only-obtainable"));
    only_reachable->setObjectName("only_reachable");
    set_reach_known(false);
    limits->addRow(QString(), only_reachable);
    limits->addRow(qtTrId("limits.results-label"), max_solutions);

    leave_out_summary = new QPushButton;
    leave_out_summary->setObjectName("leave_out_summary");
    leave_out_summary->setFlat(true);
    leave_out_summary->setStyleSheet("text-align: left;");
    auto* excluded_box = new QGroupBox(qtTrId("leave-out.title"));
    auto* excluded_layout = new QVBoxLayout(excluded_box);
    excluded_layout->addWidget(leave_out_summary);

    search_button = new QPushButton(qtTrId("search.search"));
    search_button->setObjectName("search_button");
    search_button->setIcon(QIcon::fromTheme("edit-find"));
    search_button->setDefault(true);
    search_button->setMinimumHeight(32);
    search_button->setEnabled(false);
    extra_button = new QPushButton(qtTrId("extra.find"));
    extra_button->setObjectName("extra_button");
    extra_button->setMinimumHeight(32);
    extra_button->setEnabled(false);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(search_button, 1);
    buttons->addWidget(extra_button);
    search_reason = new reason_line(this);
    search_reason->setObjectName("search_reason");
    // the skill list keeps its place when the reason goes
    QSizePolicy keeps_place = search_reason->sizePolicy();
    keeps_place.setRetainSizeWhenHidden(true);
    search_reason->setSizePolicy(keeps_place);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(skills_box, 1);
    layout->addWidget(hunter_box);
    layout->addWidget(limits_box);
    layout->addWidget(excluded_box);
    layout->addLayout(buttons);
    layout->addWidget(search_reason);

    connect(min_rarity, &QSpinBox::valueChanged, this, [this](const int value) {
        if (max_rarity->value() < value) {
            max_rarity->setValue(value);
        }
    });
    connect(max_rarity, &QSpinBox::valueChanged, this, [this](const int value) {
        if (min_rarity->value() > value) {
            min_rarity->setValue(value);
        }
    });
    connect(skills, &name_picker::toggled, this, [this](const std::string& name, const bool checked) {
        change_tree(user_data::with_leaf(tree, selected, name, checked), selected, (checked ? qtTrId("step.add") : qtTrId("step.remove")).arg(QString::fromStdString(name)));
    });
    connect(diagram, &condition_diagram::edited, this, &search_form::change_tree);
    connect(search_button, &QPushButton::clicked, this, &search_form::search_requested);
    connect(extra_button, &QPushButton::clicked, this, &search_form::extra_requested);
    connect(leave_out_summary, &QPushButton::clicked, this, &search_form::leave_out_requested);
    connect(exclusions, &exclusion_list::changed, this, &search_form::show_leave_out_count);
    connect(exclusions, &exclusion_list::changed, this, &search_form::changed);
    connect(male, &QRadioButton::toggled, this, &search_form::changed);
    connect(max_penalties, &QComboBox::currentIndexChanged, this, &search_form::changed);
    connect(only_reachable, &QCheckBox::toggled, this, &search_form::changed);
    for (const QSpinBox* box : {weapon_slots, min_rarity, max_rarity, max_solutions}) {
        connect(box, &QSpinBox::valueChanged, this, &search_form::changed);
    }
    set_choices(user_data::form_choices({}, {}, {}, {}, {}, {}));
}

void search_form::set_skill_icons(std::shared_ptr<const skill_icons> icons) {
    skills->set_icons([icons = std::move(icons)](const std::string& name) { return icons->icon_of(name); });
}

void search_form::set_choices(const user_data::form_choices& choices) {
    weapons = choices.get_weapons();
    threshold_levels = choices.get_threshold_levels();
    skills->set_names(choices.get_thresholds());
    skills->set_groups(qtTrId("skills.skill-group"), choices.get_name_groups());
    known = {choices.get_pieces(), choices.get_decorations(), choices.get_materials()};
    for (const exclusion_kind kind : {exclusion_kind::piece, exclusion_kind::decoration, exclusion_kind::material}) {
        exclusions->replace(kind, {});
    }
    weapon = hunter_kind::blademaster;
    show_weapon();
    tree = user_data::condition_group::all_of({});
    selected = {};
    show_condition();
    clear_history();
    fit_diagram();
}

void search_form::clear_history() {
    skills_steps->clear();
    exclusions->clear_history();
}

void search_form::set_game(std::shared_ptr<const user_data::loaded_game> new_game, std::shared_ptr<const game_icons> new_icons, const owned_state* new_owned) {
    game = std::move(new_game);
    icons = std::move(new_icons);
    owned = new_owned;
    show_weapon();
}

const data_structures::weapon* search_form::chosen_weapon() const {
    const int* id = std::get_if<int>(&weapon);
    const auto found = id != nullptr ? std::ranges::find(weapons, *id, &data_structures::weapon::get_id) : weapons.end();
    return found != weapons.end() ? &*found : nullptr;
}

void search_form::show_weapon() {
    const data_structures::weapon* chosen = chosen_weapon();
    const auto* kind = std::get_if<hunter_kind>(&weapon);
    const QString name = chosen != nullptr ? QString::fromStdString(chosen->get_name()) : QString(hunter_kind_name(kind != nullptr ? *kind : hunter_kind::blademaster));
    // one alone would mark a letter
    weapon_button->setText(QString(name).replace("&", "&&"));
    weapon_button->setEnabled(game != nullptr);
    if (game == nullptr || icons == nullptr) {
        weapon_button->setIcon({});
    }
    else if (chosen != nullptr) {
        weapon_button->setIcon(card_parts::weapon_icon(*icons, chosen->get_class(), rarity_color(game->weapon_rarity_of(chosen->get_id()))));
    }
    else {
        weapon_button->setIcon(card_parts::weapon_icon(*icons, icon_class_of(kind != nullptr ? *kind : hunter_kind::blademaster), rarity_color(1)));
    }
    weapon_slots->setEnabled(chosen == nullptr);
    if (chosen != nullptr) {
        weapon_slots->setValue(chosen->get_decoration_slots());
    }
}

void search_form::choose_weapon(const weapon_pick& pick) {
    if (pick == weapon) {
        return;
    }
    weapon = pick;
    {
        const QSignalBlocker quiet(weapon_slots);
        show_weapon();
    }
    Q_EMIT changed();
}

void search_form::open_weapons() {
    const user_data::owned_list nothing({}, {}, {}, {});
    weapon_dialog* dialog = weapon_dialog::for_search(game, icons, weapons, owned != nullptr ? owned->get() : nothing,
                                                       owned != nullptr ? owned->get_monster() : nullptr, weapon, this);
    connect(dialog, &weapon_dialog::chosen_for_search, this, &search_form::choose_weapon);
    dialog->open();
}

user_data::search_conditions search_form::conditions() const {
    const data_structures::weapon* chosen = chosen_weapon();
    const bool blademaster = chosen != nullptr ? !chosen->is_ranged() : weapon != weapon_pick(hunter_kind::gunner);
    const int slots = chosen != nullptr ? chosen->get_decoration_slots() : weapon_slots->value();
    const std::string weapon_name = chosen != nullptr ? chosen->get_name() : std::string();
    return user_data::search_conditions(
        tree, blademaster, male->isChecked(), slots, weapon_name,
        data_structures::exclusions(exclusions->names(exclusion_kind::piece), exclusions->names(exclusion_kind::decoration), exclusions->names(exclusion_kind::material),
                                    min_rarity->value(), max_rarity->value()),
        max_penalties->currentData().toInt(), static_cast<std::uint32_t>(max_solutions->value())
    ).with_only_reachable(only_reachable->isChecked());
}

void search_form::select_penalties(const int value) {
    int index = max_penalties->findData(value);
    if (index < 0) {
        max_penalties->addItem(QString::number(value), value);
        index = max_penalties->count() - 1;
    }
    max_penalties->setCurrentIndex(index);
}

void search_form::set_hunter_sex(const std::optional<search_logic::hunter_sex> sex) {
    locked_sex = sex;
    if (sex.has_value()) {
        (*sex == search_logic::hunter_sex::male ? male : female)->setChecked(true);
    }
    male->setEnabled(!sex.has_value());
    female->setEnabled(!sex.has_value());
    sex_source->setVisible(sex.has_value());
}

search_logic::hunter_sex search_form::sex() const {
    return male->isChecked() ? search_logic::hunter_sex::male : search_logic::hunter_sex::female;
}

void search_form::set_reach_known(const bool is_known) {
    if (!is_known) {
        reach_wanted = reach_wanted || only_reachable->isChecked();
        only_reachable->setChecked(false);
    }
    else if (reach_wanted) {
        reach_wanted = false;
        only_reachable->setChecked(true);
    }
    only_reachable->setEnabled(is_known);
    only_reachable->setToolTip(is_known ? QString() : qtTrId("search.read-the-save"));
}

user_data::search_conditions search_form::as_filled(const user_data::search_conditions& wanted) const {
    const user_data::condition_group& asked = wanted.get_condition();
    const user_data::condition_group known_tree =
        user_data::highest_in_each_group(user_data::without_leaves_named(asked, unknown_thresholds(user_data::leaf_names(asked))), threshold_levels);
    const data_structures::exclusions& excluded = wanted.get_excluded();
    exclusion_lists lists;
    (void) keep_known(exclusion_kind::piece, excluded.get_piece_names(), lists);
    (void) keep_known(exclusion_kind::decoration, excluded.get_decoration_names(), lists);
    (void) keep_known(exclusion_kind::material, excluded.get_material_names(), lists);
    const bool is_male = locked_sex.has_value() ? *locked_sex == search_logic::hunter_sex::male : wanted.is_male();
    const auto known_weapon = wanted.get_weapon_name().empty() ? weapons.end() : std::ranges::find(weapons, wanted.get_weapon_name(), &data_structures::weapon::get_name);
    const bool armed = known_weapon != weapons.end();
    return user_data::search_conditions(
        known_tree, armed ? !known_weapon->is_ranged() : wanted.is_blademaster(), is_male, armed ? known_weapon->get_decoration_slots() : wanted.get_weapon_decoration_slots(),
        armed ? known_weapon->get_name() : std::string(),
        data_structures::exclusions(lists.at(static_cast<std::size_t>(exclusion_kind::piece)), lists.at(static_cast<std::size_t>(exclusion_kind::decoration)),
                                    lists.at(static_cast<std::size_t>(exclusion_kind::material)), excluded.get_min_rarity(), excluded.get_max_rarity()),
        wanted.get_max_negative_thresholds(), wanted.get_max_solutions()
    ).with_only_reachable(wanted.is_only_reachable() && only_reachable->isEnabled());
}

std::vector<user_data::missing_name> search_form::set_conditions(const user_data::search_conditions& wanted) {
    const user_data::search_conditions filled = as_filled(wanted);
    std::vector<user_data::missing_name> missing;
    add_missing(missing, "skill threshold", unknown_thresholds(user_data::leaf_names(wanted.get_condition())));
    change_tree(filled.get_condition(), {}, qtTrId("step.set-skills"));
    (filled.is_male() ? male : female)->setChecked(true);
    weapon_pick pick = filled.is_blademaster() ? hunter_kind::blademaster : hunter_kind::gunner;
    if (!filled.get_weapon_name().empty()) {
        pick = std::ranges::find(weapons, filled.get_weapon_name(), &data_structures::weapon::get_name)->get_id();
    }
    else if (!wanted.get_weapon_name().empty()) {
        missing.emplace_back("weapon", wanted.get_weapon_name());
    }
    choose_weapon(pick);
    weapon_slots->setValue(filled.get_weapon_decoration_slots());
    const data_structures::exclusions& excluded = wanted.get_excluded();
    exclusion_lists lists;
    add_missing(missing, "armor piece", keep_known(exclusion_kind::piece, excluded.get_piece_names(), lists));
    add_missing(missing, "decoration", keep_known(exclusion_kind::decoration, excluded.get_decoration_names(), lists));
    add_missing(missing, "item", keep_known(exclusion_kind::material, excluded.get_material_names(), lists));
    exclusions->set_all(std::move(lists), qtTrId("step.set-leave-out"));
    // the upper bound first, so that the lower one is not pushed back
    max_rarity->setValue(10);
    min_rarity->setValue(excluded.get_min_rarity());
    max_rarity->setValue(excluded.get_max_rarity());
    select_penalties(filled.get_max_negative_thresholds());
    max_solutions->setValue(static_cast<int>(filled.get_max_solutions()));
    reach_wanted = false;
    only_reachable->setChecked(filled.is_only_reachable());
    // only a whole new tree sizes the diagram, while choosing the list stays under the pointer
    fit_diagram();
    return missing;
}

void search_form::add_skills(const std::vector<std::string>& thresholds) {
    user_data::condition_group added = tree;
    QStringList names;
    for (const std::string& threshold : thresholds) {
        names.append(QString::fromStdString(threshold));
        const std::vector<user_data::condition_leaf>& top = added.get_leaves();
        const auto found = std::ranges::find(top, threshold, &user_data::condition_leaf::get_name);
        // a threshold switched off on the top is switched on, the row asks for it
        added = found == top.end() ? user_data::with_leaf(added, {}, threshold, true)
                                   : user_data::with_leaf_enabled(added, {}, static_cast<std::size_t>(found - top.begin()), true);
    }
    change_tree(added, selected, qtTrId("step.add").arg(names.join(", ")));
}

void search_form::change_tree(const user_data::condition_group& new_tree, const user_data::group_path& new_selected, const QString& step) {
    const user_data::condition_group highest = user_data::highest_in_each_group(new_tree, threshold_levels);
    const bool new_condition = highest != tree;
    skills_state before{tree, selected};
    tree = highest;
    selected = new_selected;
    show_condition();
    if (new_condition) {
        skills_steps->push(new snapshot_command<skills_state>(step, std::move(before), skills_state{tree, selected},
                                                              [this](const skills_state& state) { apply_skills(state); }));
        Q_EMIT changed();
    }
}

void search_form::apply_skills(const skills_state& state) {
    tree = state.tree;
    selected = state.selected;
    show_condition();
    Q_EMIT changed();
}

void search_form::show_condition() {
    const std::vector<user_data::group_path> invalid = user_data::invalid_groups(tree);
    diagram->show_tree(tree, selected, invalid);
    add_target->setText(selected.empty() ? qtTrId("skills.add-to-all") : qtTrId("skills.add-to").arg(group_label(tree, selected)));
    std::vector<std::string> checked;
    std::vector<std::string> enabled;
    for (const user_data::condition_leaf& leaf : user_data::group_at(tree, selected).get_leaves()) {
        checked.push_back(leaf.get_name());
        if (leaf.is_enabled()) {
            enabled.push_back(leaf.get_name());
        }
    }
    (void) skills->set_chosen(checked);
    // a threshold of the group stays free in the list, so that it can be unchecked there also when it is switched off below a higher one
    std::vector<std::string> blocked = user_data::blocked_by(enabled, threshold_levels);
    std::erase_if(blocked, [&checked](const std::string& name) { return std::ranges::contains(checked, name); });
    skills->set_blocked(blocked);
    const bool ready = !user_data::wanted_names(tree).empty() && invalid.empty();
    if (user_data::wanted_names(tree).empty()) {
        search_reason->show_reason(notices::just(qtTrId("search.pick-a-skill")), notice_kind::info);
    }
    else if (!invalid.empty()) {
        search_reason->show_reason(notices::just(qtTrId("search.group-asks-too-much")));
    }
    else {
        search_reason->clear();
    }
    search_button->setEnabled(ready);
    extra_button->setEnabled(ready);
}

std::vector<std::string> search_form::unknown_thresholds(std::vector<std::string> names) const {
    std::erase_if(names, [this](const std::string& name) { return std::ranges::contains(threshold_levels, name, &data_structures::skill_threshold::get_name); });
    return names;
}

std::vector<std::string> search_form::keep_known(const exclusion_kind kind, const std::vector<std::string>& wanted, exclusion_lists& lists) const {
    const std::vector<std::string>& names = known.at(static_cast<std::size_t>(kind));
    std::vector<std::string>& kept = lists.at(static_cast<std::size_t>(kind));
    std::vector<std::string> missing;
    for (const std::string& name : wanted) {
        (std::ranges::find(names, name) != names.end() ? kept : missing).push_back(name);
    }
    return missing;
}

void search_form::show_leave_out_count() {
    const auto count = [this](const exclusion_kind kind) { return static_cast<int>(exclusions->names(kind).size()); };
    leave_out_summary->setText(QStringList{qtTrId("count.pieces", count(exclusion_kind::piece)), qtTrId("count.decorations", count(exclusion_kind::decoration)),
                                           qtTrId("count.materials", count(exclusion_kind::material))}.join(", "));
}

void search_form::fit_diagram() {
    if (sized_by_player) {
        return;
    }
    const auto* scroll = diagram_part->findChild<QScrollArea*>("diagram_scroll");
    const int diagram_height = std::min(diagram->sizeHint().height() + 2 * scroll->frameWidth(), DIAGRAM_HEIGHT);
    const int wanted = diagram_part->layout()->spacing() + diagram_part->findChild<QWidget*>("skills_history")->sizeHint().height() + diagram_height;
    const QList<int> sizes = skills_splitter->sizes();
    const int total = sizes.at(0) + sizes.at(1);
    skills_splitter->setSizes({wanted, std::max(total - wanted, DIAGRAM_HEIGHT)});
}

QByteArray search_form::skills_layout() const {
    // a size the player never chose is fitted again next time
    return sized_by_player ? skills_splitter->saveState() : QByteArray();
}

int search_form::width_short_of_one_group() const {
    const QFontMetrics metrics(diagram->font());
    QString widest;
    for (const data_structures::skill_threshold& threshold : threshold_levels) {
        const QString name = QString::fromStdString(threshold.get_name());
        if (metrics.horizontalAdvance(name) > metrics.horizontalAdvance(widest)) {
            widest = name;
        }
    }
    // the name on the top and in a group of nine, whose count box has every number of one digit, measured on a diagram made and thrown away
    const std::string name = widest.toStdString();
    condition_diagram probe;
    probe.setFont(diagram->font());
    probe.show_tree(user_data::condition_group("", std::nullopt, true, {{name}}, {{"", std::nullopt, true, std::vector<user_data::condition_leaf>(9, {name}), {}}}), {}, {});
    const auto* scroll = diagram_part->findChild<QScrollArea*>("diagram_scroll");
    // a group of many skills is higher than the area and scrolls, its scroll bar takes from the width
    return probe.sizeHint().width() + scroll->verticalScrollBar()->sizeHint().width() - scroll->contentsRect().width();
}

void search_form::restore_skills_layout(const QByteArray& state) {
    if (skills_splitter->restoreState(state)) {
        sized_by_player = true;
    }
}

void search_form::request_search() {
    if (search_button->isEnabled()) {
        Q_EMIT search_requested();
    }
}
