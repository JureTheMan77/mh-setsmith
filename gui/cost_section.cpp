#include "cost_section.h"

#include <expected>
#include <functional>
#include <utility>

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>

#include "cost_table.h"
#include "cost_text.h"
#include "flow_layout.h"
#include "material_item.h"
#include "money_label.h"
#include "owned_state.h"
#include "search_session/set_costing.h"
#include "user_data/weapon_paths.h"

using namespace Qt::Literals::StringLiterals;

namespace {
    QLabel* plain(const QString& text, QWidget* parent, const bool muted = false) {
        auto* label = new QLabel(text, parent);
        label->setTextFormat(Qt::PlainText);
        if (muted) {
            label->setProperty("muted", true);
        }
        return label;
    }

    // the items with their icons, in the colour of the game, and have/need
    // a failed write leaves the text as it is
    count_changed material_writer(owned_state* owned) {
        return owned == nullptr ? count_changed() : [owned](const std::string& name, const int count) { (void) owned->set_material(name, count); };
    }

    QWidget* needs_area(const std::vector<user_data::material_need>& materials, const std::shared_ptr<const user_data::loaded_game>& game,
                        const std::shared_ptr<const game_icons>& icons, const count_changed& on_material, QWidget* parent) {
        auto* area = new QWidget(parent);
        auto* flow = new flow_layout(10, area, flow_layout::order::by_columns);
        if (materials.empty()) {
            flow->addWidget(plain("–", area, true));
        }
        for (const user_data::material_need& material : materials) {
            flow->addWidget(material_item(material, game, icons, true, std::nullopt, on_material, area));
        }
        return area;
    }

    QString part_text(const QString& name, const std::uint64_t price, const bool unknown) {
        return u"%1 %2%3"_s.arg(name, money_text(price), unknown ? " + ?" : "");
    }
}

cost_section::cost_section(data_structures::armor_set set, std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons,
                           const std::optional<int> weapon_id, const bool male,
                           owned_state* owned, user_data::cost_choices choices, QWidget* parent)
    : QWidget(parent), set(std::move(set)), game(std::move(game)), icons(std::move(icons)), weapon_id(weapon_id), male(male), owned(owned), choices(std::move(choices)) {
    setObjectName("cost_section");
    layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    refresh();
}

void cost_section::refresh() {
    using user_data::cost_row_kind;
    const user_data::owned_list nothing({}, {}, {}, {});
    const std::expected<user_data::set_cost, user_data::cost_gap> computed =
        user_data::cost_of_set(set, weapon_id, owned != nullptr ? owned->get() : nothing, choices, game->get_armor_costs(!male), game->get_weapons(),
                               game->get_decoration_costs());
    if (!computed) {
        // data the costs do not know, the card stays usable
        last.reset();
        put(plain(qtTrId("cost.unknown"), this, true), qtTrId("cost.unknown"));
        Q_EMIT this->computed();
        return;
    }
    last = *computed;
    const user_data::set_cost& cost = *computed;
    auto* fresh = new QWidget(this);
    auto* box = new QVBoxLayout(fresh);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(6);
    auto* facts = new QGridLayout();
    facts->setHorizontalSpacing(12);
    facts->setVerticalSpacing(6);
    facts->setColumnStretch(1, 1);
    QStringList out;

    QStringList parts = {part_text(qtTrId("cost.pieces"), cost.get_pieces_price(), cost.has_unknown(cost_row_kind::piece)),
                         part_text(qtTrId("cost.decorations"), cost.get_decorations_price(), cost.has_unknown(cost_row_kind::decoration))};
    if (weapon_id) {
        parts.append(part_text(qtTrId("cost.weapon"), cost.get_weapon_price(), cost.has_unknown(cost_row_kind::weapon)));
    }
    auto* money = new QHBoxLayout();
    money->setSpacing(10);
    QLabel* total = plain(money_text(cost.get_total_price()), fresh);
    total->setObjectName("cost_total");
    QFont bold = total->font();
    bold.setBold(true);
    total->setFont(bold);
    money->addWidget(total);
    const QString detail = u"(%1)"_s.arg(parts.join(" · "));
    money->addWidget(plain(detail, fresh, true));
    // read from a save or typed, here too, bold in the tone of what it pays for
    QString held;
    if (owned != nullptr) {
        money->addWidget(plain("· " + qtTrId("hunter.money"), fresh, true));
        auto* hunter_money = new money_label(1, fresh);
        hunter_money->setObjectName("hunter_money");
        if (const std::optional<int> known = owned->get().get_money()) {
            const auto amount = static_cast<std::uint64_t>(*known);
            held = "· " + qtTrId("hunter.money") + " " + money_text(amount);
            const bool unknown = cost.has_unknown(cost_row_kind::piece) || cost.has_unknown(cost_row_kind::decoration) ||
                                 (weapon_id.has_value() && cost.has_unknown(cost_row_kind::weapon));
            hunter_money->setProperty("tone", money_tone(amount, cost.get_total_price(), unknown));
            hunter_money->set_money(known);
        }
        // a failed write leaves the text as it is
        connect(hunter_money, &money_label::money_changed, this, [this](const int amount) { (void) owned->set_money(amount); });
        money->addWidget(hunter_money);
    }
    money->addStretch(1);
    facts->addWidget(plain(qtTrId("cost.cost"), fresh, true), 0, 0);
    facts->addLayout(money, 0, 1);
    out.append(qtTrId("cost.cost") + " " + total->text() + "  " + detail + (held.isEmpty() ? QString() : "  " + held));

    facts->addWidget(plain(qtTrId("cost.materials"), fresh, true), 1, 0, Qt::AlignTop);
    facts->addWidget(needs_area(cost.get_materials(), game, icons, material_writer(owned), fresh), 1, 1);
    out.append(qtTrId("cost.materials") + " " + needs_text(cost.get_materials()));

    // from the defence the card shows
    const int beside_pieces = set.get_defence_from_skills() + game->defence_beside_armor(weapon_id);
    const QString upgrade = qtTrId("cost.upgrade-defence").arg(money_text(cost.get_upgrade_price())).arg(cost.get_defence_before() + beside_pieces)
                                .arg(cost.get_defence_after() + beside_pieces);
    facts->addWidget(plain(qtTrId("cost.upgrade"), fresh, true), 2, 0);
    facts->addWidget(plain(upgrade, fresh), 2, 1);
    facts->addWidget(needs_area(cost.get_upgrade_materials(), game, icons, material_writer(owned), fresh), 3, 1);
    out.append(qtTrId("cost.upgrade") + " " + upgrade);
    out.append(needs_text(cost.get_upgrade_materials()));
    box->addLayout(facts);

    auto* by_piece = new QToolButton(fresh);
    by_piece->setObjectName("by_piece");
    by_piece->setText(qtTrId("cost.by-piece") + (table_open ? " ▾" : " ▸"));
    by_piece->setAutoRaise(true);
    by_piece->setCursor(Qt::PointingHandCursor);
    connect(by_piece, &QToolButton::clicked, this, [this] {
        table_open = !table_open;
        refresh();
    });
    box->addWidget(by_piece, 0, Qt::AlignLeft);
    if (table_open) {
        const cost_table::way_chosen on_way = [this](const user_data::cost_row& row, const user_data::cost_way& way) {
            choose_way(row.get_kind(), row.get_id(), way);
        };
        cost_table::have_changed on_have;
        count_changed on_decoration;
        if (owned != nullptr) {
            on_decoration = [this](const std::string& name, const int count) { (void) owned->set_decoration(name, count); };
            on_have = [this](const user_data::cost_row& row, const bool have) {
                if (row.get_kind() == cost_row_kind::weapon) {
                    const data_structures::weapon& weapon = user_data::weapon_by_id(game->get_weapons(), row.get_id());
                    if (!owned->set_weapon(weapon.is_ranged(), weapon.get_name(), have, data_structures::is_bowgun(weapon.get_class()))) {
                        // nothing was written, the box goes back
                        refresh();
                    }
                    return;
                }
                for (const auto& piece : {set.get_helmet(), set.get_plate(), set.get_gauntlets(), set.get_waist(), set.get_leggings()}) {
                    if (piece->get_id() == row.get_id()) {
                        if (!owned->set_armor(std::to_underlying(piece->get_type()) + 1, piece->get_name(), have)) {
                            refresh();
                        }
                        return;
                    }
                }
            };
        }
        auto* table = new cost_table(cost, game, icons, on_way, on_have, material_writer(owned), on_decoration, fresh);
        box->addWidget(table);
        out.append(table->text_lines());
    }

    put(fresh, out.join("\n"));
    Q_EMIT this->computed();
}

void cost_section::choose_way(const user_data::cost_row_kind kind, const int id, const user_data::cost_way& way) {
    choices = choices.with_way(kind, id, way);
    Q_EMIT way_chosen(kind, id, way);
    refresh();
}

void cost_section::choose_weapon(const std::optional<int> id) {
    if (weapon_id && !keep_weapon_ways) {
        choices = choices.without_weapon(*weapon_id);
    }
    weapon_id = id;
    Q_EMIT weapon_chosen(id);
    refresh();
}

void cost_section::choose_bowgun_target(const int id, const data_structures::bowgun_state& target) {
    choices = choices.with_bowgun_target(id, target);
    Q_EMIT bowgun_target_chosen(id, target);
    refresh();
}

QWidget* cost_section::materials_area(const std::vector<user_data::material_need>& materials, const std::shared_ptr<const user_data::loaded_game>& game,
                                      const std::shared_ptr<const game_icons>& icons, owned_state* owned, QWidget* parent) {
    return needs_area(materials, game, icons, material_writer(owned), parent);
}

void cost_section::put(QWidget* fresh, const QString& fresh_text) {
    // the old part may be the sender of this change
    if (content != nullptr) {
        layout->removeWidget(content);
        content->hide();
        content->deleteLater();
    }
    content = fresh;
    layout->addWidget(content);
    text = fresh_text;
}
