#include "leave_out_page.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include "exclusion_list.h"
#include "history_buttons.h"
#include "exclusion_picker.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    const std::array<const char*, EXCLUSION_KINDS> TITLES = {"Pieces", "Decorations", "Materials"};
}

leave_out_page::leave_out_page(exclusion_list* list, QWidget* parent) : QWidget(parent), list(list) {
    kinds = new QTabWidget(this);
    kinds->setObjectName("leave_out_kinds");
    pickers = {
        new exclusion_picker(exclusion_kind::piece, list, "Find a piece", kinds),
        new exclusion_picker(exclusion_kind::decoration, list, "Find a decoration", kinds),
        new exclusion_picker(exclusion_kind::material, list, "Find a material", kinds),
    };
    pickers.at(0)->setObjectName("excluded_pieces");
    pickers.at(1)->setObjectName("excluded_decorations");
    pickers.at(2)->setObjectName("excluded_materials");
    for (exclusion_picker* picker : pickers) {
        kinds->addTab(picker, QString());
    }
    // the history beside Reset in the corner of the kinds
    auto* corner = new QWidget(kinds);
    auto* corner_layout = new QHBoxLayout(corner);
    corner_layout->setContentsMargins(0, 0, 0, 0);
    corner_layout->setSpacing(4);
    auto* history = new history_buttons(list->history(), corner);
    history->setObjectName("leave_out_history");
    corner_layout->addWidget(history);
    reset = new QPushButton("Reset", corner);
    reset->setObjectName("reset_leave_out");
    corner_layout->addWidget(reset);
    kinds->setCornerWidget(corner, Qt::TopRightCorner);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(kinds);
    connect(list, &exclusion_list::changed, this, &leave_out_page::show_counts);
    connect(reset, &QPushButton::clicked, this, &leave_out_page::reset_to_default);
    connect(list, &exclusion_list::locked_changed, this, [this](const bool locked) { setEnabled(!locked); });
    setEnabled(!list->is_locked());
    show_counts();
}

void leave_out_page::set_choices(const user_data::form_choices& choices) {
    pickers.at(0)->set_names(choices.get_pieces());
    pickers.at(1)->set_names(choices.get_decorations());
    pickers.at(2)->set_names(choices.get_materials());
    default_pieces = choices.get_default_excluded_pieces();
    std::ranges::sort(default_pieces);
    show_counts();
}

void leave_out_page::set_icons(const std::shared_ptr<const game_icons>& icons) {
    for (exclusion_picker* picker : pickers) {
        picker->set_icons(icons);
    }
}

void leave_out_page::reset_to_default() {
    list->reset_to({default_pieces, {}, {}});
}

bool leave_out_page::is_default() const {
    std::vector<std::string> pieces = list->names(exclusion_kind::piece);
    std::ranges::sort(pieces);
    return pieces == default_pieces && list->names(exclusion_kind::decoration).empty() && list->names(exclusion_kind::material).empty();
}

void leave_out_page::show_counts() {
    for (std::size_t index = 0; index < EXCLUSION_KINDS; index++) {
        kinds->setTabText(static_cast<int>(index), u"%1 (%2)"_s.arg(TITLES.at(index)).arg(list->names(static_cast<exclusion_kind>(index)).size()));
    }
    reset->setEnabled(!is_default());
}
