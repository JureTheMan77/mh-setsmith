#include "leave_out_page.h"

#include <algorithm>
#include <functional>
#include <map>
#include <utility>

#include <QHBoxLayout>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include "exclusion_list.h"
#include "game_icons.h"
#include "history_buttons.h"
#include "exclusion_picker.h"
#include "rarity_colors.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    const std::array<const char*, EXCLUSION_KINDS> TITLES = {QT_TRID_NOOP("leave-out.pieces"), QT_TRID_NOOP("owned.decorations"), QT_TRID_NOOP("cost.materials")};
    // as in the Owned tab
    constexpr int ROW_ICON = 16;
}

leave_out_page::leave_out_page(exclusion_list* list, QWidget* parent) : QWidget(parent), list(list) {
    kinds = new QTabWidget(this);
    kinds->setObjectName("leave_out_kinds");
    pickers = {
        new exclusion_picker(exclusion_kind::piece, list, qtTrId("leave-out.find-piece"), kinds),
        new exclusion_picker(exclusion_kind::decoration, list, qtTrId("leave-out.find-decoration"), kinds),
        new exclusion_picker(exclusion_kind::material, list, qtTrId("leave-out.find-material"), kinds),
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
    reset = new QPushButton(qtTrId("common.reset"), corner);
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

void leave_out_page::set_game(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons) {
    using drawer = std::function<QIcon(const std::string&)>;
    std::array<drawer, EXCLUSION_KINDS> drawers;
    if (game != nullptr && icons != nullptr && icons->has_icons()) {
        // as the Owned tab draws them
        const auto both_ratios = [](const std::function<QPixmap(qreal)>& draw) {
            QIcon icon;
            for (const qreal ratio : {1.0, 2.0}) {
                icon.addPixmap(draw(ratio));
            }
            return icon;
        };
        std::map<std::string, std::pair<data_structures::armor_piece_type, QColor>> pieces;
        for (const data_structures::armor_piece_record& record : game->get_data().get_armor_pieces()) {
            pieces.try_emplace(record.get_piece()->get_name(), record.get_piece()->get_type(), rarity_color(record.get_rarity()));
        }
        std::map<std::string, QColor> decorations;
        for (const data_structures::decoration& decoration : game->get_data().get_decorations()) {
            decorations.try_emplace(decoration.get_name(), QColor::fromRgb(static_cast<QRgb>(game->decoration_colour_of(decoration.get_id()).value_or(0xFFFFFF))));
        }
        std::map<std::string, std::pair<int, QColor>> materials;
        for (const user_data::material_entry& material : game->get_materials()) {
            materials.try_emplace(material.get_name(), material.get_icon(), QColor::fromRgb(static_cast<QRgb>(material.get_colour())));
        }
        drawers.at(0) = [icons, both_ratios, pieces = std::move(pieces)](const std::string& name) {
            const auto found = pieces.find(name);
            return found == pieces.end() ? QIcon() : both_ratios([&](const qreal ratio) { return icons->piece(found->second.first, found->second.second, ROW_ICON, ratio); });
        };
        drawers.at(1) = [icons, both_ratios, decorations = std::move(decorations)](const std::string& name) {
            const auto found = decorations.find(name);
            return found == decorations.end() ? QIcon() : both_ratios([&](const qreal ratio) { return icons->decoration(found->second, ROW_ICON, ratio); });
        };
        drawers.at(2) = [icons, both_ratios, materials = std::move(materials)](const std::string& name) {
            const auto found = materials.find(name);
            return found == materials.end() ? QIcon() : both_ratios([&](const qreal ratio) { return icons->item(found->second.first, found->second.second, ROW_ICON, ratio); });
        };
    }
    for (std::size_t index = 0; index < EXCLUSION_KINDS; index++) {
        pickers.at(index)->set_icons(icons, drawers.at(index));
    }
    std::array<std::map<std::string, shown_thing>, EXCLUSION_KINDS> things;
    if (game != nullptr) {
        for (const data_structures::armor_piece_record& record : game->get_data().get_armor_pieces()) {
            things.at(0).try_emplace(record.get_piece()->get_name(), user_data::gear_ref(user_data::gear_kind::piece, record.get_piece()->get_id()));
        }
        for (const data_structures::decoration& decoration : game->get_data().get_decorations()) {
            things.at(1).try_emplace(decoration.get_name(), user_data::gear_ref(user_data::gear_kind::decoration, decoration.get_id()));
        }
        for (const user_data::material_entry& material : game->get_materials()) {
            things.at(2).try_emplace(material.get_name(), material.get_item_id());
        }
    }
    for (std::size_t index = 0; index < EXCLUSION_KINDS; index++) {
        pickers.at(index)->set_things([known = std::move(things.at(index))](const std::string& name) {
            const auto found = known.find(name);
            return found == known.end() ? std::nullopt : std::optional(found->second);
        });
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
        kinds->setTabText(static_cast<int>(index), u"%1 (%2)"_s.arg(qtTrId(TITLES.at(index))).arg(list->names(static_cast<exclusion_kind>(index)).size()));
    }
    reset->setEnabled(!is_default());
}
