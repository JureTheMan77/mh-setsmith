#include "extra_sets_panel.h"

#include <algorithm>
#include <ranges>

#include <QApplication>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "count_box.h"
#include "extra_sets_queue.h"
#include "flow_layout.h"
#include "found_card.h"
#include "reason_line.h"
#include "tinted_label.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    // more branches, or one with a longer text, are a list to choose from
    constexpr std::size_t MOST_BRANCH_BUTTONS = 6;
    constexpr qsizetype LONGEST_BRANCH_BUTTON = 50;

    // the chosen one is marked as the chosen part of the condition, a pressed button of a dark style looks like the others
    const QString CHOICE_STYLE = R"(
QPushButton[choice="true"] { border: 1px solid %1; border-radius: 4px; padding: 3px 9px; background: transparent; }
QPushButton[choice="true"]:hover, QPushButton[choice="true"]:focus { background: rgba(128, 128, 128, 0.2); }
QPushButton[choice="true"]:checked { border: 2px solid %2; padding: 2px 8px; }
QPushButton[choice="true"]:disabled { color: %3; }
)";

    // one of a row of choices
    QPushButton* choice_button(const char* name, QButtonGroup* group, QWidget* parent) {
        auto* button = new QPushButton(parent);
        button->setObjectName(name);
        button->setCheckable(true);
        button->setProperty("choice", true);
        group->addButton(button);
        return button;
    }

    // the choices of both rows start at the same place
    QLabel* choice_label(const QString& text, QWidget* parent) {
        QLabel* label = card_parts::muted_label(text, parent);
        const QFontMetrics metrics = label->fontMetrics();
        label->setMinimumWidth(std::max(metrics.horizontalAdvance(qtTrId("extra.penalties")), metrics.horizontalAdvance(qtTrId("extra.branch"))));
        return label;
    }

    // a label in front of buttons that wrap when the width runs out
    std::pair<QWidget*, flow_layout*> choice_row(const QString& label, QWidget* parent) {
        auto* line = new QWidget(parent);
        auto* layout = new QHBoxLayout(line);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(choice_label(label, line));
        auto* area = new QWidget(line);
        auto* buttons = new flow_layout(6, area);
        layout->addWidget(area, 1);
        return {line, buttons};
    }
}

extra_sets_panel::extra_sets_panel(card_context context, extra_sets_queue* queue, user_data::extra_combination row, const std::vector<std::string>& branch_names,
                                   QWidget* parent)
    : card_column(parent), context(std::move(context)), queue(queue), row(std::move(row)) {
    // the list under it has another colour, the cards are made for the window
    setBackgroundRole(QPalette::Window);
    setAutoFillBackground(true);
    extra_sets_panel::refresh_colours();
    rows = new QVBoxLayout(this);
    build_branches(branch_names);
    build_penalties();
    waiting = new tinted_label(qtTrId("search.searching"), muted_colour, this);
    waiting->setObjectName("extra_waiting");
    waiting->hide();
    rows->addWidget(waiting);
    failure = new reason_line(this);
    failure->setObjectName("extra_failure");
    rows->addWidget(failure);
    connect(queue, &extra_sets_queue::found, this, &extra_sets_panel::take);
}

void extra_sets_panel::build_branches(const std::vector<std::string>& branch_names) {
    const std::vector<std::optional<int>>& defences = row.get_branch_defences();
    if (branch_names.size() < 2 || defences.size() != branch_names.size()) {
        return;
    }
    // an unreached branch is below every defence, the first of equal ones is chosen
    branch = static_cast<std::size_t>(std::ranges::max_element(defences) - defences.begin());
    std::vector<std::pair<std::size_t, QString>> reached;
    for (const auto& [index, defence] : std::views::enumerate(defences)) {
        if (!defence.has_value()) {
            continue;
        }
        const auto at = static_cast<std::size_t>(index);
        // a branch without skills of its own asks only for the ones on the top
        const QString name = branch_names.at(at).empty() ? qtTrId("extra.no-other-skill") : QString::fromStdString(branch_names.at(at));
        // the name of a skill may end with a number
        reached.emplace_back(at, u"%1 · %2"_s.arg(name).arg(*defence + defence_beside_armor()));
    }
    const bool few = reached.size() <= MOST_BRANCH_BUTTONS
                     && std::ranges::all_of(reached | std::views::values, [](const QString& text) { return text.size() <= LONGEST_BRANCH_BUTTON; });
    rows->addWidget(few ? branch_buttons(reached) : branch_list(reached));
}

QWidget* extra_sets_panel::branch_buttons(const std::vector<std::pair<std::size_t, QString>>& reached) {
    const auto [line, buttons] = choice_row(qtTrId("extra.branch"), this);
    auto* group = new QButtonGroup(this);
    for (const auto& [at, text] : reached) {
        QPushButton* button = choice_button("extra_branch", group, line);
        button->setText(text);
        button->setChecked(at == branch);
        connect(button, &QPushButton::clicked, this, [this, at] { choose_branch(at); });
        buttons->addWidget(button);
    }
    return line;
}

QWidget* extra_sets_panel::branch_list(const std::vector<std::pair<std::size_t, QString>>& reached) {
    auto* line = new QWidget(this);
    auto* layout = new QHBoxLayout(line);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(choice_label(qtTrId("extra.branch"), line));
    auto* branches = new count_box(line);
    branches->setObjectName("extra_branches");
    // as wide as the panel, not as its longest text
    branches->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    branches->setMinimumContentsLength(20);
    for (const auto& [at, text] : reached) {
        branches->addItem(text, QVariant::fromValue(at));
        if (at == branch) {
            branches->setCurrentIndex(branches->count() - 1);
        }
    }
    connect(branches, &QComboBox::currentIndexChanged, this, [this, branches](const int index) { choose_branch(branches->itemData(index).value<std::size_t>()); });
    layout->addWidget(branches, 1);
    return line;
}

void extra_sets_panel::build_penalties() {
    const auto [line, buttons] = choice_row(qtTrId("extra.penalties"), this);
    penalties = line;
    auto* group = new QButtonGroup(this);
    any_button = choice_button("extra_any_penalties", group, line);
    none_button = choice_button("extra_no_penalties", group, line);
    for (QPushButton* button : {any_button, none_button}) {
        buttons->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, button] {
            clean = button == none_button;
            show_chosen();
        });
    }
    penalties->hide();
    rows->addWidget(penalties);
}

void extra_sets_panel::choose_branch(const std::size_t index) {
    if (branch != index) {
        branch = index;
        // every branch starts with its best set
        clean = false;
    }
    search();
}

void extra_sets_panel::search() {
    if (!known.contains(branch) && !is_waiting()) {
        asked.emplace(queue->request(context.get_game(), context.get_conditions(), row.get_skills(), branch), branch);
    }
    show_chosen();
}

bool extra_sets_panel::is_waiting() const {
    return std::ranges::contains(asked | std::views::values, branch);
}

void extra_sets_panel::keyPressEvent(QKeyEvent* event) {
    event->accept();
}

void extra_sets_panel::refresh_colours() {
    const QPalette palette = QApplication::palette();
    setStyleSheet(set_card::style_sheet()
                  + CHOICE_STYLE.arg(line_colour(palette).name(), highlight_colour(palette).name(), palette.color(QPalette::Disabled, QPalette::ButtonText).name()));
}

int extra_sets_panel::needed_height(const int width) const {
    return rows->hasHeightForWidth() ? rows->totalHeightForWidth(width) : rows->totalSizeHint().height();
}

void extra_sets_panel::take(const int ticket, const std::shared_ptr<const user_data::extra_sets>& sets) {
    const auto mine = asked.find(ticket);
    if (mine == asked.end()) {
        return;
    }
    const std::size_t found_branch = mine->second;
    asked.erase(mine);
    if (sets != nullptr) {
        known.emplace(found_branch, sets);
    }
    if (found_branch != branch) {
        return;
    }
    show_chosen();
    if (sets == nullptr) {
        failure->show_reason(queue->error());
    }
}

void extra_sets_panel::show_chosen() {
    failure->clear();
    const auto found = known.find(branch);
    waiting->setVisible(found == known.end() && is_waiting());
    found_card* shown = nullptr;
    const bool offer = found != known.end() && found->second->has_penalties();
    if (found != known.end() && found->second->get_best().has_value()) {
        const user_data::extra_sets& sets = *found->second;
        const std::optional<data_structures::armor_set>& without = sets.get_without_penalties();
        if (offer) {
            any_button->setText(qtTrId("extra.any-penalties").arg(sets.get_best()->get_final_defence() + defence_beside_armor()));
            none_button->setText(without.has_value() ? qtTrId("extra.no-penalties").arg(without->get_final_defence() + defence_beside_armor()) : qtTrId("extra.no-penalties-unreachable"));
            none_button->setEnabled(without.has_value());
            none_button->setToolTip(without.has_value() ? QString() : qtTrId("extra.every-set-has-one"));
            (clean ? none_button : any_button)->setChecked(true);
        }
        shown = card_for(sets, clean ? *without : *sets.get_best());
    }
    penalties->setVisible(offer);
    for (found_card* card : cards | std::views::values) {
        card->setVisible(card == shown);
    }
}

int extra_sets_panel::defence_beside_armor() const {
    return context.get_game()->defence_beside_armor(context.get_conditions().get_weapon_name());
}

found_card* extra_sets_panel::card_for(const user_data::extra_sets& sets, const data_structures::armor_set& set) {
    found_card*& card = cards[{branch, clean}];
    if (card == nullptr) {
        const user_data::search_conditions& conditions = context.get_conditions();
        card = new found_card(set, context.get_game(), context.get_icons(), sets.get_wanted(), conditions.get_weapon_name(), conditions.is_blademaster(),
                              conditions.is_male(), context.get_exclusions(), context.get_owned(), context.get_goals(), row.get_skills(), this);
        rows->addWidget(card);
        card->toggle();
    }
    return card;
}
