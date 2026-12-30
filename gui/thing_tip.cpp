#include "thing_tip.h"

#include <algorithm>
#include <utility>

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "common/felyne_quests.h"
#include "game_icons.h"
#include "gear_stats.h"
#include "icons.h"
#include "ratio_label.h"
#include "search_session/obtained_items.h"
#include "thing_look.h"
#include "tinted_label.h"
#include "user_data/weapon_paths.h"
#include "way_words.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using data_structures::step_kind;
    using user_data::gear_kind;
    using user_data::gear_ref;
    using user_data::item_combination;

    constexpr int ICON = 16;
    constexpr int GAP = 5;
    constexpr int COLUMN_GAP = 16;
    // a longer list goes into columns
    constexpr int ROWS = 16;
    constexpr int COMBINATION_ROWS = 12;
    // a description is not wrapped below this
    constexpr int DESCRIPTION_WIDTH = 300;

    // of the weapon, or of the stone
    std::vector<data_structures::weapon_draw> draws_of(const user_data::loaded_game& game, const shown_thing& thing) {
        const data_structures::weapon_tree& weapons = game.get_weapons();
        if (const int* item = std::get_if<int>(&thing)) {
            return weapons.draws_from(*item);
        }
        const gear_ref gear = std::get<gear_ref>(thing);
        const std::optional<data_structures::weapon_draw> draw = gear.get_kind() == gear_kind::weapon ? weapons.draw_of(gear.get_id()) : std::nullopt;
        return draw ? std::vector{*draw} : std::vector<data_structures::weapon_draw>{};
    }

    // from the usual rows up to as many as the screen has, the first count whose columns fit its width
    int rows_of(const std::vector<int>& widths, const int most_rows, const int room) {
        const int count = static_cast<int>(widths.size());
        for (int rows = std::min(ROWS, most_rows); rows < most_rows; rows++) {
            int total = -COLUMN_GAP;
            for (int first = 0; first < count; first += rows) {
                total += COLUMN_GAP + *std::max_element(widths.begin() + first, widths.begin() + std::min(first + rows, count));
            }
            if (total <= room) {
                return rows;
            }
        }
        return most_rows;
    }

    QGridLayout* new_grid() {
        auto* grid = new QGridLayout();
        grid->setHorizontalSpacing(GAP);
        grid->setVerticalSpacing(2);
        return grid;
    }

    // 3 or 1–3
    QString amount_of(const item_combination& one) {
        return one.get_least() == one.get_most() ? QString::number(one.get_most()) : u"%1–%2"_s.arg(one.get_least()).arg(one.get_most());
    }
}

thing_tip::thing_tip(std::shared_ptr<const user_data::loaded_game> game_arg, std::shared_ptr<const game_icons> icons_arg, const shown_thing& thing,
                     const user_data::owned_list& owned, const QString& note, const QSize& room, QWidget* parent)
    : tip_window(true, parent), game(std::move(game_arg)), icons(card_parts::or_none(std::move(icons_arg))), obtained(user_data::obtained_items(*game, owned)) {
    setObjectName("thing_tip");
    const thing_look look(*game, icons, thing);
    QHBoxLayout* head = head_row();
    head->addWidget(new ratio_label([look](const qreal ratio) { return look.draw(card_parts::PIECE_ICON, ratio); }, card_parts::PIECE_ICON, this));
    QLabel* title = card_parts::text_label(look.get_name(), this);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    head->addWidget(title);
    QString first = look.get_name();
    const int* item = std::get_if<int>(&thing);
    if (item != nullptr && obtained && obtained->contains(*item)) {
        head->addSpacing(8);
        const QString mark = u"✓ "_s + qtTrId("tip.obtained");
        head->addWidget(new tinted_label(mark, good_colour, this));
        first += u" "_s + mark;
    }
    head->addStretch(1);
    add_text_line(first);

    const user_data::description_book& descriptions = game->get_descriptions();
    const QString description = QString::fromStdString(item != nullptr ? descriptions.of_item(*item) : descriptions.of(std::get<gear_ref>(thing)));
    if (!description.isEmpty()) {
        add_text_line(description);
    }
    if (item != nullptr) {
        add_item(*item, room);
    }
    else {
        add_gear(std::get<gear_ref>(thing), owned);
    }
    if (!note.isEmpty() && note != look.get_name()) {
        rows()->addSpacing(2);
        rows()->addWidget(new tinted_label(note, muted_colour, this));
        add_text_line(note);
    }
    // as wide as the rest
    if (!description.isEmpty()) {
        add_description(description);
    }
}

void thing_tip::add_heading(QBoxLayout* to, const QString& text) {
    to->addWidget(new tinted_label(text, muted_colour, this));
    add_text_line(text);
}

void thing_tip::add_description(const QString& text) {
    auto* label = new tinted_label(text, muted_colour, this);
    label->setTextFormat(Qt::PlainText);
    QFont italic = label->font();
    italic.setItalic(true);
    label->setFont(italic);
    const int width = std::max(DESCRIPTION_WIDTH, rows()->sizeHint().width() - 2 * PADDING);
    if (label->sizeHint().width() > width) {
        label->setWordWrap(true);
        label->setFixedWidth(width);
        label->setFixedHeight(label->heightForWidth(width));
    }
    rows()->insertWidget(1, label);
}

QWidget* thing_tip::entry(const shown_thing& thing, const QString& more) {
    auto* row = new QWidget(this);
    auto* parts = new QHBoxLayout(row);
    parts->setContentsMargins(0, 0, 0, 0);
    parts->setSpacing(GAP);
    const thing_look look(*game, icons, thing);
    parts->addWidget(new ratio_label([look](const qreal ratio) { return look.draw(ICON, ratio); }, ICON, row));
    parts->addWidget(card_parts::text_label(look.get_name() + more, row));
    parts->addStretch(1);
    return row;
}

void thing_tip::add_gear(const gear_ref& gear, const user_data::owned_list& owned) {
    add_rule();
    auto* both = new QHBoxLayout();
    both->setSpacing(2 * COLUMN_GAP);
    rows()->addLayout(both);
    auto* stats = new gear_stats(*game, icons, gear, this);
    both->addWidget(stats, 1, Qt::AlignTop);
    for (const QString& line : stats->text_lines()) {
        add_text_line(line);
    }

    auto* ways = new QVBoxLayout();
    ways->setSpacing(4);
    const auto next = [&] {
        if (ways->count() > 0) {
            ways->addWidget(rule(this));
        }
    };
    for (const user_data::smithy_recipe& recipe : game->get_smithy().recipes_of(gear)) {
        next();
        add_recipe(ways, recipe, owned);
    }
    if (gear.get_kind() == gear_kind::weapon) {
        if (const std::optional<user_data::weapon_upgrade_recipe>& upgrade = game->get_smithy().upgrade_to(gear.get_id())) {
            next();
            QStringList names;
            for (const int id : upgrade->get_from()) {
                names << QString::fromStdString(user_data::weapon_by_id(game->get_weapons(), id).get_name());
            }
            add_heading(ways, qtTrId("cost.upgrade-from").arg(names.join(u" "_s + qtTrId("common.or") + u" "_s)));
            add_materials(ways, upgrade->get_materials(), {});
        }
        if (!draws_of(*game, gear).empty()) {
            next();
            add_draws(ways, gear);
        }
    }
    if (ways->count() == 0) {
        delete ways;
        return;
    }
    ways->addStretch(1);
    both->addLayout(ways, 1);
}

void thing_tip::add_recipe(QBoxLayout* to, const user_data::smithy_recipe& recipe, const user_data::owned_list& owned) {
    add_heading(to, recipe.get_kind() == step_kind::ticket ? qtTrId("tip.forge-with-ticket") : qtTrId("cost.forge"));
    switch (recipe.get_rule()) {
        case user_data::smithy_rule::always:
            add_heading(to, qtTrId("tip.always-available"));
            break;
        case user_data::smithy_rule::last_quest: {
            const bool done = owned.get_progress().has_value() && owned.get_progress()->get_level() >= common::LAST_LEVEL;
            const QString text = way_words::after_last_quest(*game);
            if (done) {
                to->addWidget(new tinted_label(u"✓ "_s + text, good_colour, this));
                add_text_line(u"✓ "_s + text);
            }
            else {
                add_heading(to, text);
            }
            break;
        }
        case user_data::smithy_rule::keys:
            break;
    }
    add_materials(to, recipe.get_materials(), recipe.get_keys());
}

void thing_tip::add_materials(QBoxLayout* to, const std::vector<data_structures::material_amount>& materials, const std::vector<int>& keys) {
    QGridLayout* grid = new_grid();
    grid->setColumnStretch(2, 1);
    for (const data_structures::material_amount& material : materials) {
        const int row = grid->rowCount();
        const bool is_key = std::ranges::contains(keys, material.get_item_id());
        const bool had = is_key && obtained && obtained->contains(material.get_item_id());
        if (had) {
            grid->addWidget(new tinted_label(u"✓"_s, good_colour, this), row, 0);
        }
        if (is_key) {
            auto* mark = new ratio_label(&key_mark, ICON, this);
            mark->setObjectName("key_mark");
            mark->setAccessibleName(qtTrId("cost.key-material"));
            mark->setFixedWidth(KEY_MARK_WIDTH);
            grid->addWidget(mark, row, 1);
        }
        grid->addWidget(entry(material.get_item_id()), row, 2);
        const QString amount = u"×%1"_s.arg(material.get_amount());
        grid->addWidget(card_parts::text_label(amount, this), row, 3, Qt::AlignRight | Qt::AlignVCenter);
        add_text_line((had ? u"✓ "_s : QString()) + (is_key ? qtTrId("tip.key") + u" "_s : QString()) + QString::fromStdString(material.get_item_name()) + u" "_s + amount);
    }
    if (!keys.empty()) {
        // the names stay in line
        grid->setColumnMinimumWidth(1, KEY_MARK_WIDTH);
        if (obtained) {
            grid->setColumnMinimumWidth(0, fontMetrics().horizontalAdvance(u"✓"_s));
        }
    }
    to->addLayout(grid);
}

void thing_tip::add_draws(QBoxLayout* to, const shown_thing& thing) {
    const std::vector<data_structures::weapon_draw> draws = draws_of(*game, thing);
    add_heading(to, way_words::draw_name());
    const bool of_stone = std::holds_alternative<int>(thing);
    QGridLayout* grid = new_grid();
    grid->setColumnStretch(1, 1);
    for (const data_structures::weapon_draw& draw : draws) {
        const int row = grid->rowCount();
        const int stone = draw.get_stone().get_item_id();
        const shown_thing other = of_stone ? shown_thing(gear_ref(gear_kind::weapon, draw.get_weapon_id())) : shown_thing(stone);
        const bool had = !of_stone && obtained && obtained->contains(stone);
        if (had) {
            grid->addWidget(new tinted_label(u"✓"_s, good_colour, this), row, 0);
        }
        grid->addWidget(entry(other), row, 1);
        const QString chance = u"%1%"_s.arg(draw.get_chance());
        grid->addWidget(card_parts::text_label(chance, this), row, 2, Qt::AlignRight | Qt::AlignVCenter);
        add_text_line((had ? u"✓ "_s : QString()) + thing_look(*game, icons, other).get_name() + u" "_s + chance);
    }
    to->addLayout(grid);
}

void thing_tip::add_item(const int item, const QSize& room) {
    add_combinations(item);
    add_uses(item);
    if (!draws_of(*game, item).empty()) {
        add_rule();
        add_draws(rows(), item);
    }
    if (const std::vector<gear_ref>& gear = game->get_smithy().key_for(item); !gear.empty()) {
        add_key_for(gear, room);
    }
}

void thing_tip::add_combinations(const int item) {
    const user_data::item_combinations& book = game->get_combinations();
    if (const std::vector<item_combination>& made = book.making(item); !made.empty()) {
        add_rule();
        add_heading(rows(), qtTrId("tip.combined-from"));
        QGridLayout* grid = new_grid();
        grid->setColumnStretch(3, 1);
        for (const item_combination& one : made) {
            const int row = grid->rowCount();
            grid->addWidget(entry(one.get_first()), row, 0);
            grid->addWidget(card_parts::text_label(u"+"_s, this), row, 1);
            grid->addWidget(entry(one.get_second()), row, 2);
            QStringList more;
            if (one.is_alchemy()) {
                more << qtTrId("tip.alchemy");
            }
            if (one.get_most() > 1) {
                more << qtTrId("tip.makes").arg(amount_of(one));
            }
            grid->addWidget(new tinted_label(more.join(u", "_s), muted_colour, this), row, 3, Qt::AlignRight | Qt::AlignVCenter);
            const QString chance = u"%1%"_s.arg(one.get_chance());
            grid->addWidget(card_parts::text_label(chance, this), row, 4, Qt::AlignRight | Qt::AlignVCenter);
            more << chance;
            add_text_line(QString::fromStdString(*game->item_name(one.get_first()) + " + " + *game->item_name(one.get_second())) + u", "_s + more.join(u", "_s));
        }
        rows()->addLayout(grid);
    }
    const std::vector<item_combination>& used = book.using_item(item);
    if (used.empty()) {
        return;
    }
    add_rule();
    add_heading(rows(), qtTrId("tip.combines-with"));
    QGridLayout* grid = new_grid();
    constexpr int CELLS = 6; // of one combination, the last one keeps the next column away
    const int count = static_cast<int>(used.size());
    const int columns = (count + COMBINATION_ROWS - 1) / COMBINATION_ROWS;
    const int in_column = (count + columns - 1) / columns;
    for (int index = 0; index < count; index++) {
        const item_combination& one = used.at(static_cast<std::size_t>(index));
        const int row = index % in_column;
        const int first = index / in_column * CELLS;
        const QString amount = one.get_most() > 1 ? u" ×%1"_s.arg(amount_of(one)) : QString();
        const QString chance = u"%1%"_s.arg(one.get_chance());
        grid->addWidget(entry(one.other_than(item)), row, first);
        grid->addWidget(new tinted_label(u"→"_s, muted_colour, this), row, first + 1);
        grid->addWidget(entry(one.get_result(), amount), row, first + 2);
        if (one.is_alchemy()) {
            grid->addWidget(new tinted_label(qtTrId("tip.alchemy"), muted_colour, this), row, first + 3);
        }
        grid->addWidget(card_parts::text_label(chance, this), row, first + 4, Qt::AlignRight | Qt::AlignVCenter);
        if (first > 0) {
            grid->setColumnMinimumWidth(first - 1, COLUMN_GAP - 2 * GAP);
        }
        grid->setColumnStretch(first + 3, 1);
        add_text_line(QString::fromStdString(*game->item_name(one.other_than(item)) + " → " + *game->item_name(one.get_result())) + amount + (one.is_alchemy() ? u", "_s + qtTrId("tip.alchemy") : QString()) + u", "_s + chance);
    }
    rows()->addLayout(grid);
}

void thing_tip::add_uses(const int item) {
    const user_data::material_uses uses = game->get_smithy().uses_of(item);
    QStringList parts;
    if (uses.get_weapons() > 0) {
        parts << qtTrId("count.weapons", uses.get_weapons());
    }
    if (uses.get_pieces() > 0) {
        parts << qtTrId("count.armor-pieces", uses.get_pieces());
    }
    if (uses.get_decorations() > 0) {
        parts << qtTrId("count.decorations", uses.get_decorations());
    }
    if (uses.is_for_armor_upgrades()) {
        parts << qtTrId("tip.armor-upgrades");
    }
    if (parts.isEmpty()) {
        return;
    }
    add_rule();
    add_heading(rows(), qtTrId("tip.material-for"));
    rows()->addWidget(card_parts::text_label(parts.join(u", "_s), this));
    add_text_line(parts.join(u", "_s));
}

void thing_tip::add_key_for(const std::vector<gear_ref>& gear, const QSize& room) {
    add_rule();
    add_heading(rows(), qtTrId("tip.key-for"));
    std::vector<QWidget*> entries;
    std::vector<int> widths;
    int height = 1;
    for (const gear_ref& one : gear) {
        entries.push_back(entry(one));
        add_text_line(thing_look(*game, icons, one).get_name());
        const QSize size = entries.back()->sizeHint();
        widths.push_back(size.width());
        height = std::max(height, size.height());
    }
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(COLUMN_GAP);
    grid->setVerticalSpacing(2);
    // the description and a note still take the room of a few rows
    const int most_rows = std::max(1, (room.height() - rows()->sizeHint().height() - 4 * height) / (height + grid->verticalSpacing()));
    const int in_column = rows_of(widths, most_rows, room.width() - 2 * PADDING);
    for (int index = 0; index < static_cast<int>(entries.size()); index++) {
        grid->addWidget(entries.at(static_cast<std::size_t>(index)), index % in_column, index / in_column);
    }
    rows()->addLayout(grid);
}

bool thing_tip::tells_of(const user_data::loaded_game& game, const shown_thing& thing) {
    if (const int* item = std::get_if<int>(&thing)) {
        return game.item_name(*item).has_value();
    }
    return !game.get_descriptions().of(std::get<gear_ref>(thing)).empty();
}
