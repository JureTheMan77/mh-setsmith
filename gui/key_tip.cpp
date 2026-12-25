#include "key_tip.h"

#include <algorithm>
#include <functional>
#include <set>
#include <utility>

#include <QApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include "card_colours.h"
#include "card_parts.h"
#include "common/felyne_quests.h"
#include "floating_ground.h"
#include "game_icons.h"
#include "rarity_colors.h"
#include "ratio_label.h"
#include "search_session/obtained_items.h"
#include "tinted_label.h"
#include "user_data/weapon_paths.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    using user_data::gear_kind;
    using user_data::gear_ref;

    constexpr int ICON = 16;
    constexpr int GAP = 5;
    constexpr int COLUMN_GAP = 16;
    constexpr int PADDING = 10;
    // a longer list goes into columns
    constexpr int ROWS = 16;

    using icon_drawer = std::function<QPixmap(int size, qreal ratio)>;

    // the name of the thing and the icon it has everywhere else in the window
    std::pair<QString, icon_drawer> look_of(const user_data::loaded_game& game, const std::shared_ptr<const game_icons>& icons, const shown_thing& thing) {
        if (const int* item = std::get_if<int>(&thing)) {
            const std::pair<int, int> look = game.item_look(*item).value_or(std::pair(0, 0xFFFFFF));
            return {QString::fromStdString(game.item_name(*item).value_or("")), [icons, look](const int size, const qreal ratio) {
                        return icons->item(look.first, QColor::fromRgb(static_cast<QRgb>(look.second)), size, ratio);
                    }};
        }
        const gear_ref gear = std::get<gear_ref>(thing);
        const int id = gear.get_id();
        switch (gear.get_kind()) {
            case gear_kind::piece: {
                const auto& records = game.get_data().get_armor_pieces();
                const auto found = std::ranges::find_if(records, [id](const data_structures::armor_piece_record& record) { return record.get_piece()->get_id() == id; });
                return {QString::fromStdString(found->get_piece()->get_name()),
                        [icons, type = found->get_piece()->get_type(), colour = rarity_color(found->get_rarity())](const int size, const qreal ratio) {
                            return icons->piece(type, colour, size, ratio);
                        }};
            }
            case gear_kind::weapon: {
                const data_structures::weapon& weapon = user_data::weapon_by_id(game.get_weapons(), id);
                return {QString::fromStdString(weapon.get_name()),
                        [icons, kind = weapon.get_class(), colour = rarity_color(game.weapon_rarity_of(id))](const int size, const qreal ratio) {
                            return icons->weapon(kind, colour, size, ratio);
                        }};
            }
            case gear_kind::decoration: break;
        }
        return {QString::fromStdString(game.get_decoration_lookup().at(id).get_name()),
                [icons, colour = QColor::fromRgb(static_cast<QRgb>(game.decoration_colour_of(id).value_or(0xFFFFFF)))](const int size, const qreal ratio) {
                    return icons->decoration(colour, size, ratio);
                }};
    }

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

    int mark_width(const QWidget& widget) {
        return widget.fontMetrics().horizontalAdvance(u"✓"_s);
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
}

key_tip::key_tip(std::shared_ptr<const user_data::loaded_game> game_arg, std::shared_ptr<const game_icons> icons_arg, const shown_thing& thing,
                 const user_data::owned_list& owned, const QString& note, const QSize& room, QWidget* parent)
    : QFrame(parent, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowTransparentForInput), game(std::move(game_arg)),
      icons(card_parts::or_none(std::move(icons_arg))) {
    setObjectName("key_tip");
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    layout = new QVBoxLayout(this);
    layout->setContentsMargins(PADDING, PADDING - 2, PADDING, PADDING - 2);
    layout->setSpacing(4);
    layout->setSizeConstraint(QLayout::SetFixedSize);

    const auto [name, draw] = look_of(*game, icons, thing);
    auto* head = new QHBoxLayout();
    head->setSpacing(6);
    head->addWidget(new ratio_label([draw](const qreal ratio) { return draw(card_parts::PIECE_ICON, ratio); }, card_parts::PIECE_ICON, this));
    QLabel* title = card_parts::text_label(name, this);
    QFont bold = title->font();
    bold.setBold(true);
    title->setFont(bold);
    head->addWidget(title);
    QString first = name;
    const std::optional<std::set<int>> obtained = user_data::obtained_items(*game, owned);
    const int* item = std::get_if<int>(&thing);
    if (item != nullptr && obtained && obtained->contains(*item)) {
        head->addSpacing(8);
        head->addWidget(new tinted_label(u"✓ obtained"_s, good_colour, this));
        first += u" ✓ obtained"_s;
    }
    head->addStretch(1);
    layout->addLayout(head);
    lines.append(first);

    if (item != nullptr) {
        if (const std::vector<gear_ref>& gear = game->get_smithy().key_for(*item); !gear.empty()) {
            add_gear(gear, room);
        }
    }
    else {
        add_recipes(std::get<gear_ref>(thing), owned);
    }
    add_draws(thing, owned);
    if (!note.isEmpty() && note != name) {
        layout->addSpacing(2);
        layout->addWidget(new tinted_label(note, muted_colour, this));
        lines.append(note);
    }
}

void key_tip::add_heading(const QString& text) {
    layout->addWidget(new tinted_label(text, muted_colour, this));
    lines.append(text);
}

void key_tip::add_line() {
    auto* line = new QFrame(this);
    line->setObjectName("key_tip_rule");
    line->setFixedHeight(1);
    line->setAutoFillBackground(true);
    QPalette colours = line->palette();
    colours.setColor(QPalette::Window, line_colour(QApplication::palette()));
    line->setPalette(colours);
    layout->addWidget(line);
}

void key_tip::add_draws(const shown_thing& thing, const user_data::owned_list& owned) {
    const std::vector<data_structures::weapon_draw> draws = draws_of(*game, thing);
    if (draws.empty()) {
        return;
    }
    if (lines.size() > 1) {
        add_line();
    }
    add_heading(QString::fromStdString(user_data::start_kind_text(data_structures::step_kind::draw)));
    const bool of_stone = std::holds_alternative<int>(thing);
    const std::optional<std::set<int>> obtained = of_stone ? std::nullopt : user_data::obtained_items(*game, owned);
    for (const data_structures::weapon_draw& draw : draws) {
        const int stone = draw.get_stone().get_item_id();
        const shown_thing other = of_stone ? shown_thing(gear_ref(gear_kind::weapon, draw.get_weapon_id())) : shown_thing(stone);
        layout->addWidget(entry(other, obtained.has_value(), obtained && obtained->contains(stone), u", %1%"_s.arg(draw.get_chance())));
    }
}

QWidget* key_tip::entry(const shown_thing& thing, const bool with_mark, const bool is_marked, const QString& more) {
    auto* row = new QWidget(this);
    auto* parts = new QHBoxLayout(row);
    parts->setContentsMargins(0, 0, 0, 0);
    parts->setSpacing(GAP);
    if (with_mark) {
        auto* mark = new tinted_label(is_marked ? u"✓"_s : QString(), good_colour, row);
        mark->setFixedWidth(mark_width(*this));
        parts->addWidget(mark);
    }
    const auto [name, draw] = look_of(*game, icons, thing);
    parts->addWidget(new ratio_label([draw](const qreal ratio) { return draw(ICON, ratio); }, ICON, row));
    parts->addWidget(card_parts::text_label(name + more, row));
    parts->addStretch(1);
    lines.append((is_marked ? u"✓ "_s + name : name) + more);
    return row;
}

void key_tip::add_recipes(const user_data::gear_ref& gear, const user_data::owned_list& owned) {
    const std::optional<std::set<int>> obtained = user_data::obtained_items(*game, owned);
    const std::vector<user_data::smithy_recipe>& recipes = game->get_smithy().recipes_of(gear);
    // recipes that open with the same materials say the same
    std::vector<const user_data::smithy_recipe*> told;
    for (const user_data::smithy_recipe& recipe : recipes) {
        const bool known = std::ranges::any_of(told, [&recipe](const user_data::smithy_recipe* other) {
            return other->get_rule() == recipe.get_rule() && std::ranges::is_permutation(other->get_keys(), recipe.get_keys());
        });
        if (!known) {
            told.push_back(&recipe);
        }
    }
    if (std::ranges::any_of(told, [](const user_data::smithy_recipe* recipe) { return recipe->get_rule() == user_data::smithy_rule::keys; })) {
        add_heading("Key materials");
    }
    for (const user_data::smithy_recipe* recipe : told) {
        if (recipe != told.front()) {
            add_line();
        }
        switch (recipe->get_rule()) {
            case user_data::smithy_rule::always:
                layout->addWidget(card_parts::text_label("Always in the smithy", this));
                lines.append("Always in the smithy");
                break;
            case user_data::smithy_rule::last_quest: {
                const bool done = owned.get_progress().has_value() && owned.get_progress()->get_level() >= common::LAST_LEVEL;
                const QString text = u"After %1"_s.arg(QString::fromStdString(game->quest_name(common::LAST_QUEST).value_or("the last quest")));
                auto* row = new QHBoxLayout();
                row->setSpacing(GAP);
                if (done) {
                    row->addWidget(new tinted_label(u"✓"_s, good_colour, this));
                }
                row->addWidget(card_parts::text_label(text, this));
                row->addStretch(1);
                layout->addLayout(row);
                lines.append(done ? u"✓ "_s + text : text);
                break;
            }
            case user_data::smithy_rule::keys:
                for (const int item : recipe->get_keys()) {
                    layout->addWidget(entry(item, obtained.has_value(), obtained && obtained->contains(item)));
                }
                break;
        }
    }
}

void key_tip::add_gear(const std::vector<user_data::gear_ref>& gear, const QSize& room) {
    add_heading("Key for");
    std::vector<QWidget*> entries;
    std::vector<int> widths;
    int height = 1;
    for (const gear_ref& one : gear) {
        entries.push_back(entry(one, false, false));
        const QSize size = entries.back()->sizeHint();
        widths.push_back(size.width());
        height = std::max(height, size.height());
    }
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(COLUMN_GAP);
    grid->setVerticalSpacing(2);
    // the head, the heading and a note take the room of a few rows
    const int most_rows = std::max(1, (room.height() - 6 * PADDING - 3 * card_parts::PIECE_ICON) / (height + grid->verticalSpacing()));
    const int rows = rows_of(widths, most_rows, room.width() - 2 * PADDING);
    for (int index = 0; index < static_cast<int>(entries.size()); index++) {
        grid->addWidget(entries.at(static_cast<std::size_t>(index)), index % rows, index / rows);
    }
    layout->addLayout(grid);
}

bool key_tip::tells_of(const user_data::loaded_game& game, const shown_thing& thing) {
    if (!draws_of(game, thing).empty()) {
        return true;
    }
    if (const int* item = std::get_if<int>(&thing)) {
        return !game.get_smithy().key_for(*item).empty();
    }
    return !game.get_smithy().recipes_of(std::get<gear_ref>(thing)).empty();
}

QPoint key_tip::place(const QPoint& cursor, const QSize& size, const QRect& screen) {
    // below the arrow of the mouse
    constexpr int below = 18;
    constexpr int above = 4;
    int y = cursor.y() + below;
    if (y + size.height() > screen.bottom() + 1) {
        y = cursor.y() - above - size.height();
    }
    // where neither side has the room the tip covers the cursor
    y = std::clamp(y, screen.top(), std::max(screen.top(), screen.bottom() + 1 - size.height()));
    const int x = std::clamp(cursor.x() + 2, screen.left(), std::max(screen.left(), screen.right() + 1 - size.width()));
    return {x, y};
}

void key_tip::paintEvent(QPaintEvent*) {
    paint_floating_ground(*this);
}
