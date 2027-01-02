//
// The window tests on the game data in SETSMITH_DB, which ctest builds from the ISO.
//

#include <iostream>
#include <utility>

#include <QAbstractItemView>
#include <QCompleter>

#include "test_support.h"
#include "common/string_tools.h"
#include "quick_fights.h"
#include "quick_import.h"

#include "common/idle_thread.h"
#include "common/sqlite_error.h"
#include "damage_tip.h"
#include "damage_words.h"
#include "damage_worker.h"
#include "gear_stats.h"
#include "search_session/weapon_words.h"
#include "elided_label.h"
#include "fight_control.h"
#include "monster_state.h"
#include "monster_tile.h"
#include "owned_state.h"
#include "rank_words.h"
#include "creature_details.h"
#include "item_details.h"
#include "creature_words.h"
#include "quest_card.h"
#include "quest_details.h"
#include "zone_details.h"
#include "route_drawing.h"
#include "chain_places.h"
#include "route_chain_view.h"
#include "zone_places.h"
#include "zone_words.h"
#include "extra_sets_panel.h"
#include "extra_sets_queue.h"
#include "goal_name_row.h"
#include "pinned_head.h"
#include "vendor_words.h"
#include "weapon_ways_table.h"
#include "search_session/find_extra.h"
#include "search_session/out_of_reach.h"
#include "search_logic/console_listener.h"
#include "search_logic/result_text.h"
#include "search_logic/search_rules.h"

using namespace gui_test;

namespace {
    // the names Add… of armor offers
    QStringList addable_armor(const owned_page& page) {
        QStringList names;
        for (const auto& [name, icon] : qobject_cast<owned_model*>(owned_view(page, 2)->model())->missing()) {
            names.append(QString::fromStdString(name));
        }
        return names;
    }

    const data_structures::armor_piece_record& armor_record(const std::string& name) {
        const auto& pieces = reference()->game->get_data().get_armor_pieces();
        return *std::ranges::find(pieces, name, [](const data_structures::armor_piece_record& record) { return record.get_piece()->get_name(); });
    }

    // the first piece of the game data only this sex wears
    QString piece_only_for(const search_logic::hunter_sex sex) {
        const search_logic::hunter_sex other = sex == search_logic::hunter_sex::male ? search_logic::hunter_sex::female : search_logic::hunter_sex::male;
        for (const data_structures::armor_piece_record& record : reference()->game->get_data().get_armor_pieces()) {
            if (search_logic::fits_sex(record, sex) && !search_logic::fits_sex(record, other)) {
                return QString::fromStdString(record.get_piece()->get_name());
            }
        }
        return {};
    }

    qsizetype pieces_for(const search_logic::hunter_sex sex) {
        return std::ranges::count_if(reference()->game->get_data().get_armor_pieces(),
                                     [sex](const data_structures::armor_piece_record& record) { return search_logic::fits_sex(record, sex); });
    }

    constexpr int longest_import = 300000; // a quick one, on a slow machine beside other tests
    constexpr int sqlite_busy = 5; // SQLITE_BUSY

    // five long skills, whose suggested name is longer than a typed name may be
    user_data::search_conditions long_search() {
        return {{"Abnormal Sts Atk Up", "Art of Unsheathing", "Attack Up (Large)", "Backpacking Expert", "Carving Celebrity"}, true, true, 0, "", data_structures::exclusions(), 1000, 100};
    }
}

using namespace Qt::Literals::StringLiterals;

class gui_game_tests : public QObject {
    Q_OBJECT

    const window_texts built_in;

    static constexpr int OPENING_PARTS = 8;

    // every thing of the catalog, one of as many shares
    void open_things(const int part) {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_catalog catalog(*reference()->game, reference_book_of_game());
        const auto* panel = child<reference_panel>(page, "reference_panel");
        int number = 0;
        int links = 0;
        for (const user_data::reference_kind kind : user_data::REFERENCE_KINDS) {
            for (const user_data::reference_entry& entry : catalog.entries(kind)) {
                if (number++ % OPENING_PARTS != part) {
                    continue;
                }
                page.open(entry.get_subject());
                QCOMPARE(panel->text_lines().value(0), QString::fromStdString(entry.get_name()));
                for (const reference_link* link : panel->widget()->findChildren<reference_link*>()) {
                    QVERIFY2(catalog.knows(link->get_subject()), entry.get_name().c_str());
                    links++;
                }
                for (const link_table* table : panel->widget()->findChildren<link_table*>()) {
                    for (int row = 0; row < table->model()->rowCount(); row++) {
                        for (int column = 0; column < table->model()->columnCount(); column++) {
                            const table_cell* cell = table->get_rows().cell_at(table->model()->index(row, column));
                            QVERIFY2(cell == nullptr || !cell->get_subject() || catalog.knows(*cell->get_subject()), entry.get_name().c_str());
                        }
                        links++;
                    }
                }
                // the old panel goes
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            }
        }
        QCOMPARE(number, 5458);
        QVERIFY(links > 20000 / OPENING_PARTS);
    }

    // the sources of every item on what gives it: item, amount, percent, both as the panel writes them
    using given_rows = std::multiset<std::tuple<QString, QString, QString>>;

    static std::vector<std::pair<int, user_data::material_source>> all_sources(const user_data::reference_book& book) {
        std::vector<std::pair<int, user_data::material_source>> out;
        for (const int item : reference()->game->get_item_names() | std::views::keys) {
            for (const user_data::material_source& one : book.sources_of(item)) {
                out.emplace_back(item, one);
            }
        }
        return out;
    }

    static QString item_name(const int item) {
        return QString::fromStdString(reference()->game->get_item_names().at(item));
    }

    static QString amount_text(const int amount) {
        return amount > 0 ? QString("×%1").arg(amount) : QString();
    }

    // the rows of a table with an item and what it gives of it, the way may be in front of the item and a single one has no amount
    static void read_given(const link_table& table, given_rows& out) {
        for (int row = 0; row < table.model()->rowCount(); row++) {
            const auto told = [&](const int column) { return column < table.model()->columnCount() ? table.model()->index(row, column).data().toString() : QString(); };
            const auto is_link = [&](const int column) {
                const table_cell* const cell = table.get_rows().cell_at(table.model()->index(row, column));
                return cell != nullptr && cell->get_subject().has_value();
            };
            const int item = is_link(0) ? 0 : 1;
            if (!is_link(item)) {
                continue;
            }
            const QString next = told(item + 1);
            const QString last = told(item + 2);
            if (next.startsWith(u'×')) {
                out.emplace(told(item), next, last);
            }
            else if (next.isEmpty() && (last.endsWith(u'%') || last == "Always")) {
                out.emplace(told(item), "×1", last);
            }
        }
    }

    static given_rows given_on(const reference_panel& panel) {
        given_rows out;
        for (const link_table* table : panel.widget()->findChildren<link_table*>()) {
            read_given(*table, out);
        }
        return out;
    }

    static void drop_old_panels() {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    // Qt Test takes a function whose name ends in _data for the data of another one and never runs it
private Q_SLOTS:
    void diagram_edits_a_group() {
        condition_diagram diagram;
        diagram_edits edits(diagram);
        diagram.show_tree(sample_tree(), {0}, {});
        diagram.show();
        child<QComboBox>(*diagram_node(diagram, "0"), "node_at_least")->setCurrentIndex(0);
        QVERIFY(edits.tree == user_data::with_at_least(sample_tree(), {0}, std::nullopt));
        child<QCheckBox>(*diagram_node(diagram, "1"), "node_enabled")->click();
        QVERIFY(edits.tree == user_data::with_group_enabled(sample_tree(), {1}, true));
        auto* name = child<QLineEdit>(*diagram_node(diagram, "0"), "node_name");
        QCOMPARE(name->text(), QString("Sharp"));
        name->setText("Edge");
        QTest::keyClick(name, Qt::Key_Return);
        QVERIFY(edits.tree == user_data::with_name(sample_tree(), {0}, "Edge"));
        // the diagram keeps the name it told until its owner shows a tree
        diagram.show_tree(sample_tree(), {0}, {});
        child<QCheckBox>(*diagram_node(diagram, "0", 1), "node_enabled")->click();
        QVERIFY(edits.tree == user_data::with_leaf_enabled(sample_tree(), {0}, 1, true));
        QTest::mouseClick(child<QToolButton>(*diagram_node(diagram, "0"), "node_remove"), Qt::LeftButton);
        QVERIFY(edits.tree == user_data::without_group(sample_tree(), {0}));
        QVERIFY(edits.selected.empty());
    }

    // a decoration of size n takes n slots of its colour, in the order of the placement
    void slot_colours_follow_decorations() {
        const reference_search* found = reference();
        const user_data::loaded_game& game = *found->game;
        const auto colour_of = [&](const int id) {
            return QColor::fromRgb(static_cast<QRgb>(game.decoration_colour_of(id).value()));
        };
        std::map<int, int> by_size;
        for (const auto& [id, decoration] : game.get_decoration_lookup()) {
            by_size.try_emplace(decoration.get_slot_size(), id);
        }
        QVERIFY(by_size.contains(1) && by_size.contains(2) && by_size.contains(3));
        // a size 1 decoration in another colour than the size 2 one
        int one = -1;
        for (const auto& [id, decoration] : game.get_decoration_lookup()) {
            if (decoration.get_slot_size() == 1 && colour_of(id) != colour_of(by_size.at(2))) {
                one = id;
                break;
            }
        }
        QVERIFY(one > 0);
        const QColor three = colour_of(by_size.at(3));
        const QColor two = colour_of(by_size.at(2));
        QCOMPARE(slot_colours({by_size.at(3), by_size.at(2), one}, game), (std::vector<QColor>{three, three, three, two, two, colour_of(one)}));
    }

    // every slot row of an open card, the weapon's last, shows the colours of its placed decorations
    void card_slots_show_the_placement() {
        const reference_search* found = reference();
        bool weapon_checked = false;
        for (const data_structures::armor_set& set : found->sets) {
            const user_data::decoration_placement placement = user_data::place_decorations(set, found->game->get_decoration_lookup());
            if (placement.get_containers().at(user_data::decoration_placement::WEAPON).empty()) {
                continue;
            }
            exclusion_list exclusions;
            const auto card = card_of(*found, set, &exclusions);
            card->toggle();
            std::vector<const slot_row*> rows;
            for (const QWidget* widget : card->findChildren<QWidget*>()) {
                if (const auto* row = dynamic_cast<const slot_row*>(widget)) {
                    rows.push_back(row);
                }
            }
            QCOMPARE(rows.size(), size_t{6});
            for (size_t index = 0; index < rows.size(); index++) {
                QCOMPARE(rows.at(index)->get_filled(), slot_colours(placement.get_containers().at(index), *found->game));
            }
            weapon_checked = true;
            break;
        }
        QVERIFY(weapon_checked);
    }

    void card_without_a_found_weapon_shows_no_weapon() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        found_card card(found->sets.front(), found->game, found->icons, found->conditions.wanted_thresholds(), "No Such Weapon", true, true, &exclusions);
        card.toggle();
        const auto* label = card.findChild<QLabel*>("weapon_icon");
        QVERIFY(label != nullptr);
        const QImage shown = label->pixmap().toImage().convertToFormat(QImage::Format_ARGB32);
        const QImage expected = found->icons->weapon(std::nullopt, rarity_color(1), 24, card.devicePixelRatioF()).toImage().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(shown, expected);
    }

    void card_draws_the_icons_it_is_given() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        found_card card(found->sets.front(), found->game, game_icons::none(), found->conditions.wanted_thresholds(), "No Such Weapon", true, true, &exclusions);
        card.toggle();
        const QImage shown = child<QLabel>(card, "weapon_icon")->pixmap().toImage().convertToFormat(QImage::Format_ARGB32);
        const QImage blank = game_icons::none()->weapon(std::nullopt, rarity_color(1), 24, card.devicePixelRatioF()).toImage().convertToFormat(QImage::Format_ARGB32);
        const QImage drawn = found->icons->weapon(std::nullopt, rarity_color(1), 24, card.devicePixelRatioF()).toImage().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(shown, blank);
        QVERIFY(shown != drawn);
    }

    void card_given_no_icons_draws_blank_icons() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, nullptr, std::vector<std::string>{}, "Knockout Dragonsword", true, true, &exclusions, &owned);
        open_weapon_section(card);
        QVERIFY(card.findChild<weapon_tree_view*>() != nullptr);
        QVERIFY(!card.grab().isNull());
        QVERIFY(!has_drawn_pixels(child<QLabel>(card, "weapon_icon")->pixmap().toImage()));
    }

    void card_shows_cost() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        const QString text = card->cost_text();
        QVERIFY2(text.contains("pieces " + money(222220)), qPrintable(text));
        QVERIFY2(text.contains("weapon " + money(281350)), qPrintable(text));
        QVERIFY2(text.contains("decorations " + money(3 * 375)), qPrintable(text));
        QVERIFY2(text.contains(money(222220 + 3 * 375 + 281350)), qPrintable(text));
        QVERIFY2(text.contains(money(347715)), qPrintable(text));
        QVERIFY2(text.contains("defence 516 → 576"), qPrintable(text));
        QVERIFY2(QRegularExpression("HvyFatalisCrmShl \\d+/\\d+").match(text).hasMatch(), qPrintable(text));
    }

    void weapon_row_opens_the_section() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        QVERIFY(card->weapon_text().isEmpty());
        open_weapon_section(*card);
        const QString text = card->weapon_text();
        QVERIFY2(text.contains("From Fire Dragonsword (Forge), 3 steps  " + money(281350)), qPrintable(text));
        card->findChild<QToolButton*>("weapon_toggle")->click();
        settle();
        QVERIFY(card->weapon_text().isEmpty());
    }

    // a click anywhere in the weapon row but its buttons
    void weapon_row_cells_open_the_section() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        for (const char* name : {"weapon_icon", "weapon_name", "weapon_jewels"}) {
            auto* cell = card->findChild<QWidget*>(name);
            QVERIFY2(cell != nullptr, name);
            QTest::mouseClick(cell, Qt::LeftButton);
            settle();
            QVERIFY2(!card->weapon_text().isEmpty(), name);
            card->findChild<QToolButton*>("weapon_toggle")->click();
            settle();
            QVERIFY2(card->weapon_text().isEmpty(), name);
        }
    }

    // the armor holds the Fierce Jewels, the weapon the Attack Jewel
    void weapon_jewel_opens_the_section_its_button_does_not() {
        const user_data::loaded_game& game = *reference()->game;
        const user_data::search_conditions conditions(std::vector<std::string>{}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const user_data::saved_set saved({"Fatalis Head Z", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 1,
                                         {{"Fierce Jewel", 5}, {"Attack Jewel", 1}}, {}, 0, 0, 0, 0, {});
        const user_data::resolved_search resolved =
            user_data::resolve(user_data::saved_search(1, "2026-11-21T12:00:00Z", "Jewel", conditions, {saved}), game.get_data(), game.get_recipes(), game.get_weapons());
        QCOMPARE(resolved.get_sets().size(), std::size_t{1});
        QVERIFY(resolved.get_sets().front().has_value());
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(*resolved.get_sets().front(), &exclusions, &owned);
        card->toggle();
        auto* row = card->findChild<QWidget*>("weapon_jewels");
        QVERIFY(row != nullptr);
        QLabel* jewel = nullptr;
        for (QLabel* label : row->findChildren<QLabel*>()) {
            jewel = label->text() == "Attack Jewel" ? label : jewel;
        }
        QVERIFY(jewel != nullptr);
        auto* leave_out = row->findChild<QToolButton*>();
        QVERIFY(leave_out != nullptr);
        QTest::mouseClick(leave_out, Qt::LeftButton);
        settle();
        QVERIFY(card->weapon_text().isEmpty());
        QVERIFY(exclusions.contains(exclusion_kind::decoration, "Attack Jewel"));
        QTest::mouseClick(jewel, Qt::LeftButton);
        settle();
        QVERIFY(!card->weapon_text().isEmpty());
    }

    // a saved search names a weapon the data no longer has, the row and the list say the same
    void unknown_weapon_stays_named_in_the_list() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "No Such Weapon", true, true, &exclusions, &owned);
        open_weapon_section(card);
        const auto* chosen = child<QLabel>(card, "weapon_chosen");
        QCOMPARE(chosen->text(), QString("No Such Weapon"));
        QCOMPARE(card.findChild<QLabel*>("weapon_name")->text(), chosen->text());
        choose_weapon(card, "Knockout Dragonsword");
        QCOMPARE(card.findChild<QLabel*>("weapon_name")->text(), QString("Knockout Dragonsword"));
        QCOMPARE(chosen->text(), QString("Knockout Dragonsword"));
        choose_no_weapon(card);
        QCOMPARE(card.findChild<QLabel*>("weapon_name")->text(), QString("No Such Weapon"));
        QCOMPARE(chosen->text(), QString("No Such Weapon"));
    }

    // a closed section draws nothing, it draws the newest cost when it opens
    void closed_weapon_section_waits() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        auto* tree = card->findChild<weapon_tree_view*>();
        QVERIFY(tree != nullptr);
        QVERIFY(tree->edge_paths().empty());
        open_weapon_section(*card);
        QVERIFY(!tree->edge_paths().empty());
        QVERIFY2(card->weapon_text().contains("From Fire Dragonsword (Forge)"), qPrintable(card->weapon_text()));
        auto* toggle = card->findChild<QToolButton*>("weapon_toggle");
        toggle->click();
        have_box(*card, "Knockout Dragonsword")->click();
        settle();
        toggle->click();
        settle();
        QVERIFY2(card->weapon_text().contains("Knockout Dragonsword (Owned)\nUpgrade from Smolder Dragonsword"), qPrintable(card->weapon_text()));
    }

    // the way is chosen beside the tree, the table only tells it
    void weapon_table_tells_the_way() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        QVERIFY(card->findChild<QComboBox*>("way_weapon") == nullptr);
        QVERIFY2(card->cost_text().contains("| from Fire Dragonsword, forge, 3 steps |"), qPrintable(card->cost_text()));
        pick_way(*card, "Bone Blade", "Forge");
        QVERIFY2(card->cost_text().contains("| from Bone Blade, forge, 8 steps |"), qPrintable(card->cost_text()));
        QVERIFY2(card->cost_text().contains("weapon " + money(289700)), qPrintable(card->cost_text()));
    }

    void swap_weapon_changes_the_card() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_weapon_section(*card);
        const user_data::loaded_game& game = *reference()->game;
        weapon_dialog* dialog = open_weapon_dialog(*card);
        QVERIFY(dialog != nullptr);
        auto* classes = child<QComboBox>(*dialog, "weapon_class");
        // every blade weapon with the slots of the set is in one of the eight classes
        QCOMPARE(classes->count(), 8);
        std::set<int> offered;
        for (int index = 0; index < classes->count(); index++) {
            classes->setCurrentIndex(index);
            const QAbstractItemModel* model = child<QTreeView>(*dialog, "weapon_list")->model();
            for (int row = 0; row < model->rowCount(); row++) {
                const data_structures::weapon& weapon = user_data::weapon_by_id(game.get_weapons(), model->index(row, 0).data(weapon_table_model::ID_ROLE).toInt());
                QVERIFY2(!weapon.is_ranged() && weapon.get_decoration_slots() >= set->get_weapon_decoration_slots(), weapon.get_name().c_str());
                QCOMPARE(std::to_underlying(weapon.get_class()), classes->currentData().toInt());
                offered.insert(weapon.get_id());
            }
        }
        QCOMPARE(offered.size(), user_data::swap_weapons(game.get_weapons(), false, set->get_weapon_decoration_slots()).size());
        dialog->reject();
        settle();
        choose_weapon(*card, "Red Dragonsword");
        const std::optional<data_structures::weapon> red = game.get_weapons().find("Red Dragonsword");
        QVERIFY(red.has_value());
        const std::uint64_t price = user_data::cost_of_set(*set, red->get_id(), owned.get(), {}, game.get_armor_costs(false), game.get_weapons(),
                                                           game.get_decoration_costs()).value()
                                        .get_weapon_price();
        QVERIFY2(card->cost_text().contains("weapon " + money(price)), qPrintable(card->cost_text()));
        QCOMPARE(card->findChild<QLabel*>("weapon_icon")->toolTip(), QString("Red Dragonsword"));
    }

    // the ids of the skills the set reaches, as the rules of the weapon take them
    static std::set<int> reached_ids(const data_structures::armor_set& set) {
        std::set<int> out;
        for (const data_structures::skill_threshold& threshold : set.get_reached_thresholds()) {
            out.insert(threshold.get_threshold_id());
        }
        return out;
    }

    static user_data::weapon_in_set in_set(const std::string& weapon, const std::set<int>& thresholds, const data_structures::bowgun_state& state = {}) {
        const user_data::loaded_game& game = *reference()->game;
        return user_data::weapon_with_skills(game.weapon_stats_of(game.get_weapons().find(weapon).value().get_id()), thresholds, state);
    }

    // the text of a value of the weapon, nothing when the card does not show it
    static user_data::weapon_damage damage_in_set(const std::string& weapon, const std::set<int>& thresholds, const std::optional<std::string>& monster = std::nullopt,
                                                  const data_structures::bowgun_state& state = {}) {
        const user_data::loaded_game& game = *reference()->game;
        return user_data::damage_with_skills(game.weapon_stats_of(game.get_weapons().find(weapon).value().get_id()), thresholds, state, game.monster_named(monster), game.get_moves());
    }

    // of a hunter with the set and the weapon
    static user_data::worn_defence defence_with(const data_structures::armor_set& set, const std::string& weapon) {
        const int beside = reference()->game->defence_beside_armor(weapon);
        return {set.get_sum_defence() + beside, set.get_final_defence() + beside};
    }

    static QString damage_worn(const data_structures::armor_set& set, const std::string& weapon, const user_data::hunted_monster& monster) {
        const user_data::loaded_game& game = *reference()->game;
        return QString::number(user_data::damage_with_skills(game.weapon_stats_of(game.get_weapons().find(weapon).value().get_id()), reached_ids(set), {}, game.target_of(monster), game.get_moves(),
                                                             monster.uses_close_coating(), defence_with(set, weapon))
                                   .get_with_skills().get_per_minute());
    }

    // how long it took depends on the damage
    static bool is_fight(const QString& about, const QString& against) {
        return QRegularExpression("^\\d+ min( \\d+ s)? of attacks on " + QRegularExpression::escape(against) + "$").match(about).hasMatch();
    }

    static std::optional<QString> fact(const QWidget& widget, const QString& name) {
        const QList<QLabel*> found = widget.findChildren<QLabel*>(name);
        QStringList texts;
        for (const QLabel* label : found) {
            texts.append(label->text());
        }
        return found.isEmpty() ? std::nullopt : std::optional(texts.join(" "));
    }

    static QString tone(const QWidget& widget, const QString& name) {
        const auto* label = widget.findChild<QLabel*>(name);
        return label != nullptr ? label->property("tone").toString() : u"none"_s;
    }

    void card_shows_the_weapon_in_the_set() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        const user_data::weapon_in_set expected = in_set("Knockout Dragonsword", reached_ids(*set));
        const int more = expected.get_with_skills().get_attack() - expected.get_plain().get_attack();
        QCOMPARE(fact(*card, "weapon_attack"), QString::number(expected.get_with_skills().get_attack()));
        QCOMPARE(tone(*card, "weapon_attack"), more > 0 ? QString("good") : more < 0 ? QString("bad") : QString());
        QCOMPARE(fact(*card, "weapon_attack_change"), more != 0 ? std::optional(u"(%1)"_s.arg(card_parts::signed_number(more))) : std::nullopt);
        QCOMPARE(fact(*card, "weapon_attribute"), QString::number(expected.get_with_skills().get_attributes().front().get_value()));
        QCOMPARE(card->findChild<QLabel*>("weapon_attribute_icon")->toolTip(), QString("Dragon"));
        QCOMPARE(fact(*card, "weapon_affinity"), QString("0%"));
        auto* bar = card->findChild<sharpness_bar*>("weapon_sharpness");
        QVERIFY(bar != nullptr && bar->isVisibleTo(card.get()));
        sharpness_bar same(nullptr);
        same.set_sharpness(*expected.get_with_skills().get_sharpness(), expected.sharpness_change());
        same.setPalette(bar->palette());
        const auto drawn = [](QWidget& one) {
            QPixmap picture(one.size());
            picture.fill(Qt::gray);
            one.render(&picture, QPoint(), QRegion(), QWidget::RenderFlags());
            return picture.toImage();
        };
        QCOMPARE(drawn(*bar), drawn(same));
    }

    static void show_facts(weapon_facts& facts, const std::string& weapon, const std::set<int>& thresholds) {
        const user_data::weapon_damage damage = damage_in_set(weapon, thresholds);
        facts.show(reference()->game->get_weapons().find(weapon)->get_id(), in_set(weapon, thresholds), &damage, user_data::target::none());
    }

    void card_shows_the_damage() {
        const std::vector<std::tuple<const char*, std::set<int>, QString>> cases = {{"Teostra del Sol", {29}, "good"}, {"Knockout Dragonsword", {30, 80}, "bad"},
                                                                                    {"Akantor Bow", {215}, "good"}, {"Raven Heirloom", {170}, "good"},
                                                                                    {"Rajang Barrage", {47}, "good"}, {"Rajang Barrage", {186}, ""}};
        for (const auto& [name, thresholds, colour] : cases) {
            QWidget holder;
            weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
            const user_data::weapon_in_set weapon = in_set(name, thresholds);
            const user_data::target& monster = reference()->game->monster_named("Tigrex");
            const user_data::weapon_damage damage = damage_in_set(name, thresholds, "Tigrex");
            facts.show(1, weapon, &damage, monster);
            const int now = damage.get_with_skills().get_per_minute();
            const int more = now - damage.get_plain().get_per_minute();
            QCOMPARE(fact(holder, "weapon_damage"), QString::number(now));
            QVERIFY2(tone(holder, "weapon_damage") == colour, qPrintable(u"%1: %2 instead of %3"_s.arg(name).arg(now).arg(now - more)));
            QCOMPARE(fact(holder, "weapon_damage_change"), more != 0 ? std::optional(u"(%1)"_s.arg(card_parts::signed_number(more))) : std::nullopt);
            // the name and the change tell the same as the number
            QWidget* part = holder.findChild<QLabel*>("weapon_damage")->parentWidget();
            const std::optional<shown_damage> shown = damage_shown_by(part);
            QVERIFY(shown.has_value() && user_data::total_of(shown->get_parts()) == now);
            QVERIFY2(is_fight(shown->get_about(), "G rank Tigrex"), qPrintable(shown->get_about()));
        }
        // after the attack, before the element
        QWidget holder;
        weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
        show_facts(facts, "Teostra del Sol", {});
        holder.resize(900, 100);
        holder.show();
        const auto left = [&holder](const char* name) { return holder.findChild<QLabel*>(name)->mapTo(&holder, QPoint()).x(); };
        QVERIFY(left("weapon_attack") < left("weapon_damage") && left("weapon_damage") < left("weapon_attribute"));
    }

    void card_tells_of_the_affinity_of_sharpness() {
        QWidget holder;
        weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
        const auto tip = [&holder] { return holder.findChild<QLabel*>("weapon_affinity")->parentWidget()->toolTip(); };
        show_facts(facts, "Akantor Broadswrd S", {29});
        QCOMPARE(tip(), QString("+5% from Sharpness +1"));
        show_facts(facts, "Akantor Broadswrd S", {32});
        QCOMPARE(tip(), QString());
        show_facts(facts, "Ukanlos Slicer", {29});
        QCOMPARE(tip(), QString());
    }

    // green for more than without the skills, red for less, the difference itself keeps the muted colour
    void card_colours_a_raised_and_a_lowered_value() {
        for (const auto& [thresholds, attack, change, colour] : {std::tuple<std::set<int>, QString, QString, QString>({29, 77}, "1128", "(+72)", "good"),
                                                                 {{30, 80}, "1008", "(−48)", "bad"}}) {
            QWidget holder;
            weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
            show_facts(facts, "Knockout Dragonsword", thresholds);
            QCOMPARE(fact(holder, "weapon_attack"), attack);
            QCOMPARE(fact(holder, "weapon_attack_change"), change);
            QCOMPARE(tone(holder, "weapon_attack"), colour);
            QCOMPARE(tone(holder, "weapon_attack_change"), QString());
            QVERIFY(holder.findChild<QLabel*>("weapon_attack_change")->property("muted").toBool());
            QCOMPARE(tone(holder, "weapon_attribute"), QString());
        }
        QWidget holder;
        weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
        show_facts(facts, "Melting Wail+", {67, 68});
        QCOMPARE(fact(holder, "weapon_attribute"), QString("210 200"));
        QCOMPARE(tone(holder, "weapon_attribute"), QString("good"));
        show_facts(facts, "Akantor Broadswrd S", {29});
        QCOMPARE(fact(holder, "weapon_affinity"), QString("45%"));
        QCOMPARE(tone(holder, "weapon_affinity"), QString("good"));
        show_facts(facts, "Akantor Broadswrd S", {35});
        QCOMPARE(tone(holder, "weapon_affinity"), QString("bad"));
        show_facts(facts, "Ukanlos Slicer", {});
        QCOMPARE(fact(holder, "weapon_affinity"), QString("−30%"));
        QCOMPARE(tone(holder, "weapon_affinity"), QString());
        show_facts(facts, "Rajang Barrage", {47, 217});
        QCOMPARE(fact(holder, "weapon_reload"), QString("Fast"));
        QCOMPARE(tone(holder, "weapon_reload"), QString("good"));
        QCOMPARE(fact(holder, "weapon_recoil"), QString("Strong"));
        QCOMPARE(tone(holder, "weapon_recoil"), QString("bad"));
    }

    // the last shot of the chain is the one a bow is used for
    void card_names_the_shots_of_a_bow() {
        QWidget holder;
        weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
        const auto shots = [&holder] { return holder.findChildren<QLabel*>("weapon_shot"); };
        show_facts(facts, "Hunter's Bow I", {});
        QCOMPARE(fact(holder, "weapon_shot"), QString("Rapid 1 Rapid 1 Rapid 2"));
        QVERIFY(shots().last()->font().bold() && !shots().first()->font().bold());
        QVERIFY(shots().first()->property("muted").toBool() && !shots().last()->property("muted").toBool());
        QCOMPARE(tone(holder, "weapon_shot"), QString());
        QCOMPARE(fact(holder, "weapon_shot_bonus"), std::nullopt);
        show_facts(facts, "Hunter's Bow I", {55});
        QCOMPARE(fact(holder, "weapon_shot_bonus"), QString("(+10%) (+10%) (+10%)"));
        QCOMPARE(shots().last()->property("tone").toString(), QString("good"));
        QCOMPARE(shots().first()->property("tone").toString(), QString());
        show_facts(facts, "Hunter's Bow I", {170});
        QCOMPARE(shots().size(), 4);
        QCOMPARE(shots().last()->text(), QString("Scatter 2"));
        QCOMPARE(shots().last()->property("tone").toString(), QString("good"));
        show_facts(facts, "Hunter's Bow I", {56});
        QCOMPARE(shots().last()->property("tone").toString(), QString());
    }

    // only the values of the kind of weapon stay after each change
    void card_weapon_facts_follow_the_weapon() {
        QWidget holder;
        weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
        const auto shown = [&holder] {
            QStringList out;
            for (const char* name : {"weapon_attack", "weapon_attribute", "weapon_sharpness", "weapon_shot", "weapon_reload", "weapon_recoil"}) {
                if (holder.findChild<QWidget*>(name) != nullptr) {
                    out.append(QString(name).section('_', 1));
                }
            }
            return out.join(' ');
        };
        show_facts(facts, "Bone Shooter", {});
        QCOMPARE(shown(), QString("attack reload recoil"));
        show_facts(facts, "Blango Fur Bow I", {});
        QCOMPARE(shown(), QString("attack attribute shot"));
        show_facts(facts, "Knockout Dragonsword", {});
        QCOMPARE(shown(), QString("attack attribute sharpness"));
        show_facts(facts, "Valkyrie Blade", {});
        QCOMPARE(shown(), QString("attack sharpness"));
        facts.clear();
        QCOMPARE(shown(), QString());
        QVERIFY(holder.findChildren<QLabel*>().isEmpty());

        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_weapon_section(*card);
        choose_weapon(*card, "Valkyrie Blade");
        QCOMPARE(fact(*card, "weapon_attack"), QString::number(in_set("Valkyrie Blade", reached_ids(*set)).get_with_skills().get_attack()));
        QCOMPARE(fact(*card, "weapon_attribute"), std::nullopt);
        found_card none(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "", true, true, &exclusions, &owned);
        none.toggle();
        QCOMPARE(fact(none, "weapon_attack"), std::nullopt);
        QVERIFY(none.findChild<sharpness_bar*>() == nullptr);
    }

    // the game adds the base of the hunter and the defence of the weapon to that of the pieces, so do the card and its folded line
    void card_defence_counts_the_hunter_and_the_weapon() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const int armor = set->get_final_defence() + 1;
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "Valkyrie Blade", true, true, &exclusions, &owned);
        QCOMPARE(fact(card, "defence"), QString::number(armor + 6));
        QVERIFY(card.header_text().startsWith(QString::number(armor + 6)));
        open_weapon_section(card);
        QVERIFY2(fact(card, "defence_line")->contains(u"<b>%1</b>"_s.arg(armor + 6)) && fact(card, "defence_line")->contains(", weapon 6)"), qPrintable(*fact(card, "defence_line")));
        choose_weapon(card, "Knockout Dragonsword");
        QCOMPARE(fact(card, "defence"), QString::number(armor));
        QVERIFY(card.header_text().startsWith(QString::number(armor)));
        QVERIFY(fact(card, "defence_line")->contains(u"<b>%1</b> (base 1, pieces %2, "_s.arg(armor).arg(set->get_sum_defence())) &&
                !fact(card, "defence_line")->contains("weapon"));
        choose_weapon(card, "Valkyrie Blade");
        QCOMPARE(fact(card, "defence"), QString::number(armor + 6));
    }

    // what the skills add stands beside the affinity and the element as beside the attack
    void changed_affinity_and_element_tell_by_how_much() {
        QWidget holder;
        weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
        // Sharpness +1: Gaelic Flame goes from blue to white, Imperial Sword from green to blue, Last Gaelic Flame is white without it
        show_facts(facts, "Gaelic Flame", {29});
        QCOMPARE(fact(holder, "weapon_affinity"), QString("20%"));
        QCOMPARE(fact(holder, "weapon_affinity_change"), QString("(+5%)"));
        QVERIFY(holder.findChild<QLabel*>("weapon_affinity_change")->property("muted").toBool());
        show_facts(facts, "Imperial Sword", {29});
        QCOMPARE(fact(holder, "weapon_affinity"), QString("15%"));
        QCOMPARE(fact(holder, "weapon_affinity_change"), QString("(+5%)"));
        show_facts(facts, "Last Gaelic Flame", {29});
        QCOMPARE(fact(holder, "weapon_affinity"), QString("20%"));
        QCOMPARE(fact(holder, "weapon_affinity_change"), std::nullopt);
        QCOMPARE(fact(holder, "weapon_attribute_change"), std::nullopt);
        // Reckless Abandon backwards takes 5 and the element skill adds a fifth
        show_facts(facts, "Knockout Dragonsword", {35, 68});
        QCOMPARE(fact(holder, "weapon_affinity_change"), QString("(−5%)"));
        QCOMPARE(fact(holder, "weapon_attribute"), QString("640"));
        QCOMPARE(fact(holder, "weapon_attribute_change"), QString("(+100)"));
    }

    // the button that opens the weapon stands right behind its name
    void weapon_details_stand_beside_the_name() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(*sketch_set(), &exclusions, &owned);
        card->resize(1000, 700);
        card->show();
        card->toggle();
        settle();
        const auto* name = child<QLabel>(*card, "weapon_name");
        auto* toggle = child<QToolButton>(*card, "weapon_toggle");
        const auto left_of = [&card](const QWidget* widget) { return widget->mapTo(card.get(), QPoint()).x(); };
        QCOMPARE(toggle->text(), QString("▸"));
        QCOMPARE(toggle->accessibleName(), QString("Weapon details"));
        const int gap = left_of(toggle) - (left_of(name) + name->width());
        QVERIFY2(gap >= 0 && gap <= 16, qPrintable(QString::number(gap)));
        toggle->click();
        settle();
        QCOMPARE(toggle->text(), QString("▾"));
        choose_weapon(*card, "Valkyrie Blade");
        QVERIFY(left_of(toggle) >= left_of(child<QLabel>(*card, "weapon_name")) + child<QLabel>(*card, "weapon_name")->width());
    }

    // the upgrade starts from the defence the card shows, with the skill, the hunter and the weapon
    void upgrade_starts_from_the_shown_defence() {
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Medium)"}}, {});
        const user_data::search_conditions conditions(tree, true, true, 1, "", data_structures::exclusions(), 1000, 100);
        user_data::extra_progress progress;
        const user_data::extra_result found = user_data::find_combinations(conditions, *reference()->game, {{"Defense +20"}}, progress);
        QCOMPARE(found.get_found().size(), size_t{1});
        exclusion_list exclusions;
        extra_skills_page page;
        page.resize(1000, 700);
        page.show();
        page.show_running("Attack Up (Medium)");
        page.set_cards(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr));
        page.set_branch_names(found.get_branch_names());
        page.show_found(found.get_found());
        QTreeWidgetItem* row = child<QTreeWidget>(page, "extra_list")->topLevelItem(0);
        row->setExpanded(true);
        const QWidget* panel = child<QTreeWidget>(page, "extra_list")->itemWidget(row->child(0), 0);
        QTRY_VERIFY_WITH_TIMEOUT(panel->findChild<found_card*>() != nullptr, 300000);
        found_card* card = panel->findChild<found_card*>();
        if (!card->is_open()) {
            card->toggle();
        }
        card->findChild<QToolButton*>("weapon_toggle")->click();
        settle();
        QVERIFY2(!fact(*card, "defence_line")->contains("skill 0") && fact(*card, "defence_line")->contains("skill +"), qPrintable(*fact(*card, "defence_line")));
        for (const char* weapon : {"Valkyrie Blade", "Knockout Dragonsword"}) {
            choose_weapon(*card, weapon);
            const int shown = fact(*card, "defence")->toInt();
            const QRegularExpressionMatch upgrade = QRegularExpression("defence (\\d+) → (\\d+)").match(card->cost_text());
            QVERIFY2(upgrade.hasMatch(), qPrintable(card->cost_text()));
            QCOMPARE(upgrade.captured(1).toInt(), shown);
            QVERIFY(upgrade.captured(2).toInt() > shown);
        }
    }

    // the list, the buttons and the cards of Extra Skills count the weapon of the search alike
    void extra_defence_counts_the_weapon() {
        const auto conditions_with = [](const std::string& weapon) {
            const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Medium)"}}, {{"Sharpening", 1, true, {{"Sharpness +1"}, {"Sharpening Skl Inc"}}, {}}});
            return user_data::search_conditions(tree, true, true, 1, weapon, data_structures::exclusions(), 1000, 100);
        };
        // the slots of the search are the same, only the defence of the weapon differs
        const user_data::search_conditions conditions = conditions_with("Severed Roar");
        user_data::extra_progress progress;
        const user_data::extra_result found = user_data::find_combinations(conditions, *reference()->game, {{"Guts"}}, progress);
        QCOMPARE(found.get_found().size(), size_t{1});
        const int pieces = found.get_found().front().get_best_defence();
        // with the base of the hunter
        const int armor = pieces + 1;
        exclusion_list exclusions;
        extra_skills_page page;
        page.resize(1000, 700);
        page.show();
        page.show_running("Attack Up (Medium), Sharpening");
        page.set_cards(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr));
        page.set_branch_names(found.get_branch_names());
        page.set_base_defence(pieces + 10);
        page.show_found(found.get_found());
        QTreeWidgetItem* row = child<QTreeWidget>(page, "extra_list")->topLevelItem(0);
        QCOMPARE(row->text(1), u"%1 (−10)"_s.arg(armor + 50));
        row->setExpanded(true);
        const QWidget* panel = child<QTreeWidget>(page, "extra_list")->itemWidget(row->child(0), 0);
        QTRY_VERIFY_WITH_TIMEOUT(panel->findChild<found_card*>() != nullptr, 300000);
        QCOMPARE(panel->findChild<found_card*>()->findChild<QLabel*>("defence")->text(), QString::number(armor + 50));
        for (const QPushButton* button : panel->findChildren<QPushButton*>("extra_branch")) {
            if (button->isChecked()) {
                QCOMPARE(button->text().section(' ', -1), QString::number(armor + 50));
            }
        }
        const auto* any = panel->findChild<QPushButton*>("extra_any_penalties");
        QVERIFY(!any->isVisibleTo(panel) || any->text() == u"Any %1"_s.arg(armor + 50));
        // the next search without a weapon starts from the armor again
        page.show_running("Attack Up (Medium), Sharpening");
        page.set_cards(card_context(reference()->game, reference()->icons, conditions_with(""), &exclusions, nullptr, nullptr));
        page.show_found(found.get_found());
        QCOMPARE(child<QTreeWidget>(page, "extra_list")->topLevelItem(0)->text(1), QString::number(armor));
    }

    void card_attack_follows_the_mod() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "Raven Heirloom", false, true, &exclusions, &owned);
        open_weapon_section(card);
        const std::set<int> thresholds = reached_ids(*set);
        const auto attack_at = [&](const int stage) {
            return QString::number(in_set("Raven Heirloom", thresholds, data_structures::bowgun_state(stage, {})).get_with_skills().get_attack());
        };
        QCOMPARE(fact(card, "weapon_attack"), attack_at(4));
        auto* target = card.findChild<QComboBox*>("mod_target");
        QVERIFY(target != nullptr);
        target->setCurrentIndex(target->findText("Mod 2"));
        settle();
        QCOMPARE(fact(card, "weapon_attack"), attack_at(1));
        QVERIFY(attack_at(1) != attack_at(4));
    }

    // a window over a card of the sketch set, which reaches no skill of its own choice
    static std::unique_ptr<weapon_dialog> made_dialog(const bool blademaster, const std::vector<std::string>& skills, const std::string& current,
                                                      const user_data::owned_list& owned = user_data::owned_list({}, {}, {}, {}), const bool offer_none = false,
                                                      monster_state* monster = nullptr) {
        const user_data::loaded_game& game = *reference()->game;
        auto dialog = std::make_unique<weapon_dialog>(reference()->game, reference()->icons, user_data::swap_weapons(game.get_weapons(), !blademaster, 0),
                                                      game.get_data().thresholds_of_names(skills), owned, user_data::cost_choices(), monster,
                                                      current.empty() ? std::nullopt : std::optional(game.get_weapons().find(current).value().get_id()), offer_none, nullptr);
        dialog->setAttribute(Qt::WA_DeleteOnClose, false);
        dialog->show();
        return dialog;
    }

    static QAbstractItemModel* rows_of(const weapon_dialog& dialog) {
        return child<QTreeView>(dialog, "weapon_list")->model();
    }

    static int section_of(const weapon_dialog& dialog, const QString& name) {
        const QAbstractItemModel* model = rows_of(dialog);
        for (int section = 0; section < model->columnCount(); section++) {
            if (model->headerData(section, Qt::Horizontal).toString() == name) {
                return section;
            }
        }
        return -1;
    }

    static QString cell(const weapon_dialog& dialog, const QString& weapon, const QString& column, const int role = Qt::DisplayRole) {
        const QModelIndex row = weapon_row(dialog, weapon, Qt::DisplayRole);
        return row.isValid() ? row.siblingAtColumn(section_of(dialog, column)).data(role).toString() : u"no such row"_s;
    }

    static void show_weapon_class(const weapon_dialog& dialog, const QString& name) {
        auto* classes = child<QComboBox>(dialog, "weapon_class");
        QVERIFY2(classes->findText(name) >= 0, qPrintable(name));
        classes->setCurrentIndex(classes->findText(name));
    }

    void weapon_dialog_shows_the_values_of_the_set() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {"Sharpness +1", "Attack Up (Medium)", "Guts"}, "Knockout Dragonsword");
        QCOMPARE(dialog->windowTitle(), QString("Choose Weapon"));
        QCOMPARE(child<QLabel>(*dialog, "weapon_skills")->text(), QString("Skills: Sharpness +1, Attack Up (Medium)"));
        QCOMPARE(child<QComboBox>(*dialog, "weapon_class")->currentText(), QString("Long Sword"));
        const user_data::loaded_game& game = *reference()->game;
        const QAbstractItemModel* model = rows_of(*dialog);
        QVERIFY(model->rowCount() > 100);
        for (int row = 0; row < model->rowCount(); row++) {
            const int id = model->index(row, 0).data(weapon_table_model::ID_ROLE).toInt();
            const user_data::weapon_values values = user_data::weapon_with_skills(game.weapon_stats_of(id), {29, 77}, {}).get_with_skills();
            QCOMPARE(model->index(row, section_of(*dialog, "Attack")).data().toString(), QString::number(values.get_attack()));
            QCOMPARE(model->index(row, section_of(*dialog, "Affinity")).data().toString().replace("−", "-"), QString("%1%").arg(values.get_affinity()));
            QCOMPARE(model->index(row, section_of(*dialog, "Defence")).data().toString(), values.get_defence() == 0 ? QString() : QString("+%1").arg(values.get_defence()));
        }
        QCOMPARE(cell(*dialog, "Knockout Dragonsword", "Attack"), QString("1128"));
        QCOMPARE(cell(*dialog, "Knockout Dragonsword", "Element"), QString("540"));
        QCOMPARE(cell(*dialog, "Knockout Dragonsword", "Element", Qt::AccessibleTextRole), QString("Dragon 540"));
        QCOMPARE(cell(*dialog, "Knockout Dragonsword", "Sharpness", Qt::AccessibleTextRole), QString("Purple"));
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        QCOMPARE(list->currentIndex().siblingAtColumn(0).data().toString(), QString("Knockout Dragonsword"));
        QVERIFY(list->viewport()->rect().intersects(list->visualRect(list->currentIndex().siblingAtColumn(0))));
        QVERIFY(child<QPushButton>(*dialog, "choose_weapon")->isEnabled() && child<QPushButton>(*dialog, "choose_weapon")->isDefault());
        QVERIFY(dialog->findChild<QPushButton*>("no_weapon") == nullptr);
        // a skill no weapon cares about leaves the line out
        QVERIFY(child<QLabel>(*made_dialog(true, {"Guts"}, ""), "weapon_skills")->isHidden());
    }

    // no column is cut, and the window is as wide as they need or as the screen lets it be
    void weapon_dialog_shows_every_column() {
        for (const auto& [weapon, blademaster] : {std::pair<std::string, bool>("Knockout Dragonsword", true), {"Hunter's Bow I", false}, {"Bone Shooter", false}}) {
            const std::unique_ptr<weapon_dialog> dialog = made_dialog(blademaster, {"PelletS/ScattrBow Up", "NormalS/RapidBow Up", "Capacity Up"}, weapon);
            auto* list = child<QTreeView>(*dialog, "weapon_list");
            const auto* classes = child<QComboBox>(*dialog, "weapon_class");
            for (int index = 0; index < classes->count(); index++) {
                child<QComboBox>(*dialog, "weapon_class")->setCurrentIndex(index);
                QCoreApplication::processEvents();
                // the screen of the tests is narrower than the rows of a bow
                QVERIFY(list->horizontalScrollBar()->maximum() == 0 || dialog->width() >= dialog->screen()->availableGeometry().width() * 9 / 10);
                QStyleOptionViewItem option;
                option.initFrom(list);
                for (int row = 0; row < list->model()->rowCount(); row++) {
                    // the name and its icon are measured by Qt
                    for (int section = 1; section < list->model()->columnCount(); section++) {
                        const QModelIndex cell = list->model()->index(row, section);
                        QVERIFY(list->columnWidth(section) >= list->itemDelegate()->sizeHint(option, cell).width());
                    }
                }
            }
        }
    }

    // with every weapon of a kind to choose from; the limit is wide, the time is printed
    void weapon_dialog_opens_quickly() {
        const double before = thread_ms();
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {"Sharpness +1"}, "Knockout Dragonsword");
        QCoreApplication::processEvents();
        const double took = thread_ms() - before;
        qInfo("Choose Weapon opened in %.0f ms", took);
        QVERIFY2(took > 0 && took < 2000, qPrintable(QString::number(took)));
    }

    void weapon_filters_are_equally_high() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Knockout Dragonsword");
        dialog->show();
        const auto* name = child<QLineEdit>(*dialog, "find_weapon");
        for (const char* other : {"weapon_class", "weapon_attributes", "weapon_rank", "monster", "monster_rank"}) {
            const auto* box = child<QComboBox>(*dialog, other);
            QVERIFY2(box->height() == name->height() && box->y() == name->y(), qPrintable(QString("%1 is %2 high, the name %3").arg(other).arg(box->height()).arg(name->height())));
        }
    }

    void first_click_puts_the_best_weapons_on_top() {
        for (const bool blade : {true, false}) {
            const std::unique_ptr<weapon_dialog> dialog = made_dialog(blade, {}, blade ? "Knockout Dragonsword" : "Hunter's Bow I");
            dialog->show();
            if (!blade) {
                show_weapon_class(*dialog, "Light Bowgun");
            }
            QHeaderView* header = child<QTreeView>(*dialog, "weapon_list")->header();
            const auto click = [header](const int section) {
                QTest::mouseClick(header->viewport(), Qt::LeftButton, {}, {header->sectionViewportPosition(section) + header->sectionSize(section) / 2, header->height() / 2});
            };
            for (int section = 0; section < header->count(); section++) {
                // another one was sorted before
                click(section == 0 ? 1 : 0);
                click(section);
                QCOMPARE(header->sortIndicatorSection(), section);
                const Qt::SortOrder first = section == section_of(*dialog, "Weapon") ? Qt::AscendingOrder : Qt::DescendingOrder;
                QCOMPARE(header->sortIndicatorOrder(), first);
                click(section);
                QCOMPARE(header->sortIndicatorOrder(), first == Qt::AscendingOrder ? Qt::DescendingOrder : Qt::AscendingOrder);
            }
        }
    }

    void weapon_dialog_sorts() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {"Sharpness +1"}, "Knockout Dragonsword");
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        const QAbstractItemModel* model = rows_of(*dialog);
        const user_data::loaded_game& game = *reference()->game;
        const auto values_at = [&](const int row) {
            return user_data::weapon_with_skills(game.weapon_stats_of(model->index(row, 0).data(weapon_table_model::ID_ROLE).toInt()), {29}, {});
        };
        QCOMPARE(list->header()->sortIndicatorSection(), section_of(*dialog, "Attack"));
        for (int row = 1; row < model->rowCount(); row++) {
            const int above = values_at(row - 1).get_with_skills().get_attack();
            const int here = values_at(row).get_with_skills().get_attack();
            QVERIFY(above > here || (above == here && model->index(row - 1, 0).data().toString() <= model->index(row, 0).data().toString()));
        }
        list->sortByColumn(section_of(*dialog, "Affinity"), Qt::AscendingOrder);
        for (int row = 1; row < model->rowCount(); row++) {
            QVERIFY(values_at(row - 1).get_with_skills().get_affinity() <= values_at(row).get_with_skills().get_affinity());
        }
        QVERIFY(values_at(0).get_with_skills().get_affinity() < 0);
        list->sortByColumn(section_of(*dialog, "Sharpness"), Qt::DescendingOrder);
        const auto rank = [&](const int row) {
            const user_data::weapon_in_set one = values_at(row);
            return std::pair(one.top_colour(), one.get_with_skills().get_sharpness()->at(static_cast<std::size_t>(one.top_colour())));
        };
        for (int row = 1; row < model->rowCount(); row++) {
            QVERIFY(rank(row - 1) >= rank(row));
        }
        QCOMPARE(rank(0).first, 6);
        // another class keeps the column and the direction, one without the column starts from the attack
        show_weapon_class(*dialog, "Hammer");
        QCOMPARE(list->header()->sortIndicatorSection(), section_of(*dialog, "Sharpness"));
        QVERIFY(rank(0) >= rank(1) && rank(0) >= rank(model->rowCount() - 1));
        const std::unique_ptr<weapon_dialog> gunner = made_dialog(false, {}, "Hunter's Bow I");
        auto* shots = child<QTreeView>(*gunner, "weapon_list");
        shots->sortByColumn(section_of(*gunner, "Shots"), Qt::AscendingOrder);
        show_weapon_class(*gunner, "Light Bowgun");
        QCOMPARE(shots->header()->sortIndicatorSection(), section_of(*gunner, "Attack (Mod 5)"));
        QCOMPARE(shots->header()->sortIndicatorOrder(), Qt::DescendingOrder);
    }

    // the damage comes from another thread
    static void wait_for_damage(const weapon_dialog& dialog) {
        const QAbstractItemModel* model = rows_of(dialog);
        const int section = section_of(dialog, "Simulated DPM");
        // every core can be busy with other tests
        QTRY_VERIFY_WITH_TIMEOUT(model->rowCount() > 0 && model->index(model->rowCount() - 1, section).data().toString() != u"…", 300000);
    }

    static QStringList damage_column(const weapon_dialog& dialog) {
        const QAbstractItemModel* model = rows_of(dialog);
        QStringList out;
        for (int row = 0; row < model->rowCount(); row++) {
            out.append(model->index(row, section_of(dialog, "Simulated DPM")).data().toString());
        }
        return out;
    }

    static QString damage_text(const std::string& weapon, const std::set<int>& thresholds, const std::optional<std::string>& monster = std::nullopt) {
        return QString::number(damage_in_set(weapon, thresholds, monster).get_with_skills().get_per_minute());
    }

    void weapon_dialog_shows_the_damage() {
        const auto tip_of = [](const weapon_dialog& dialog) { return rows_of(dialog)->headerData(section_of(dialog, "Simulated DPM"), Qt::Horizontal, Qt::ToolTipRole).toString(); };
        const std::unique_ptr<weapon_dialog> plain = made_dialog(true, {}, "Teostra del Sol");
        QCOMPARE(cell(*plain, "Teostra del Sol", "Simulated DPM"), QString("…"));
        wait_for_damage(*plain);
        QCOMPARE(cell(*plain, "Teostra del Sol", "Simulated DPM"), damage_text("Teostra del Sol", {}));
        QCOMPARE(tip_of(*plain), QString("Damage per minute, no monster chosen"));
        const std::unique_ptr<weapon_dialog> sharp = made_dialog(true, {"Sharpness +1"}, "Teostra del Sol");
        // sorted before the numbers are known
        const int section = section_of(*sharp, "Simulated DPM");
        child<QTreeView>(*sharp, "weapon_list")->sortByColumn(section, Qt::DescendingOrder);
        wait_for_damage(*sharp);
        QCOMPARE(cell(*sharp, "Teostra del Sol", "Simulated DPM"), damage_text("Teostra del Sol", {29}));
        QVERIFY(cell(*sharp, "Teostra del Sol", "Simulated DPM").toInt() > cell(*plain, "Teostra del Sol", "Simulated DPM").toInt());
        const QAbstractItemModel* model = rows_of(*sharp);
        QCOMPARE(Qt::Alignment(model->headerData(section, Qt::Horizontal, Qt::TextAlignmentRole).toInt()), Qt::AlignRight | Qt::AlignVCenter);
        QCOMPARE(Qt::Alignment(model->index(0, section).data(Qt::TextAlignmentRole).toInt()), Qt::AlignRight | Qt::AlignVCenter);
        for (int row = 1; row < model->rowCount(); row++) {
            QVERIFY(model->index(row - 1, section).data().toInt() >= model->index(row, section).data().toInt());
        }
        QVERIFY(model->index(0, section).data().toInt() > model->index(model->rowCount() - 1, section).data().toInt());

        weapon_table_model table(reference()->game, reference()->icons, {reference()->game->get_weapons().find("Teostra del Sol").value()}, {29},
                                 user_data::owned_list({}, {}, {}, {}), {}, nullptr);
        QSignalSpy shown(&table, &weapon_table_model::damage_shown);
        table.show_class(reference()->game->get_weapons().find("Teostra del Sol").value().get_class());
        const auto pieces = [&table] { return table.pieces_of(table.index(0, table.section_of(weapon_table_model::column::damage).value())); };
        QCOMPARE(pieces().front().get_look(), cell_piece::look::muted);
        QVERIFY(shown.wait());
        QCOMPARE(pieces().size(), std::size_t{1});
        QCOMPARE(pieces().front().get_look(), cell_piece::look::good);

        const std::unique_ptr<weapon_dialog> gunner = made_dialog(false, {}, "Dragonhead Harp III");
        wait_for_damage(*gunner);
        QCOMPARE(cell(*gunner, "Dragonhead Harp III", "Simulated DPM"), damage_text("Dragonhead Harp III", {}));
        show_weapon_class(*gunner, "Light Bowgun");
        // the numbers of the class before never stand in the rows of this one
        QCOMPARE(damage_column(*gunner).removeDuplicates(), damage_column(*gunner).size() - 1);
        wait_for_damage(*gunner);
        // counted once
        show_weapon_class(*gunner, "Bow");
        QCOMPARE(cell(*gunner, "Dragonhead Harp III", "Simulated DPM"), damage_text("Dragonhead Harp III", {}));
    }

    // the last one is not a scroll away
    void every_class_is_in_view() {
        const std::unique_ptr<weapon_dialog> dialog = search_dialog(hunter_kind::blademaster);
        const auto* classes = child<QComboBox>(*dialog, "weapon_class");
        QVERIFY(classes->count() >= 11);
        QVERIFY(classes->maxVisibleItems() >= classes->count());
    }

    void the_list_of_monsters_shows_whole_names() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}));
        auto* monsters = child<QComboBox>(*dialog, "monster");
        contrast_style style(QStyleFactory::create("Fusion"));
        monsters->setStyle(&style);
        // as in a dialog without room
        monsters->setMaximumWidth(monsters->minimumWidth());
        dialog->show();
        monsters->showPopup();
        const QAbstractItemView* view = monsters->view();
        QTRY_VERIFY(view->isVisible());
        for (int index = 0; index < monsters->count(); index++) {
            QVERIFY2(view->viewport()->width() >= view->sizeHintForIndex(monsters->model()->index(index, 0)).width(), qPrintable(monsters->itemText(index)));
        }
        monsters->hidePopup();
    }

    void monster_is_chosen_in_the_dialog() {
        QTemporaryDir directory;
        const std::filesystem::path file = std::filesystem::path(directory.path().toStdString()) / "user.sqlite3";
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        state.set_file(file);
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state);
        wait_for_damage(*dialog);
        auto* monsters = child<QComboBox>(*dialog, "monster");
        QCOMPARE(monsters->accessibleName(), QString("Monster"));
        QCOMPARE(monsters->currentText(), QString("No monster"));
        QCOMPARE(monsters->itemText(0), QString("No monster"));
        QStringList names;
        for (int index = 1; index < monsters->count(); index++) {
            names.append(monsters->itemText(index));
        }
        QCOMPARE(names.size(), static_cast<qsizetype>(reference()->game->get_monsters().size()));
        QStringList sorted = names;
        sorted.sort();
        QCOMPARE(names, sorted);
        QVERIFY(names.contains("Rathian"));
        for (int index = 0; index < monsters->count(); index++) {
            QCOMPARE(monsters->itemIcon(index).isNull(), index == 0);
        }
        // not blank, and the subspecies has the picture of its species
        const auto picture = [&](const QString& name) { return monsters->itemIcon(monsters->findText(name)).pixmap(24).toImage(); };
        QVERIFY(picture("Rathian") != picture("Rathalos"));
        QCOMPARE(picture("Rathian"), picture("Pink Rathian"));

        auto* list = child<QTreeView>(*dialog, "weapon_list");
        const int section = section_of(*dialog, "Simulated DPM");
        list->sortByColumn(section, Qt::AscendingOrder);
        const QStringList before = damage_column(*dialog);
        monsters->setCurrentText("Rathian");
        wait_for_damage(*dialog);
        QVERIFY(damage_column(*dialog) != before);
        QCOMPARE(cell(*dialog, "Teostra del Sol", "Simulated DPM"), damage_text("Teostra del Sol", {}, "Rathian"));
        QCOMPARE(rows_of(*dialog)->headerData(section, Qt::Horizontal, Qt::ToolTipRole).toString(), QString("Damage per minute to G rank Rathian"));
        // the weapon and the order stay, and the weapon stays in sight
        QCOMPARE(list->currentIndex().siblingAtColumn(0).data().toString(), QString("Teostra del Sol"));
        QVERIFY(list->viewport()->rect().intersects(list->visualRect(list->currentIndex().siblingAtColumn(0))));
        QCOMPARE(list->header()->sortIndicatorSection(), section);
        QCOMPARE(list->header()->sortIndicatorOrder(), Qt::AscendingOrder);
        const QStringList now = damage_column(*dialog);
        for (int row = 1; row < now.size(); row++) {
            QVERIFY(now.at(row - 1).toInt() <= now.at(row).toInt());
        }

        // the next run and the next window have it
        monster_state later;
        later.set_monsters(reference()->game->get_monster_list());
        QSignalSpy told(&later, &monster_state::changed);
        later.set_file(file);
        QCOMPARE(told.count(), 1);
        later.set_file(file);
        QCOMPARE(told.count(), 1);
        QCOMPARE(later.get().get_name(), std::optional<std::string>("Rathian"));
        const std::unique_ptr<weapon_dialog> next = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &later);
        QCOMPARE(child<QComboBox>(*next, "monster")->currentText(), QString("Rathian"));
        wait_for_damage(*next);
        QCOMPARE(cell(*next, "Teostra del Sol", "Simulated DPM"), damage_text("Teostra del Sol", {}, "Rathian"));
        child<QComboBox>(*next, "monster")->setCurrentIndex(0);
        later.set_file(file);
        QVERIFY(!later.get().get_name().has_value());
    }

    void rank_is_chosen_in_the_dialog() {
        using user_data::hunt_rank;
        QTemporaryDir directory;
        const std::filesystem::path file = std::filesystem::path(directory.path().toStdString()) / "user.sqlite3";
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        state.set_file(file);
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state);
        auto* monsters = child<QComboBox>(*dialog, "monster");
        auto* ranks = child<QComboBox>(*dialog, "monster_rank");
        QCOMPARE(ranks->accessibleName(), QString("Rank of the monster"));
        const auto texts = [&] {
            QStringList out;
            for (int index = 0; index < ranks->count(); index++) {
                out.append(ranks->itemText(index));
            }
            return out;
        };
        const auto damage = [&](const std::string& monster, const hunt_rank rank) {
            const user_data::loaded_game& game = *reference()->game;
            return QString::number(user_data::damage_with_skills(game.weapon_stats_of(game.get_weapons().find("Teostra del Sol").value().get_id()), {}, {}, game.target_of({monster, rank}), game.get_moves())
                                       .get_with_skills().get_per_minute());
        };
        QVERIFY(!ranks->isEnabled());
        QCOMPARE(ranks->currentText(), QString("G rank"));
        monsters->setCurrentText("Rathian");
        QVERIFY(ranks->isEnabled());
        QCOMPARE(texts(), QStringList({"Low rank", "High rank", "G rank"}));
        QCOMPARE(ranks->currentText(), QString("G rank"));
        wait_for_damage(*dialog);
        const QString hardest = cell(*dialog, "Teostra del Sol", "Simulated DPM");
        QCOMPARE(hardest, damage("Rathian", hunt_rank::g));
        ranks->setCurrentText("Low rank");
        wait_for_damage(*dialog);
        QCOMPARE(cell(*dialog, "Teostra del Sol", "Simulated DPM"), damage("Rathian", hunt_rank::low));
        QVERIFY(cell(*dialog, "Teostra del Sol", "Simulated DPM").toInt() > hardest.toInt());
        QCOMPARE(rows_of(*dialog)->headerData(section_of(*dialog, "Simulated DPM"), Qt::Horizontal, Qt::ToolTipRole).toString(), QString("Damage per minute to Low rank Rathian"));

        // the next run has it, and the choice waits for a monster that is hunted in it
        monster_state later;
        later.set_monsters(reference()->game->get_monster_list());
        later.set_file(file);
        QCOMPARE(later.get(), user_data::hunted_monster("Rathian", hunt_rank::low));
        // the rank stays for another monster
        monsters->setCurrentText("Khezu");
        QCOMPARE(state.get(), user_data::hunted_monster("Khezu", hunt_rank::low));
        QCOMPARE(ranks->currentText(), QString("Low rank"));
        ranks->setCurrentText("G rank");
        monsters->setCurrentText("Lao-Shan Lung");
        QCOMPARE(texts(), QStringList("Low rank"));
        QCOMPARE(ranks->currentText(), QString("Low rank"));
        QCOMPARE(state.get().get_rank(), hunt_rank::g);
        monsters->setCurrentText("Rathian");
        QCOMPARE(ranks->currentText(), QString("G rank"));
        monsters->setCurrentIndex(0);
        QVERIFY(!ranks->isEnabled());
    }

    void weapons_of_a_rank() {
        const user_data::loaded_game& game = *reference()->game;
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol");
        auto* ranks = child<QComboBox>(*dialog, "weapon_rank");
        QCOMPARE(ranks->accessibleName(), QString("Rank of the weapon"));
        const QAbstractItemModel* rows = rows_of(*dialog);
        const int all = rows->rowCount();
        int sum = 0;
        for (const auto& [text, lowest, highest] : {std::tuple("Low rank", 1, 5), std::tuple("High rank", 6, 8), std::tuple("G rank", 9, 10)}) {
            ranks->setCurrentText(text);
            QVERIFY(rows->rowCount() > 0);
            sum += rows->rowCount();
            for (int row = 0; row < rows->rowCount(); row++) {
                const int rarity = game.weapon_rarity_of(rows->index(row, 0).data(weapon_table_model::ID_ROLE).toInt());
                QVERIFY(rarity >= lowest && rarity <= highest);
            }
        }
        QCOMPARE(sum, all);
        ranks->setCurrentText("Any rank");
        QCOMPARE(rows->rowCount(), all);
        // the kinds of hunters are of no rank
        const std::unique_ptr<weapon_dialog> search = search_dialog(hunter_kind::blademaster);
        child<QComboBox>(*search, "weapon_rank")->setCurrentText("Low rank");
        QCOMPARE(rows_of(*search)->index(0, 0).data().toString(), QString("Blademaster"));
    }

    // back to a monster counted before, nothing has to be waited for then
    void known_damage_keeps_the_weapon_in_sight() {
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state);
        auto* monsters = child<QComboBox>(*dialog, "monster");
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        list->sortByColumn(section_of(*dialog, "Simulated DPM"), Qt::DescendingOrder);
        const auto in_sight = [&] { return list->viewport()->rect().intersects(list->visualRect(list->currentIndex().siblingAtColumn(0))); };
        for (const char* name : {"Khezu", "Rathian"}) {
            monsters->setCurrentText(name);
            wait_for_damage(*dialog);
            QVERIFY(in_sight());
        }
        for (const char* name : {"Khezu", "Rathian"}) {
            monsters->setCurrentText(name);
            QVERIFY(in_sight());
        }
    }

    // the monsters as they are after the import, and with the fights of some
    static std::shared_ptr<const user_data::monster_list> monsters_with(const std::vector<std::string>& simulated) {
        QTemporaryDir directory;
        const std::filesystem::path whole = to_path(qEnvironmentVariable("SETSMITH_DB"));
        const std::filesystem::path file = to_path(directory.filePath("game.sqlite3"));
        test_support::copy_without_fights(whole, file);
        for (const std::string& one : simulated) {
            test_support::finish_fights_of(one, whole, file);
        }
        return std::make_shared<const user_data::monster_list>(user_data::monster_list::load(file));
    }

    void no_damage_for_a_monster_without_fights() {
        monster_state state;
        state.set_monsters(monsters_with({"Khezu"}));
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state);
        const auto* line = child<QLabel>(*dialog, "weapon_fights");
        state.set_fight_line("Simulating fights: Rathian, 18 of 43");
        // nothing is missing without a monster
        wait_for_damage(*dialog);
        QVERIFY(line->isHidden());
        QCOMPARE(cell(*dialog, "Teostra del Sol", "Simulated DPM"), damage_text("Teostra del Sol", {}));
        auto* monsters = child<QComboBox>(*dialog, "monster");
        monsters->setCurrentText("Rathian");
        QVERIFY(!line->isHidden());
        QCOMPARE(line->text(), QString("Simulating fights: Rathian, 18 of 43"));
        const auto is_empty = [&] {
            const QStringList column = damage_column(*dialog);
            return !column.empty() && std::ranges::all_of(column, &QString::isEmpty);
        };
        QVERIFY(is_empty());
        const int section = section_of(*dialog, "Simulated DPM");
        QVERIFY(!rows_of(*dialog)->headerData(section, Qt::Horizontal, Qt::ToolTipRole).isValid());
        QVERIFY(!weapon_row(*dialog, "Teostra del Sol", Qt::DisplayRole).siblingAtColumn(section).data(DAMAGE_ROLE).isValid());
        state.set_fight_line("Simulating fights: Rathian, 19 of 43");
        QCOMPARE(line->text(), QString("Simulating fights: Rathian, 19 of 43"));
        // the ranks are known without the fights
        QVERIFY(child<QComboBox>(*dialog, "monster_rank")->count() > 1);
        // another class of weapons, the rank and the sorting change nothing
        auto* classes = child<QComboBox>(*dialog, "weapon_class");
        classes->setCurrentIndex(classes->currentIndex() == 0 ? 1 : 0);
        child<QComboBox>(*dialog, "monster_rank")->setCurrentIndex(0);
        QVERIFY(is_empty());
        // one that is done is counted meanwhile
        monsters->setCurrentText("Khezu");
        QVERIFY(line->isHidden());
        wait_for_damage(*dialog);
        QVERIFY(!is_empty());
    }

    void the_damage_comes_with_the_fights() {
        monster_state state;
        state.set_monsters(monsters_with({}));
        state.set_fight_line("Simulating fights: Rathian, 42 of 43");
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state);
        wait_for_damage(*dialog);
        child<QComboBox>(*dialog, "monster")->setCurrentText("Rathian");
        QVERIFY(cell(*dialog, "Teostra del Sol", "Simulated DPM").isEmpty());
        QSignalSpy changed(&state, &monster_state::changed);
        state.set_monsters(monsters_with({"Khezu"}));
        QCOMPARE(changed.count(), 0);
        state.set_monsters(monsters_with({"Khezu", "Rathian"}));
        QCOMPARE(changed.count(), 1);
        QVERIFY(child<QLabel>(*dialog, "weapon_fights")->isHidden());
        wait_for_damage(*dialog);
        QCOMPARE(cell(*dialog, "Teostra del Sol", "Simulated DPM"), damage_text("Teostra del Sol", {}, "Rathian"));
    }

    void a_card_waits_for_the_fights() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        owned.get_monster()->set_monsters(monsters_with({}));
        owned.get_monster()->choose("Rathian");
        const std::unique_ptr<set_card> open = sketch_card(*set, &exclusions, &owned);
        const std::unique_ptr<set_card> closed = sketch_card(*set, &exclusions, &owned);
        open->toggle();
        closed->toggle();
        closed->toggle();
        // the rest of the weapon is there
        QVERIFY(open->findChild<QLabel*>("weapon_attack") != nullptr);
        QVERIFY(open->findChild<QLabel*>("weapon_damage") == nullptr);
        owned.get_monster()->set_monsters(monsters_with({"Rathian"}));
        const QString expected = damage_worn(*set, "Knockout Dragonsword", {"Rathian", user_data::hunt_rank::g});
        QTRY_COMPARE_WITH_TIMEOUT(fact(*open, "weapon_damage"), expected, 300000);
        closed->toggle();
        settle();
        QTRY_COMPARE_WITH_TIMEOUT(fact(*closed, "weapon_damage"), expected, 300000);
    }

    void damage_that_failed_is_not_the_old_one() {
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state);
        auto* monsters = child<QComboBox>(*dialog, "monster");
        monsters->setCurrentText("Rathian");
        wait_for_damage(*dialog);
        monsters->setCurrentText("Tigrex");
        auto* worker = dialog->findChild<damage_worker*>();
        QVERIFY(worker != nullptr);
        worker->stop();
        Q_EMIT worker->counted(nullptr);
        QCOMPARE(cell(*dialog, "Teostra del Sol", "Simulated DPM"), QString(u"−"));
    }

    void monster_changed_twice_shows_the_last() {
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Fire and Ice", user_data::owned_list({}, {}, {}, {}), false, &state);
        auto* monsters = child<QComboBox>(*dialog, "monster");
        monsters->setCurrentText("Rathian");
        monsters->setCurrentText("Gravios");
        wait_for_damage(*dialog);
        // what the first one still tells would come by now
        QTest::qWait(300);
        QCOMPARE(cell(*dialog, "Fire and Ice", "Simulated DPM"), damage_text("Fire and Ice", {}, "Gravios"));
        // back to one never finished
        monsters->setCurrentText("Rathian");
        wait_for_damage(*dialog);
        QCOMPARE(cell(*dialog, "Fire and Ice", "Simulated DPM"), damage_text("Fire and Ice", {}, "Rathian"));
        // closed while it counts
        monsters->setCurrentText("Tigrex");
    }

    void unknown_monster_is_none() {
        QTemporaryDir directory;
        const std::filesystem::path file = std::filesystem::path(directory.path().toStdString()) / "user.sqlite3";
        user_data::chosen_monster::open(file).save({"Fatalis of Another Game", user_data::hunt_rank::g});
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        state.set_file(file);
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state);
        QCOMPARE(child<QComboBox>(*dialog, "monster")->currentText(), QString("No monster"));
        wait_for_damage(*dialog);
        QCOMPARE(cell(*dialog, "Teostra del Sol", "Simulated DPM"), damage_text("Teostra del Sol", {}));
        QCOMPARE(rows_of(*dialog)->headerData(section_of(*dialog, "Simulated DPM"), Qt::Horizontal, Qt::ToolTipRole).toString(),
                 QString("Damage per minute, no monster chosen"));
    }

    // of a bow without skills
    static user_data::damage_result shot_at(const std::string& bow, const user_data::hunted_monster& monster) {
        const user_data::loaded_game& game = *reference()->game;
        return user_data::damage_with_skills(game.weapon_stats_of(game.get_weapons().find(bow).value().get_id()), {}, {}, game.target_of(monster), game.get_moves(), monster.uses_close_coating())
            .get_with_skills();
    }

    // a bow that gains from Close Range Coating against the monster
    static std::string close_bow(const std::string& monster) {
        const user_data::loaded_game& game = *reference()->game;
        for (const data_structures::weapon& weapon : game.get_weapons().get_weapons()) {
            if (weapon.get_class() == data_structures::weapon_class::bow && game.weapon_stats_of(weapon.get_id()).get_coatings().has(user_data::coating_kind::close_range) &&
                shot_at(weapon.get_name(), {monster, user_data::hunt_rank::g, true}).get_per_minute() > shot_at(weapon.get_name(), {monster, user_data::hunt_rank::g}).get_per_minute()) {
                return weapon.get_name();
            }
        }
        return {};
    }

    void close_coating_is_asked_for() {
        using user_data::hunt_rank;
        const std::string bow = close_bow("Rathian");
        QVERIFY(!bow.empty());
        QTemporaryDir directory;
        const std::filesystem::path file = std::filesystem::path(directory.path().toStdString()) / "user.sqlite3";
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        state.set_file(file);
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(false, {}, bow, user_data::owned_list({}, {}, {}, {}), false, &state);
        (new window_tips(dialog.get()))->set_game(reference()->game, reference()->icons);
        auto* close = child<QCheckBox>(*dialog, "close_coating");
        QCOMPARE(close->text(), QString("Close Range Coating"));
        // without a monster nothing is near or far
        QVERIFY(close->isVisible() && !close->isEnabled() && !close->isChecked());
        child<QComboBox>(*dialog, "monster")->setCurrentText("Rathian");
        QVERIFY(close->isEnabled() && !close->isChecked());
        wait_for_damage(*dialog);
        const auto tip = [&] {
            return tip_over(*child<QTreeView>(*dialog, "weapon_list"), weapon_row(*dialog, QString::fromStdString(bow), Qt::DisplayRole).siblingAtColumn(section_of(*dialog, "Simulated DPM"))).filter("Close Range Coating | ");
        };
        const QString from_afar = QString::number(shot_at(bow, {"Rathian", hunt_rank::g}).get_per_minute());
        QCOMPARE(cell(*dialog, QString::fromStdString(bow), "Simulated DPM"), from_afar);
        QVERIFY(tip().isEmpty());

        close->click();
        wait_for_damage(*dialog);
        const QString from_close = QString::number(shot_at(bow, {"Rathian", hunt_rank::g, true}).get_per_minute());
        QVERIFY(from_close.toInt() > from_afar.toInt());
        QCOMPARE(cell(*dialog, QString::fromStdString(bow), "Simulated DPM"), from_close);
        QCOMPARE(tip().size(), 1);

        // the rank and the monster do not change it
        child<QComboBox>(*dialog, "monster_rank")->setCurrentText("Low rank");
        child<QComboBox>(*dialog, "monster")->setCurrentText("Tigrex");
        QCOMPARE(state.get(), user_data::hunted_monster("Tigrex", hunt_rank::low, true));
        QVERIFY(close->isChecked());

        // only a bow has coatings
        show_weapon_class(*dialog, "Light Bowgun");
        QVERIFY(!close->isVisible());
        show_weapon_class(*dialog, "Bow");
        QVERIFY(close->isVisible() && close->isChecked());
        QVERIFY(!child<QCheckBox>(*made_dialog(true, {}, "Teostra del Sol", user_data::owned_list({}, {}, {}, {}), false, &state), "close_coating")->isVisible());

        // the next run and the next window have it
        monster_state later;
        later.set_monsters(reference()->game->get_monster_list());
        later.set_file(file);
        QCOMPARE(later.get(), user_data::hunted_monster("Tigrex", hunt_rank::low, true));
        const std::unique_ptr<weapon_dialog> next = made_dialog(false, {}, bow, user_data::owned_list({}, {}, {}, {}), false, &later);
        QVERIFY(child<QCheckBox>(*next, "close_coating")->isChecked());
        child<QCheckBox>(*next, "close_coating")->click();
        QVERIFY(!later.get().uses_close_coating());
    }

    void monster_attacks_can_be_left_out() {
        using user_data::hunt_rank;
        const std::string blade = "Teostra del Sol";
        QTemporaryDir directory;
        const std::filesystem::path file = std::filesystem::path(directory.path().toStdString()) / "user.sqlite3";
        monster_state state;
        state.set_monsters(reference()->game->get_monster_list());
        state.set_file(file);
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, blade, user_data::owned_list({}, {}, {}, {}), false, &state);
        (new window_tips(dialog.get()))->set_game(reference()->game, reference()->icons);
        auto* attacks = child<QCheckBox>(*dialog, "monster_attacks");
        QCOMPARE(attacks->text(), QString("Monster attacks"));
        QCOMPARE(attacks->toolTip(), QString("Includes time spent dodging and blocking"));
        // no monster attacks nobody
        QVERIFY(attacks->isVisible() && !attacks->isEnabled() && attacks->isChecked());
        child<QComboBox>(*dialog, "monster")->setCurrentText("Tigrex");
        QVERIFY(attacks->isEnabled() && attacks->isChecked());
        wait_for_damage(*dialog);
        const auto damage = [&] { return cell(*dialog, QString::fromStdString(blade), "Simulated DPM"); };
        const auto tip = [&] {
            return tip_over(*child<QTreeView>(*dialog, "weapon_list"), weapon_row(*dialog, QString::fromStdString(blade), Qt::DisplayRole).siblingAtColumn(section_of(*dialog, "Simulated DPM"))).filter("Dodging or blocking ");
        };
        const auto expected = [&](const user_data::hunted_monster& monster) { return QString::number(shot_at(blade, monster).get_per_minute()); };
        const QString attacked = damage();
        QCOMPARE(attacked, expected({"Tigrex", hunt_rank::g}));
        QCOMPARE(tip().size(), 1);

        attacks->click();
        wait_for_damage(*dialog);
        QCOMPARE(damage(), expected({"Tigrex", hunt_rank::g, false, false}));
        QVERIFY(damage().toInt() > attacked.toInt());
        QVERIFY(tip().isEmpty());

        // the rank, the monster and the other choice leave it alone, and it leaves them
        child<QComboBox>(*dialog, "monster_rank")->setCurrentText("Low rank");
        child<QComboBox>(*dialog, "monster")->setCurrentText("Rathian");
        state.choose_close_coating(true);
        QCOMPARE(state.get(), user_data::hunted_monster("Rathian", hunt_rank::low, true, false));
        QVERIFY(!attacks->isChecked());
        child<QComboBox>(*dialog, "monster")->setCurrentText("No monster");
        QVERIFY(!attacks->isEnabled() && !attacks->isChecked());
        wait_for_damage(*dialog);
        QCOMPARE(damage(), damage_text(blade, {}));

        // the next run and the next window have it
        monster_state later;
        later.set_monsters(reference()->game->get_monster_list());
        later.set_file(file);
        QVERIFY(!later.get().has_attacks());
        later.choose("Rathian");
        const std::unique_ptr<weapon_dialog> next = made_dialog(false, {}, "Dragonhead Harp III", user_data::owned_list({}, {}, {}, {}), false, &later);
        QVERIFY(!child<QCheckBox>(*next, "monster_attacks")->isChecked());
        child<QCheckBox>(*next, "monster_attacks")->click();
        QCOMPARE(later.get(), user_data::hunted_monster("Rathian", hunt_rank::low, true));
    }

    void card_follows_the_monster_attacks() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::string blade = "Teostra del Sol";
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, blade, true, true, &exclusions, &owned);
        open_weapon_section(card);
        const auto expected = [&](const bool attacks) { return damage_worn(*set, blade, {"Tigrex", user_data::hunt_rank::g, false, attacks}); };
        QVERIFY(expected(true) != expected(false));
        owned.get_monster()->set_monsters(reference()->game->get_monster_list());
        owned.get_monster()->choose("Tigrex");
        QTRY_COMPARE_WITH_TIMEOUT(fact(card, "weapon_damage"), expected(true), 300000);
        owned.get_monster()->choose_attacks(false);
        QTRY_COMPARE_WITH_TIMEOUT(fact(card, "weapon_damage"), expected(false), 300000);
    }

    void card_follows_the_close_coating() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::string bow = close_bow("Rathian");
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, bow, false, true, &exclusions, &owned);
        open_weapon_section(card);
        const auto expected = [&](const bool close) { return damage_worn(*set, bow, {"Rathian", user_data::hunt_rank::g, close}); };
        owned.get_monster()->set_monsters(reference()->game->get_monster_list());
        owned.get_monster()->choose("Rathian");
        QTRY_COMPARE_WITH_TIMEOUT(fact(card, "weapon_damage"), expected(false), 300000);
        owned.get_monster()->choose_close_coating(true);
        QVERIFY(expected(true) != expected(false));
        QTRY_COMPARE_WITH_TIMEOUT(fact(card, "weapon_damage"), expected(true), 300000);
        const std::optional<shown_damage> shown = damage_shown_by(card.findChild<QLabel*>("weapon_damage")->parentWidget());
        QVERIFY(shown && std::ranges::contains(shown->get_parts(), std::string("Close Range Coating"), &user_data::damage_part::get_name));
        QCOMPARE(shown->get_weapon(), std::optional(reference()->game->get_weapons().find(bow)->get_id()));
    }

    static void show_against(weapon_table_model& table, const user_data::hunted_monster& monster) {
        table.show_monster(monster, reference()->game->target_of(monster));
    }

    // the coating changes no blade, its numbers are not counted again
    void close_coating_leaves_blades_alone() {
        const std::string name = "Teostra del Sol";
        const data_structures::weapon weapon = reference()->game->get_weapons().find(name).value();
        weapon_table_model table(reference()->game, reference()->icons, {weapon}, {}, user_data::owned_list({}, {}, {}, {}), {}, nullptr);
        QSignalSpy shown(&table, &weapon_table_model::damage_shown);
        table.show_class(weapon.get_class());
        show_against(table, {"Rathian", user_data::hunt_rank::g});
        QVERIFY(shown.wait(60000));
        const auto cell_text = [&table] { return table.index(0, table.section_of(weapon_table_model::column::damage).value()).data().toString(); };
        const QString before = cell_text();
        show_against(table, {"Rathian", user_data::hunt_rank::g, true});
        QCOMPARE(cell_text(), before);
    }

    // nobody attacks without a monster, so its numbers are not counted again
    void attacks_change_nothing_without_a_monster() {
        const data_structures::weapon weapon = reference()->game->get_weapons().find("Teostra del Sol").value();
        weapon_table_model table(reference()->game, reference()->icons, {weapon}, {}, user_data::owned_list({}, {}, {}, {}), {}, nullptr);
        QSignalSpy shown(&table, &weapon_table_model::damage_shown);
        table.show_class(weapon.get_class());
        QVERIFY(shown.wait(60000));
        shown.clear();
        // at once, not after a wait
        show_against(table, {std::nullopt, user_data::hunt_rank::g, false, false});
        QCOMPARE(shown.size(), 1);
    }

    // a closed card catches up when it opens
    void cards_follow_the_monster() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> open = sketch_card(*set, &exclusions, &owned);
        const std::unique_ptr<set_card> closed = sketch_card(*set, &exclusions, &owned);
        open->toggle();
        closed->toggle();
        closed->toggle();
        const std::set<int> thresholds = reached_ids(*set);
        QTRY_COMPARE_WITH_TIMEOUT(fact(*open, "weapon_damage"), damage_text("Knockout Dragonsword", thresholds), 300000);
        owned.get_monster()->set_monsters(reference()->game->get_monster_list());
        owned.get_monster()->choose("Fatalis");
        const auto worn = [&](const std::string& monster) { return damage_worn(*set, "Knockout Dragonsword", {monster, user_data::hunt_rank::g}); };
        QVERIFY(worn("Fatalis") != damage_text("Knockout Dragonsword", thresholds));
        // the window does not wait for it
        QCOMPARE(fact(*open, "weapon_damage"), QString("…"));
        QTRY_COMPARE_WITH_TIMEOUT(fact(*open, "weapon_damage"), worn("Fatalis"), 300000);
        closed->toggle();
        settle();
        QTRY_COMPARE_WITH_TIMEOUT(fact(*closed, "weapon_damage"), worn("Fatalis"), 300000);
        // the window over the card has the same choice
        open_weapon_section(*open);
        weapon_dialog* dialog = open_weapon_dialog(*open);
        QVERIFY(dialog != nullptr);
        QCOMPARE(child<QComboBox>(*dialog, "monster")->currentText(), QString("Fatalis"));
        child<QComboBox>(*dialog, "monster")->setCurrentText("Diablos");
        // the health it takes costs time, in the card and in the window
        QVERIFY(worn("Diablos").toInt() < damage_text("Knockout Dragonsword", thresholds, "Diablos").toInt());
        QTRY_COMPARE_WITH_TIMEOUT(fact(*open, "weapon_damage"), worn("Diablos"), 300000);
        wait_for_damage(*dialog);
        QCOMPARE(cell(*dialog, "Knockout Dragonsword", "Simulated DPM"), worn("Diablos"));
        child<QComboBox>(*dialog, "monster_rank")->setCurrentText("Low rank");
        QTRY_VERIFY_WITH_TIMEOUT(fact(*open, "weapon_damage")->toInt() > worn("Diablos").toInt(), 300000);
        dialog->close();
    }

    // each row is as high as the next, so none is cut at the edge, where Qt scrolls it into sight under the mouse
    void monsters_scroll_only_when_asked() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {"Sharpness +1"}, "Knockout Dragonsword");
        auto* monsters = child<QComboBox>(*dialog, "monster");
        contrast_style style(QStyleFactory::create("Fusion"));
        monsters->setStyle(&style);
        dialog->show();
        monsters->showPopup();
        const QAbstractItemView* list = monsters->view();
        QTRY_VERIFY(list->isVisible());
        QWidget* port = list->viewport();
        for (const int start : {0, 1, 20}) {
            list->verticalScrollBar()->setValue(start);
            for (const int y : {port->height() - 2, port->height() - 3, 1, 2}) {
                QMouseEvent move(QEvent::MouseMove, QPointF(20, y), port->mapToGlobal(QPointF(20, y)), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(port, &move);
                QCOMPARE(list->verticalScrollBar()->value(), start);
            }
        }
        monsters->hidePopup();
    }

    void element_has_no_tooltip() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Teostra del Sol");
        QVERIFY(!cell(*dialog, "Teostra del Sol", "Element").isEmpty());
        QCOMPARE(cell(*dialog, "Teostra del Sol", "Element", Qt::ToolTipRole), QString());
        QVERIFY(!cell(*dialog, "Teostra del Sol", "Element", Qt::AccessibleTextRole).isEmpty());
    }

    // every blade, with the skill and without it
    void affinity_tells_of_the_sharpness() {
        const user_data::loaded_game& game = *reference()->game;
        const std::unique_ptr<weapon_dialog> plain = made_dialog(true, {"Reckless Abandon+1"}, "");
        const std::unique_ptr<weapon_dialog> sharp = made_dialog(true, {"Sharpness +1", "Reckless Abandon+1"}, "");
        std::set<QString> said;
        const auto* classes = child<QComboBox>(*sharp, "weapon_class");
        for (int kind = 0; kind < classes->count(); kind++) {
            for (const weapon_dialog* dialog : {plain.get(), sharp.get()}) {
                child<QComboBox>(*dialog, "weapon_class")->setCurrentIndex(kind);
                const QAbstractItemModel* model = rows_of(*dialog);
                for (int row = 0; row < model->rowCount(); row++) {
                    const QModelIndex index = model->index(row, section_of(*dialog, "Affinity"));
                    const int more = user_data::weapon_with_skills(game.weapon_stats_of(index.data(weapon_table_model::ID_ROLE).toInt()), {29, 32}, {}).affinity_from_sharpness();
                    const QString expected = dialog == plain.get() || more == 0 ? QString() : QString("+%1% from Sharpness +1").arg(more);
                    QCOMPARE(index.data(Qt::ToolTipRole).toString(), expected);
                    said.insert(expected);
                }
            }
        }
        QVERIFY(said.contains(QString()) && said.contains("+5% from Sharpness +1"));
    }

    void damage_cell_explains_itself() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {"Sharpness +1"}, "Teostra del Sol");
        (new window_tips(dialog.get()))->set_game(reference()->game, reference()->icons);
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        const QModelIndex row = weapon_row(*dialog, "Teostra del Sol", Qt::DisplayRole).siblingAtColumn(section_of(*dialog, "Simulated DPM"));
        QVERIFY(!row.data(DAMAGE_ROLE).isValid());
        wait_for_damage(*dialog);
        const QStringList lines = tip_over(*list, row);
        QCOMPARE(lines.mid(0, 3), QStringList({"Teostra del Sol", "Simulated DPM " + damage_text("Teostra del Sol", {29}), "5 min of attacks, no monster chosen"}));
        QVERIFY(lines.size() > 3);
    }

    static int horn_id(const std::string& name) {
        return reference()->game->get_weapons().find(name).value().get_id();
    }

    void horn_shows_its_songs() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Bone Horn");
        (new window_tips(dialog.get()))->set_game(reference()->game, reference()->icons);
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        const auto names = [&dialog] {
            QStringList out;
            for (int section = 0; section < rows_of(*dialog)->columnCount(); section++) {
                out.append(rows_of(*dialog)->headerData(section, Qt::Horizontal).toString());
            }
            return out.join(' ');
        };
        QCOMPARE(names(), QString("Weapon Slots Attack Simulated DPM Notes Element Affinity Defence Sharpness"));
        const QModelIndex row = weapon_row(*dialog, "Bone Horn", Qt::DisplayRole).siblingAtColumn(section_of(*dialog, "Notes"));
        const QStringList lines = tip_over(*list, row);
        QCOMPARE(lines.first(2), QStringList({"Bone Horn", "Songs"}));
        QCOMPARE(lines.size(), 2 + static_cast<int>(songs_of(*reference()->game, horn_id("Bone Horn"))->get_songs().size()));
        QVERIFY(lines.size() > 3 && lines.at(2).startsWith("Movement Speed Up | #"));
        QVERIFY(shown_tip()->can_pin());

        // the same on a card
        QWidget holder;
        weapon_facts facts(reference()->icons, new QGridLayout(&holder), 1, &holder);
        const user_data::weapon_in_set in = in_set("Bone Horn", {});
        const user_data::weapon_damage damage = damage_in_set("Bone Horn", {});
        facts.show(horn_id("Bone Horn"), in, &damage, user_data::target::none(), std::nullopt, songs_of(*reference()->game, horn_id("Bone Horn")));
        const auto* notes = holder.findChild<notes_label*>("weapon_notes");
        QVERIFY(notes != nullptr);
        const std::optional<shown_songs> on_card = songs_shown_by(notes->parentWidget());
        QVERIFY(on_card.has_value());
        const song_tip same(*on_card, reference()->game.get(), game_icons::none(), nullptr);
        QCOMPARE(same.text_lines(), lines);
        QVERIFY(same.findChild<QWidget*>("tip_weapon_icon") != nullptr);

        for (const char* other : {"Hammer", "Great Sword"}) {
            show_weapon_class(*dialog, other);
            QVERIFY(!names().contains("Notes"));
        }
        QVERIFY(!songs_of(*reference()->game, horn_id("Bone Blade")).has_value());
        show_facts(facts, "Bone Blade", {});
        QVERIFY(holder.findChild<notes_label*>("weapon_notes") == nullptr);
    }

    void open_card_shows_the_notes() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(*sketch_set(), &exclusions, &owned);
        card->toggle();
        QVERIFY(card->findChild<notes_label*>("weapon_notes") == nullptr);
        open_weapon_section(*card);
        weapon_dialog* dialog = open_weapon_dialog(*card);
        show_weapon_class(*dialog, "Hunting Horn");
        const QModelIndex row = weapon_row(*dialog, "Bone Horn", Qt::DisplayRole);
        child<QTreeView>(*dialog, "weapon_list")->setCurrentIndex(row);
        child<QPushButton>(*dialog, "choose_weapon")->click();
        settle();
        QVERIFY(card->findChild<notes_label*>("weapon_notes") != nullptr);
    }

    static std::unique_ptr<weapon_dialog> search_dialog(const weapon_pick& current, const user_data::owned_list& owned = user_data::owned_list({}, {}, {}, {})) {
        std::unique_ptr<weapon_dialog> dialog(
            weapon_dialog::for_search(reference()->game, reference()->icons, user_data::choices_of(*reference()->game).get_weapons(), owned, nullptr, current, nullptr));
        dialog->setAttribute(Qt::WA_DeleteOnClose, false);
        dialog->show();
        return dialog;
    }

    void hunter_kinds_stay_on_top() {
        const std::unique_ptr<weapon_dialog> dialog = search_dialog(hunter_kind::blademaster, user_data::owned_list({}, {}, {}, {{false, "Bone Blade", std::nullopt}}));
        const QAbstractItemModel* model = rows_of(*dialog);
        const auto on_top = [model] {
            return model->rowCount() >= 2 && model->index(0, 0).data().toString() == "Blademaster" && model->index(1, 0).data().toString() == "Gunner";
        };
        auto* classes = child<QComboBox>(*dialog, "weapon_class");
        QCOMPARE(classes->count(), 11);
        for (int kind = 0; kind < classes->count(); kind++) {
            classes->setCurrentIndex(kind);
            QVERIFY(model->rowCount() > 2);
            for (int column = 0; column < model->columnCount(); column++) {
                for (const Qt::SortOrder order : {Qt::AscendingOrder, Qt::DescendingOrder}) {
                    child<QTreeView>(*dialog, "weapon_list")->sortByColumn(column, order);
                    QVERIFY2(on_top(), qPrintable(QString("class %1, column %2").arg(kind).arg(column)));
                }
                QVERIFY(column == 0 || model->index(0, column).data().toString().isEmpty());
                QVERIFY(!model->index(1, column).data(Qt::ToolTipRole).isValid() && !model->index(1, column).data(DAMAGE_ROLE).isValid());
            }
        }
        // drawn without a weapon behind them
        QVERIFY(!dialog->grab().isNull());
        classes->setCurrentIndex(0);
        child<QCheckBox>(*dialog, "owned_only")->setChecked(true);
        QVERIFY(on_top());
        child<QLineEdit>(*dialog, "find_weapon")->setText("zzz");
        QVERIFY(on_top() && model->rowCount() == 2);
        // the window of a card has none
        const std::unique_ptr<weapon_dialog> card = made_dialog(true, {}, "Bone Blade");
        QVERIFY(!weapon_row(*card, "Blademaster", Qt::DisplayRole).isValid() && !weapon_row(*card, "Gunner", Qt::DisplayRole).isValid());
    }

    void hunter_kind_is_picked() {
        const auto heard_from = [](const std::function<void(weapon_dialog&)>& act, const weapon_pick& current) {
            const std::unique_ptr<weapon_dialog> dialog = search_dialog(current);
            std::vector<weapon_pick> heard;
            connect(dialog.get(), &weapon_dialog::chosen_for_search, dialog.get(), [&heard](const weapon_pick& pick) { heard.push_back(pick); });
            act(*dialog);
            return heard;
        };
        const auto choose = [](weapon_dialog& dialog) { child<QPushButton>(dialog, "choose_weapon")->click(); };
        const int blade = reference()->game->get_weapons().find("Bone Blade")->get_id();
        // the one chosen now is selected
        for (const weapon_pick& current : {weapon_pick(hunter_kind::blademaster), weapon_pick(hunter_kind::gunner), weapon_pick(blade)}) {
            QVERIFY(heard_from(choose, current) == std::vector<weapon_pick>{current});
        }
        QVERIFY(heard_from([](weapon_dialog& dialog) { Q_EMIT child<QTreeView>(dialog, "weapon_list")->doubleClicked(rows_of(dialog)->index(1, 0)); }, blade)
                == std::vector<weapon_pick>{hunter_kind::gunner});
        QVERIFY(heard_from([](weapon_dialog& dialog) { dialog.reject(); }, blade).empty());
        // a gunner starts among the weapons of one, and there is always a weapon
        QCOMPARE(child<QComboBox>(*search_dialog(hunter_kind::gunner), "weapon_class")->currentText(), QString("Heavy Bowgun"));
        QVERIFY(search_dialog(blade)->findChild<QPushButton*>("no_weapon") == nullptr);
    }

    // Enter takes the weapon that is typed, not the kind that stays on top
    void typed_name_is_picked() {
        const std::unique_ptr<weapon_dialog> dialog = search_dialog(hunter_kind::blademaster);
        std::vector<weapon_pick> heard;
        connect(dialog.get(), &weapon_dialog::chosen_for_search, dialog.get(), [&heard](const weapon_pick& pick) { heard.push_back(pick); });
        const auto* choose = child<QPushButton>(*dialog, "choose_weapon");
        const auto selected = [&dialog] { return child<QTreeView>(*dialog, "weapon_list")->currentIndex().siblingAtColumn(0).data().toString(); };
        auto* name = child<QLineEdit>(*dialog, "find_weapon");
        name->setText("zzz");
        QVERIFY(!choose->isEnabled());
        name->clear();
        QCOMPARE(selected(), QString("Blademaster"));
        QVERIFY(choose->isEnabled());
        name->setText("Executioner G");
        QCOMPARE(selected(), QString("Executioner G"));
        QTest::keyClick(name, Qt::Key_Return);
        QVERIFY(heard == std::vector<weapon_pick>{reference()->game->get_weapons().find("Executioner G")->get_id()});
    }

    void ampersand_stays_in_the_weapon_name() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(user_data::choices_of(*reference()->game));
        QVERIFY(form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "Ultimus Heaven&Earth", data_structures::exclusions(), 1000, 100)).empty());
        const auto* button = child<QPushButton>(form, "weapon_button");
        QCOMPARE(button->text(), QString("Ultimus Heaven&&Earth"));
        QVERIFY(button->shortcut().isEmpty());
    }

    void form_opens_the_weapon_window() {
        exclusion_list exclusions;
        owned_state owned;
        search_form form(&exclusions);
        form.set_choices(user_data::choices_of(*reference()->game));
        form.set_game(reference()->game, reference()->icons, &owned);
        form.show();
        auto* button = child<QPushButton>(form, "weapon_button");
        const auto* slots = child<QSpinBox>(form, "weapon_slots");
        QVERIFY(button->isEnabled() && !button->icon().isNull());
        const QSignalSpy changed(&form, &search_form::changed);
        const auto pick = [&](const QString& name) {
            button->click();
            auto* dialog = form.findChild<weapon_dialog*>();
            QVERIFY(dialog != nullptr && dialog->isVisible());
            if (name.isEmpty()) {
                dialog->reject();
            }
            else {
                auto* classes = child<QComboBox>(*dialog, "weapon_class");
                for (int kind = 0; !weapon_row(*dialog, name, Qt::DisplayRole).isValid() && kind < classes->count(); kind++) {
                    classes->setCurrentIndex(kind);
                }
                const QModelIndex row = weapon_row(*dialog, name, Qt::DisplayRole);
                QVERIFY(row.isValid());
                Q_EMIT child<QTreeView>(*dialog, "weapon_list")->doubleClicked(row);
            }
            settle();
            QVERIFY(form.findChild<weapon_dialog*>() == nullptr);
        };
        const data_structures::weapon blade = *reference()->game->get_weapons().find("Executioner G");
        // its slots go into the form with it
        QVERIFY(blade.get_decoration_slots() > 0 && slots->value() == 0);
        pick("Executioner G");
        QCOMPARE(changed.size(), 1);
        QCOMPARE(button->text(), QString("Executioner G"));
        QVERIFY(!slots->isEnabled());
        QCOMPARE(slots->value(), blade.get_decoration_slots());
        QCOMPARE(form.conditions().get_weapon_name(), std::string("Executioner G"));
        pick("");
        pick("Executioner G");
        QCOMPARE(changed.size(), 1);
        pick("Gunner");
        QCOMPARE(changed.size(), 2);
        QVERIFY(slots->isEnabled() && !form.conditions().is_blademaster() && form.conditions().get_weapon_name().empty());
        form.set_game(nullptr, game_icons::none(), &owned);
        QVERIFY(!button->isEnabled() && button->icon().isNull());
    }

    void weapon_dialog_filters() {
        const user_data::owned_list owned({}, {}, {}, {user_data::owned_weapon(false, "Knockout Dragonsword", std::nullopt)});
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Knockout Dragonsword", owned);
        auto* name = child<QLineEdit>(*dialog, "find_weapon");
        auto* choose = child<QPushButton>(*dialog, "choose_weapon");
        const QAbstractItemModel* model = rows_of(*dialog);
        const int all = model->rowCount();
        name->setText("dragonSWORD");
        QVERIFY(model->rowCount() > 0 && model->rowCount() < all);
        for (int row = 0; row < model->rowCount(); row++) {
            QVERIFY(model->index(row, 0).data().toString().contains("Dragonsword"));
        }
        QVERIFY(choose->isEnabled());
        // what the filter hides cannot be chosen
        name->setText("Ukanlos");
        QVERIFY(model->rowCount() > 0);
        QVERIFY(!choose->isEnabled());
        name->clear();
        QCOMPARE(model->rowCount(), all);
        auto* only_owned = child<QCheckBox>(*dialog, "owned_only");
        QVERIFY(only_owned->isEnabled());
        only_owned->setChecked(true);
        QCOMPARE(model->rowCount(), 1);
        QCOMPARE(model->index(0, 0).data().toString(), QString("Knockout Dragonsword"));
        only_owned->setChecked(false);
        auto* attributes = child<QComboBox>(*dialog, "weapon_attributes");
        // any and seven, no Long Sword has sleep
        QCOMPARE(attributes->count(), 8);
        attributes->setCurrentIndex(attributes->findText("Poison"));
        // the filter stays for the next class, both attributes of a weapon count
        show_weapon_class(*dialog, "Dual Blades");
        QVERIFY(weapon_row(*dialog, "Melting Wail+", Qt::DisplayRole).isValid());
        QCOMPARE(cell(*dialog, "Melting Wail+", "Element"), QString("180 180"));
        QVERIFY(!weapon_row(*dialog, "Twin Nails", Qt::DisplayRole).isValid());
        QVERIFY(!choose->isEnabled());
        QVERIFY(!child<QCheckBox>(*made_dialog(true, {}, ""), "owned_only")->isEnabled());
    }

    static QString chosen_name(const weapon_dialog& dialog) {
        const QModelIndexList rows = child<QTreeView>(dialog, "weapon_list")->selectionModel()->selectedRows();
        return rows.isEmpty() ? QString() : rows.front().data().toString();
    }

    // a filter chooses no weapon by itself, and brings the chosen one back into view
    void weapon_dialog_filter_keeps_the_choice() {
        const user_data::owned_list owned({}, {}, {}, {user_data::owned_weapon(false, "Iron Katana", std::nullopt)});
        const auto fresh = [&owned] { return made_dialog(true, {}, "Knockout Dragonsword", owned); };
        const auto nothing_chosen = [](const weapon_dialog& dialog) {
            return chosen_name(dialog).isEmpty() && !child<QTreeView>(dialog, "weapon_list")->currentIndex().isValid() && !child<QPushButton>(dialog, "choose_weapon")->isEnabled();
        };
        const auto chosen_in_view = [](const weapon_dialog& dialog, const QString& name) {
            const auto* list = child<QTreeView>(dialog, "weapon_list");
            const QModelIndex row = weapon_row(dialog, name, Qt::DisplayRole);
            return chosen_name(dialog) == name && list->viewport()->rect().contains(list->visualRect(row).center()) && child<QPushButton>(dialog, "choose_weapon")->isEnabled();
        };
        std::unique_ptr<weapon_dialog> dialog = fresh();
        auto* name = child<QLineEdit>(*dialog, "find_weapon");
        name->setText("Ukanlos");
        QVERIFY(rows_of(*dialog)->rowCount() > 0);
        QVERIFY(nothing_chosen(*dialog));
        name->setText("e");
        QVERIFY(nothing_chosen(*dialog));
        name->setText("o");
        QVERIFY(chosen_in_view(*dialog, "Knockout Dragonsword"));
        // it stays chosen, the rows that come back above it push it down
        name->setText("Knockout Dragonsword");
        QCOMPARE(rows_of(*dialog)->rowCount(), 1);
        name->clear();
        QVERIFY(chosen_in_view(*dialog, "Knockout Dragonsword"));

        dialog = fresh();
        auto* attributes = child<QComboBox>(*dialog, "weapon_attributes");
        attributes->setCurrentIndex(attributes->findText("Fire"));
        QVERIFY(nothing_chosen(*dialog));
        attributes->setCurrentIndex(0);
        QVERIFY(chosen_in_view(*dialog, "Knockout Dragonsword"));

        dialog = fresh();
        auto* only_owned = child<QCheckBox>(*dialog, "owned_only");
        only_owned->setChecked(true);
        QCOMPARE(rows_of(*dialog)->rowCount(), 1);
        QVERIFY(nothing_chosen(*dialog));
        only_owned->setChecked(false);
        QVERIFY(chosen_in_view(*dialog, "Knockout Dragonsword"));

        // the last choice of the player counts, not the weapon of the card
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        list->setCurrentIndex(weapon_row(*dialog, "Iron Katana", Qt::DisplayRole));
        child<QLineEdit>(*dialog, "find_weapon")->setText("Dragonsword");
        QVERIFY(nothing_chosen(*dialog));
        child<QLineEdit>(*dialog, "find_weapon")->clear();
        QVERIFY(chosen_in_view(*dialog, "Iron Katana"));
        show_weapon_class(*dialog, "Hammer");
        QVERIFY(nothing_chosen(*dialog));
        show_weapon_class(*dialog, "Long Sword");
        QVERIFY(chosen_in_view(*dialog, "Iron Katana"));
    }

    // Ctrl takes the selection away before the double click arrives
    void weapon_dialog_control_never_takes_the_weapon_away() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Knockout Dragonsword");
        std::vector<std::optional<int>> heard;
        connect(dialog.get(), &weapon_dialog::chosen, this, [&heard](const std::optional<int> id) { heard.push_back(id); });
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        const QModelIndex row = weapon_row(*dialog, "Knockout Dragonsword", Qt::DisplayRole);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::ControlModifier, list->visualRect(row).center());
        QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::ControlModifier, list->visualRect(row).center());
        QVERIFY(!dialog->isVisible());
        QCOMPARE(heard, (std::vector<std::optional<int>>{row.data(weapon_table_model::ID_ROLE).toInt()}));
        dialog->show();
        list->selectionModel()->clear();
        Q_EMIT child<QDialogButtonBox>(*dialog, "weapon_buttons")->accepted();
        QCOMPARE(heard.size(), std::size_t{1});
    }

    // the filter offers what the weapons of the class have
    void weapon_dialog_offers_the_attributes_of_the_class() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(false, {}, "Hunter's Bow I");
        const auto* attributes = child<QComboBox>(*dialog, "weapon_attributes");
        QStringList offered;
        for (int index = 0; index < attributes->count(); index++) {
            offered.append(attributes->itemText(index));
        }
        QCOMPARE(offered.join(", "), QString("Any element, Fire, Water, Thunder, Ice, Dragon"));
        // no Long Sword of the game has sleep, so the filter goes back to any
        const std::unique_ptr<weapon_dialog> blades = made_dialog(true, {}, "Iron Gunlance");
        const auto* kinds = child<QComboBox>(*blades, "weapon_attributes");
        child<QComboBox>(*blades, "weapon_attributes")->setCurrentIndex(kinds->findText("Sleep"));
        show_weapon_class(*blades, "Hammer");
        QCOMPARE(kinds->currentText(), QString("Sleep"));
        const int with_sleep = rows_of(*blades)->rowCount();
        show_weapon_class(*blades, "Long Sword");
        QCOMPARE(kinds->findText("Sleep"), -1);
        QCOMPARE(kinds->currentText(), QString("Any element"));
        QVERIFY(rows_of(*blades)->rowCount() > 100 && with_sleep < 100);
    }

    // bowguns are counted with their attachments, which the game does not show on a new one
    void bowgun_attack_names_its_mod() {
        const int id = reference()->game->get_weapons().find("Bone Shooter").value().get_id();
        const user_data::cost_choices choices = user_data::cost_choices().with_bowgun_target(id, data_structures::bowgun_state(1, {}));
        weapon_table_model model(reference()->game, reference()->icons, user_data::swap_weapons(reference()->game->get_weapons(), true, 0), {},
                                 user_data::owned_list({}, {}, {}, {}), choices, nullptr);
        model.show_class(data_structures::weapon_class::heavy_bowgun);
        const int attack = model.section_of(weapon_table_model::column::attack).value();
        QCOMPARE(model.headerData(attack, Qt::Horizontal, Qt::DisplayRole).toString(), QString("Attack (Mod 5)"));
        const int target = model.row_of(id).value();
        QVERIFY(model.index(target, attack).data().toString().startsWith("(Mod 2) "));
        QVERIFY(!model.index(target == 0 ? 1 : 0, attack).data().toString().contains("Mod"));
        model.show_class(data_structures::weapon_class::bow);
        QCOMPARE(model.headerData(attack, Qt::Horizontal, Qt::DisplayRole).toString(), QString("Attack"));

        exclusion_list exclusions;
        owned_state owned;
        found_card gun(*sketch_set(), reference()->game, reference()->icons, std::vector<std::string>{}, "Raven Heirloom", false, true, &exclusions, &owned);
        open_weapon_section(gun);
        QCOMPARE(fact(gun, "weapon_mod"), QString("(Mod 5)"));
        auto* mod = gun.findChild<QComboBox*>("mod_target");
        mod->setCurrentIndex(mod->findText("Mod 2"));
        settle();
        QCOMPARE(fact(gun, "weapon_mod"), QString("(Mod 2)"));
        const std::unique_ptr<set_card> blade = sketch_card(*sketch_set(), &exclusions, &owned);
        open_weapon_section(*blade);
        QCOMPARE(fact(*blade, "weapon_mod"), std::nullopt);
    }

    // the cards of a running search are made anew, a weapon chosen on one would be lost
    void live_cards_do_not_change_the_weapon() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        results_view view(&exclusions);
        const auto change = [&view] {
            set_card* card = view.findChildren<set_card*>().front();
            card->toggle();
            return child<QPushButton>(*card, "change_weapon");
        };
        view.show_sets(optional_sets(found->sets), {}, {}, found->game, found->icons, found->conditions, true);
        QVERIFY(!change()->isEnabled());
        view.show_sets(optional_sets(found->sets), {}, {}, found->game, found->icons, found->conditions);
        QVERIFY(change()->isEnabled());
    }

    void weapon_changes_after_the_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        const auto* results = child<results_view>(window, "results");
        QTRY_VERIFY_WITH_TIMEOUT(!results->findChildren<found_card*>().empty(), 30000);
        QVERIFY(!child<QPushButton>(window, "stop_button")->isHidden());
        found_card* live = results->findChildren<found_card*>().front();
        live->toggle();
        QVERIFY(!child<QPushButton>(*live, "change_weapon")->isEnabled());
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 30000);
        found_card* final = results->findChildren<found_card*>().front();
        final->toggle();
        QVERIFY(child<QPushButton>(*final, "change_weapon")->isEnabled());
    }

    // the card, the table and the filter show the same icon for an attribute, a status the mark of the game
    void statuses_show_the_marks_of_the_game() {
        using user_data::weapon_attribute;
        const auto image_of = [](const QIcon& icon) { return icon.pixmap(QSize(20, 20), 1.0).toImage(); };
        const QImage fire = image_of(attribute_icon(weapon_attribute::fire, *reference()->icons));
        const QImage poison = image_of(attribute_icon(weapon_attribute::poison, *reference()->icons));
        QVERIFY(poison != image_of(attribute_icon(weapon_attribute::poison, *game_icons::none())));
        exclusion_list exclusions;
        owned_state owned;
        found_card card(*sketch_set(), reference()->game, reference()->icons, std::vector<std::string>{}, "Melting Wail+", true, true, &exclusions, &owned);
        open_weapon_section(card);
        const QList<QLabel*> labels = card.findChildren<QLabel*>("weapon_attribute_icon");
        QCOMPARE(labels.size(), 2);
        QCOMPARE(labels.at(0)->pixmap().toImage(), fire);
        QCOMPARE(labels.at(1)->pixmap().toImage(), poison);
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Melting Wail+");
        auto* attributes = child<QComboBox>(*dialog, "weapon_attributes");
        QCOMPARE(image_of(attributes->itemIcon(attributes->findText("Poison"))), poison);
        weapon_table_model model(reference()->game, reference()->icons, {reference()->game->get_weapons().find("Melting Wail+").value()}, {},
                                 user_data::owned_list({}, {}, {}, {}), {}, nullptr);
        model.show_class(data_structures::weapon_class::dual_blades);
        const std::vector<cell_piece> pieces = model.pieces_of(model.index(0, model.section_of(weapon_table_model::column::attribute).value()));
        QCOMPARE(pieces.size(), std::size_t{2});
        QCOMPARE(image_of(pieces.at(0).get_icon()), fire);
        QCOMPARE(image_of(pieces.at(1).get_icon()), poison);
    }

    void weapon_dialog_columns_fit_the_class() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(false, {"Capacity Up", "NormalS/RapidBow Up", "Reloading Speed +1", "Sharpness +1"}, "Hunter's Bow I");
        const auto names = [&dialog] {
            QStringList out;
            for (int section = 0; section < rows_of(*dialog)->columnCount(); section++) {
                out.append(rows_of(*dialog)->headerData(section, Qt::Horizontal).toString());
            }
            return out.join(' ');
        };
        // only what changes the shown class is named
        QCOMPARE(child<QLabel>(*dialog, "weapon_skills")->text(), QString("Skills: Reloading Speed +1, NormalS/RapidBow Up, Capacity Up"));
        QCOMPARE(names(), QString("Weapon Slots Attack Simulated DPM Element Affinity Defence Shots"));
        QCOMPARE(cell(*dialog, "Hunter's Bow I", "Shots"), QString("Rapid 1 (+10%) · Rapid 1 (+10%) · Rapid 2 (+10%) · Scatter 2"));
        QVERIFY(child<QComboBox>(*dialog, "weapon_attributes")->isVisible());
        child<QComboBox>(*dialog, "weapon_attributes")->setCurrentIndex(1);
        show_weapon_class(*dialog, "Heavy Bowgun");
        QCOMPARE(names(), QString("Weapon Slots Attack (Mod 5) Simulated DPM Affinity Defence Reload Recoil"));
        QCOMPARE(child<QLabel>(*dialog, "weapon_skills")->text(), QString("Skills: Reloading Speed +1, NormalS/RapidBow Up, Capacity Up"));
        QVERIFY(!child<QComboBox>(*dialog, "weapon_attributes")->isVisible());
        // the element chosen for bows hides no bowgun
        QVERIFY(rows_of(*dialog)->rowCount() > 50);
        QCOMPARE(cell(*dialog, "Bone Shooter", "Reload"), QString("Normal"));
        QCOMPARE(cell(*dialog, "Bone Shooter", "Recoil"), QString("Moderate"));
    }

    void weapon_dialog_cancel_keeps_the_weapon() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Knockout Dragonsword", user_data::owned_list({}, {}, {}, {}), true);
        std::vector<std::optional<int>> heard;
        connect(dialog.get(), &weapon_dialog::chosen, this, [&heard](const std::optional<int> id) { heard.push_back(id); });
        QTest::keyClick(dialog.get(), Qt::Key_Escape);
        QVERIFY(!dialog->isVisible());
        dialog->show();
        child<QDialogButtonBox>(*dialog, "weapon_buttons")->button(QDialogButtonBox::Cancel)->click();
        QVERIFY(!dialog->isVisible());
        QVERIFY(heard.empty());
        dialog->show();
        child<QPushButton>(*dialog, "no_weapon")->click();
        QVERIFY(!dialog->isVisible());
        dialog->show();
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        const QModelIndex first = rows_of(*dialog)->index(0, 0);
        list->scrollTo(first);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualRect(first).center());
        QTest::mouseDClick(list->viewport(), Qt::LeftButton, {}, list->visualRect(first).center());
        QVERIFY(!dialog->isVisible());
        QCOMPARE(heard, (std::vector<std::optional<int>>{std::nullopt, first.data(weapon_table_model::ID_ROLE).toInt()}));
    }

    void swap_back_forgets_the_way() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        pick_way(*card, "Bone Blade", "Forge");
        choose_weapon(*card, "Red Dragonsword");
        choose_weapon(*card, "Knockout Dragonsword");
        QVERIFY2(card->cost_text().contains("| from Fire Dragonsword, forge, 3 steps |"), qPrintable(card->cost_text()));
    }

    void card_without_weapon_gets_one_and_back() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "", true, true, &exclusions, &owned);
        card.toggle();
        const QString before = card.cost_text();
        QVERIFY2(!before.contains("weapon "), qPrintable(before));
        open_weapon_section(card);
        QCOMPARE(card.findChild<QLabel*>("weapon_chosen")->text(), QString("Blademaster"));
        QVERIFY(card.findChild<QPushButton*>("change_start") == nullptr);
        choose_weapon(card, "Knockout Dragonsword");
        QVERIFY2(card.cost_text().contains("weapon " + money(281350)), qPrintable(card.cost_text()));
        choose_no_weapon(card);
        QCOMPARE(card.cost_text(), before);
        QCOMPARE(card.findChild<QLabel*>("weapon_icon")->toolTip(), QString("Blademaster"));
    }

    void owned_weapon_section_is_display() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        QVERIFY(owned.set_weapon(false, "Knockout Dragonsword", true, false));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_weapon_section(*card);
        QVERIFY2(card->weapon_text().contains("Knockout Dragonsword (Owned)\nUpgrade from Smolder Dragonsword"), qPrintable(card->weapon_text()));
        QVERIFY(!card->weapon_text().contains("From "));
        QVERIFY(card->findChild<QPushButton*>("change_start") == nullptr);
    }

    void more_slots_more_free_room() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_weapon_section(*card);
        const int before = free_slot_total(*card);
        QVERIFY(before >= 0);
        const std::vector<data_structures::weapon> three = user_data::swap_weapons(reference()->game->get_weapons(), false, 3);
        QVERIFY(!three.empty());
        // the sketch set was searched with no weapon slots, Knockout Dragonsword has one more
        const std::optional<data_structures::weapon> knockout = reference()->game->get_weapons().find("Knockout Dragonsword");
        QVERIFY(knockout.has_value());
        choose_weapon_id(*card, three.front().get_id());
        QCOMPARE(free_slot_total(*card), before + 3 - knockout->get_decoration_slots());
    }

    void tree_shows_the_chains() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_weapon_section(*card);
        for (const std::string name : {"Bone Blade", "Bone", "Fire Dragonsword", "Knockout Dragonsword", "Large Bone"}) {
            QVERIFY2(tree_node(*card, name) != nullptr, name.c_str());
        }
        QVERIFY(tree_node(*card, "Bone")->y() < tree_node(*card, "Large Bone")->y());
        QCOMPARE(tree_node(*card, "Bone Blade")->y(), tree_node(*card, "Bone")->y());
        // the tree lies on the card, not on a field of its own
        auto* scroll = card->findChild<QScrollArea*>("weapon_tree_scroll");
        QVERIFY(!scroll->widget()->autoFillBackground() && !scroll->viewport()->autoFillBackground());
    }

    // a click shows the weapon and leaves the way alone
    void clicking_a_node_shows_its_weapon() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        const QString total = "From Fire Dragonsword (Forge), 3 steps  " + money(281350);
        QCOMPARE(card->findChild<QLabel*>("weapon_stage")->text(), QString("Knockout Dragonsword"));
        click_node(*card, "Red Dragonsword");
        QCOMPARE(card->findChild<QLabel*>("weapon_stage")->text(), QString("Red Dragonsword"));
        QVERIFY2(card->weapon_text().contains("\nRed Dragonsword\nUpgrade from Fire Dragonsword  "), qPrintable(card->weapon_text()));
        QCOMPARE(card->findChild<QLabel*>("weapon_total")->text(), total);
        click_node(*card, "Bone Blade");
        QVERIFY2(card->weapon_text().contains("\nBone Blade\nForge  "), qPrintable(card->weapon_text()));
        QCOMPARE(card->findChild<QLabel*>("weapon_total")->text(), total);
        QVERIFY(card->findChildren<QRadioButton*>().empty());
    }

    void change_start_opens_the_ways() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        const auto total = [&card] { return card->findChild<QLabel*>("weapon_total")->text(); };
        const QString cheapest = "From Fire Dragonsword (Forge), 3 steps  " + money(281350);
        const QString other = "From Bone Blade (Forge), 8 steps  " + money(289700);
        QCOMPARE(total(), cheapest);
        QVERIFY(ways_of(*card) == nullptr);
        QCOMPARE(card->findChild<QPushButton*>("change_start")->text(), QString("Change start…"));
        // the taken way is first and selected
        click_change_start(*card);
        QVERIFY(ways_of(*card) != nullptr);
        QTreeWidgetItem* taken = way_row(*card, "Fire Dragonsword", "Forge");
        QCOMPARE(ways_of(*card)->topLevelItem(0), taken);
        QCOMPARE(ways_of(*card)->selectedItems(), QList<QTreeWidgetItem*>{taken});
        QCOMPARE(taken->text(3), QString("3"));
        QCOMPARE(taken->text(4), money(281350));
        // the button closes it again
        click_change_start(*card);
        QVERIFY(ways_of(*card) == nullptr);
        QCOMPARE(total(), cheapest);
        // a click takes a way, on the card and in the table of the cost
        click_node(*card, "Red Dragonsword");
        pick_way(*card, "Bone Blade", "Forge");
        QVERIFY(ways_of(*card) == nullptr);
        QCOMPARE(total(), other);
        QCOMPARE(card->findChild<QLabel*>("weapon_stage")->text(), QString("Red Dragonsword"));
        QVERIFY2(card->cost_text().contains("| from Bone Blade, forge, 8 steps |"), qPrintable(card->cost_text()));
        // the keyboard does the same
        click_change_start(*card);
        QCOMPARE(ways_of(*card)->currentItem(), way_row(*card, "Bone Blade", "Forge"));
        ways_of(*card)->setCurrentItem(way_row(*card, "Fire Dragonsword", "Forge"));
        QTest::keyClick(ways_of(*card), Qt::Key_Return);
        settle();
        QVERIFY(ways_of(*card) == nullptr);
        QCOMPARE(total(), cheapest);
        // a look at another weapon closes the table and leaves the way
        click_change_start(*card);
        click_node(*card, "Bone Blade");
        QVERIFY(ways_of(*card) == nullptr);
        QCOMPARE(total(), cheapest);
    }

    // the way there is already is no choice of the player
    void taken_way_is_not_written_again() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        open_weapon_section(*card);
        const QSignalSpy written(card->findChild<cost_section*>(), &cost_section::way_chosen);
        pick_way(*card, "Fire Dragonsword", "Forge");
        QVERIFY(ways_of(*card) == nullptr);
        QCOMPARE(written.size(), 0);
        pick_way(*card, "Bone Blade", "Forge");
        QCOMPARE(written.size(), 1);
    }

    // the most ways of the game
    void many_ways_scroll() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        card->resize(980, 800);
        card->show();
        open_weapon_section(*card);
        choose_weapon_id(*card, reference()->game->get_weapons().find("Grand Pincer")->get_id());
        click_change_start(*card);
        const QTreeWidget* ways = ways_of(*card);
        QCOMPARE(ways->topLevelItemCount(), 19);
        QCOMPARE(ways->topLevelItem(0)->text(0), QString("Violet Pincer"));
        // ten whole rows, some hold two lines
        QCOMPARE(ways->visualItemRect(ways->topLevelItem(9)).bottom() + 1, ways->viewport()->height());
        QVERIFY(ways->verticalScrollBar()->maximum() > 0);
        QCOMPARE(ways->horizontalScrollBar()->maximum(), 0);
        // the last way picked is the one taken
        QTreeWidgetItem* last = ways->topLevelItem(18);
        const QString start = last->text(0);
        const QString price = last->text(4);
        click_way(*card, last);
        const QString total = card->findChild<QLabel*>("weapon_total")->text();
        QVERIFY2(total.startsWith("From " + start + " (") && total.endsWith("  " + price), qPrintable(total));
    }

    // Through tells apart the ways from one start, so it is shown whole
    void through_is_never_cut() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        card->resize(980, 1000);
        card->show();
        open_weapon_section(*card);
        for (const std::string name : {"Grand Pincer", "Violet Pincer", "Shell Claw Lance"}) {
            choose_weapon_id(*card, reference()->game->get_weapons().find(name)->get_id());
            click_change_start(*card);
            QCoreApplication::processEvents();
            const QTreeWidget* ways = ways_of(*card);
            QVERIFY(!ways->isColumnHidden(1));
            int widest = 0;
            for (int row = 0; row < ways->topLevelItemCount(); row++) {
                for (const QString& line : ways->topLevelItem(row)->text(1).split('\n')) {
                    widest = std::max(widest, ways->fontMetrics().horizontalAdvance(line));
                }
            }
            QVERIFY2(ways->columnWidth(1) > widest, qPrintable(u"%1: %2 of %3"_s.arg(QString::fromStdString(name)).arg(ways->columnWidth(1)).arg(widest)));
            QVERIFY(ways->columnWidth(2) > ways->fontMetrics().horizontalAdvance("Felyne"));
            QVERIFY2(ways->header()->length() <= ways->viewport()->width(), name.c_str());
        }
        // what How has no room for is in the tip
        choose_weapon_id(*card, reference()->game->get_weapons().find("Grand Pincer")->get_id());
        click_change_start(*card);
        const QTreeWidgetItem* drawn = ways_of(*card)->topLevelItem(18);
        QVERIFY2(drawn->text(2).contains("Ruststone") && drawn->toolTip(2) == drawn->text(2), qPrintable(drawn->text(2) + "/" + drawn->toolTip(2)));
    }

    // at the size the window opens with every column is in sight
    void ways_fit_the_first_window() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        QCOMPARE(window.size(), QSize(1280, 820));
        window.show();
        window.start_search(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 1));
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 30000);
        set_card* card = window.findChildren<set_card*>().front();
        open_weapon_section(*card);
        for (const std::string name : {"Grand Pincer", "Violet Pincer", "Shell Claw Lance", "Knockout Dragonsword"}) {
            choose_weapon_id(*card, reference()->game->get_weapons().find(name)->get_id());
            click_change_start(*card);
            QCoreApplication::processEvents();
            const QTreeWidget* ways = ways_of(*card);
            QVERIFY2(ways->header()->length() <= ways->viewport()->width(), qPrintable(u"%1: %2 of %3"_s.arg(QString::fromStdString(name)).arg(ways->header()->length()).arg(ways->viewport()->width())));
            // Forge and Felyne are told apart
            QVERIFY2(ways->columnWidth(2) > ways->fontMetrics().horizontalAdvance("Felyne"), name.c_str());
            // the table is right under its button
            const auto* button = card->findChild<QPushButton*>("change_start");
            QVERIFY(ways->mapTo(card, QPoint()).y() - button->mapTo(card, QPoint(0, button->height())).y() < button->height());
            // the tree gives way only while the table needs its room
            const auto* tree = card->findChild<QScrollArea*>("weapon_tree_scroll");
            QVERIFY(name != "Grand Pincer" || tree->isHidden());
            click_change_start(*card);
            QCoreApplication::processEvents();
            QVERIFY2(tree->isVisible(), name.c_str());
        }
    }

    // a wide card holds the tree and the table side by side
    void tree_stays_beside_the_ways() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        card->resize(980, 1000);
        card->show();
        open_weapon_section(*card);
        choose_weapon_id(*card, reference()->game->get_weapons().find("Grand Pincer")->get_id());
        click_change_start(*card);
        const auto* tree = card->findChild<QScrollArea*>("weapon_tree_scroll");
        QVERIFY(tree->isVisible());
        // and follows the width of the card
        card->resize(600, 1000);
        QCoreApplication::processEvents();
        QVERIFY(tree->isHidden());
        card->resize(980, 1000);
        QCoreApplication::processEvents();
        QVERIFY(tree->isVisible());
    }

    // at the end of the table, over its header and its scroll bar, in a table that has nothing to scroll
    void wheel_over_the_ways_leaves_the_results() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        QScrollArea results;
        results.setWidgetResizable(true);
        results.resize(900, 400);
        set_card* card = sketch_card(sketch_set().value(), &exclusions, &owned).release();
        results.setWidget(card);
        results.show();
        open_weapon_section(*card);
        for (const char* name : {"Grand Pincer", "Eternal Replica"}) {
            QVERIFY(QString(name) != "Eternal Replica" || owned.set_weapon(false, "Rusted Replica", true, false));
            settle();
            choose_weapon_id(*card, reference()->game->get_weapons().find(name)->get_id());
            click_change_start(*card);
            settle();
            QTreeWidget* ways = ways_of(*card);
            QVERIFY(ways != nullptr);
            QScrollBar* bar = results.verticalScrollBar();
            QVERIFY(bar->maximum() > 100);
            for (QWidget* under : {ways->viewport(), ways->header()->viewport(), static_cast<QWidget*>(ways->verticalScrollBar())}) {
                for (const int turn : {120, -120}) {
                    ways->verticalScrollBar()->setValue(turn > 0 ? 0 : ways->verticalScrollBar()->maximum());
                    // the results have room both ways, the place under the mouse is in sight
                    bar->setValue(std::clamp(under->mapTo(card, QPoint()).y() - 100, 20, bar->maximum() - 20));
                    const int before = bar->value();
                    // a real wheel goes on to the parents, a sent event does not
                    QTest::wheelEvent(results.windowHandle(), under->mapTo(&results, QPointF(3, 3)), QPoint(0, turn));
                    QVERIFY2(bar->value() == before, qPrintable(QString("%1, %2, %3: %4 to %5").arg(name, under->metaObject()->className()).arg(turn).arg(before).arg(bar->value())));
                }
            }
        }
    }

    // a click may activate the row too
    void one_click_picks_one_way() {
        exclusion_list exclusions;
        owned_state owned;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        open_weapon_section(*card);
        click_change_start(*card);
        auto* ways = qobject_cast<weapon_ways_table*>(ways_of(*card));
        const QSignalSpy picked(ways, &weapon_ways_table::picked);
        QTreeWidgetItem* row = way_row(*card, "Bone Blade", "Forge");
        Q_EMIT ways->itemClicked(row, 0);
        Q_EMIT ways->itemActivated(row, 0);
        QCOMPARE(picked.size(), 1);
        settle();
    }

    // Rusted Replica is the only start of Eternal Replica
    void ways_close_with_the_last_choice() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        open_weapon_section(*card);
        QVERIFY(owned.set_weapon(false, "Rusted Replica", true, false));
        settle();
        choose_weapon_id(*card, reference()->game->get_weapons().find("Eternal Replica")->get_id());
        click_change_start(*card);
        QCOMPARE(ways_of(*card)->topLevelItemCount(), 2);
        QVERIFY(owned.set_weapon(false, "Rusted Replica", false, false));
        settle();
        QVERIFY(ways_of(*card) == nullptr && card->findChild<QPushButton*>("change_start") == nullptr);
    }

    // a change in Owned while the table is open
    void open_ways_follow_the_hunter() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = sketch_card(sketch_set().value(), &exclusions, &owned);
        open_weapon_section(*card);
        click_change_start(*card);
        QVERIFY(way_row(*card, "Red Dragonsword", "Owned") == nullptr);
        QCOMPARE(ways_of(*card)->headerItem()->text(5), QString("Materials"));
        QVERIFY(owned.set_weapon(false, "Red Dragonsword", true, false));
        settle();
        QCOMPARE(ways_of(*card)->topLevelItem(0), way_row(*card, "Red Dragonsword", "Owned"));
        // enough of one material is one less to get
        QTreeWidgetItem* row = way_row(*card, "Fire Dragonsword", "Forge");
        QCOMPARE(ways_of(*card)->headerItem()->text(5), QString("Materials"));
        const int all = row->text(5).toInt();
        const QString material = row->toolTip(5).section('\n', 0, 0).section(" 0/", 0, 0);
        QVERIFY2(owned.set_material(material.toStdString(), 99), qPrintable(material));
        settle();
        QCOMPARE(ways_of(*card)->headerItem()->text(5), QString("Missing"));
        QCOMPARE(way_row(*card, "Fire Dragonsword", "Forge")->text(5).toInt(), all - 1);
        // with the weapon itself there is nothing to choose
        QVERIFY(owned.set_weapon(false, "Knockout Dragonsword", true, false));
        settle();
        QVERIFY(ways_of(*card) == nullptr && card->findChild<QPushButton*>("change_start") == nullptr);
        // and the table stays closed without it
        QVERIFY(owned.set_weapon(false, "Knockout Dragonsword", false, false));
        settle();
        QVERIFY(ways_of(*card) == nullptr && card->findChild<QPushButton*>("change_start") != nullptr);
    }

    // two weapons upgrade into Bone Katana "Wolf"
    void stage_names_every_weapon_it_comes_from() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        click_node(*card, "Bone Katana \"Wolf\"");
        QVERIFY2(QRegularExpression("Upgrade from (Bone Blade\\+ or Large Bone|Large Bone or Bone Blade\\+)  ").match(card->weapon_text()).hasMatch(), qPrintable(card->weapon_text()));
    }



    // the box writes the Owned page and is taken back again
    void owned_box_of_a_stage_writes_owned() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned_page page(&owned);
        open_owned_page(page, directory);
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        click_node(*card, "Red Dragonsword");
        click_owned(*card);
        QVERIFY(owned_names(page, 3).contains("Red Dragonsword"));
        QVERIFY(card->findChild<QCheckBox*>("weapon_owned")->isChecked());
        QVERIFY2(card->cost_text().contains("| from Red Dragonsword, owned, 2 steps |"), qPrintable(card->cost_text()));
        QCOMPARE(child<QLabel>(*tree_node(*card, "Red Dragonsword"), "node_mark")->text(), QString("(Owned)"));
        click_owned(*card);
        QVERIFY(!owned_names(page, 3).contains("Red Dragonsword"));
        QCOMPARE(card->findChild<QLabel*>("weapon_stage")->text(), QString("Red Dragonsword"));
        QVERIFY(!card->findChild<QCheckBox*>("weapon_owned")->isChecked());
        QVERIFY2(card->cost_text().contains("| from Fire Dragonsword, forge, 3 steps |"), qPrintable(card->cost_text()));
    }

    // a way chosen from an owned weapon falls back when the weapon is gone
    void way_from_a_weapon_no_longer_owned() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        click_node(*card, "Bone Blade");
        pick_way(*card, "Bone Blade", "Forge");
        click_owned(*card);
        QVERIFY2(card->weapon_text().contains("From Bone Blade (Owned), 8 steps"), qPrintable(card->weapon_text()));
        click_owned(*card);
        QVERIFY(owned.get().get_weapons().empty());
        QVERIFY2(card->weapon_text().contains("From Fire Dragonsword (Forge), 3 steps"), qPrintable(card->weapon_text()));
    }

    void owned_box_without_user_file_goes_back() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        click_node(*card, "Red Dragonsword");
        click_owned(*card);
        QVERIFY(!card->findChild<QCheckBox*>("weapon_owned")->isChecked());
        QVERIFY2(card->cost_text().contains("| from Fire Dragonsword, forge, 3 steps |"), qPrintable(card->cost_text()));
        QVERIFY(owned.get().get_weapons().empty());
    }

    // only a draw leads to Ancient Blade, so it counts without a choice
    void only_a_draw_is_taken() {
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, nullptr);
        open_cost_table(*card);
        open_weapon_section(*card);
        choose_weapon_id(*card, reference()->game->get_weapons().find("Ancient Blade")->get_id());
        QCOMPARE(card->findChild<QLabel*>("weapon_total")->text(), "From Rusted Great Sword (Flat Ruststone (5%)), 2 steps  " + money(43500));
        QVERIFY2(card->cost_text().contains("| Ancient Blade | from Rusted Great Sword, Flat Ruststone (5%), 2 steps | " + money(43500)), qPrintable(card->cost_text()));
        click_node(*card, "Rusted Great Sword");
        QVERIFY2(card->weapon_text().contains("\nRusted Great Sword\nFlat Ruststone (5%)  " + money(1000)), qPrintable(card->weapon_text()));
        QVERIFY(card->findChild<QPushButton*>("change_start") == nullptr);
    }

    // a weapon that is forged or drawn starts with the sure way
    void forge_comes_before_a_draw() {
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, nullptr);
        open_cost_table(*card);
        open_weapon_section(*card);
        choose_weapon_id(*card, reference()->game->get_weapons().find("Buster Sword")->get_id());
        click_change_start(*card);
        QTreeWidgetItem* forge = way_row(*card, "Buster Sword", "Forge");
        QCOMPARE(ways_of(*card)->topLevelItem(0), forge);
        QVERIFY(forge->isSelected());
        click_way(*card, way_row(*card, "Buster Sword", "Flat Ruststone (70%)"));
        QCOMPARE(card->findChild<QLabel*>("weapon_total")->text(), "From Buster Sword (Flat Ruststone (70%)), 0 steps  " + money(1000));
    }

    void tip_tells_what_a_stone_draws() {
        const QStringList stone = tip_of(item_id_of("Flat Ruststone"));
        QCOMPARE(stone.sliced(stone.indexOf("??????")), QStringList({"??????", "Rusted Great Sword 5%", "Defender 25%", "Buster Sword 70%"}));
        const auto weapon = [](const std::string& name) { return user_data::gear_ref(user_data::gear_kind::weapon, reference()->game->get_weapons().find(name)->get_id()); };
        QCOMPARE(tip_of(weapon("Rusted Great Sword")).last(2), QStringList({"??????", "Flat Ruststone 5%"}));
        // the recipe of its own stays first
        const QStringList buster = tip_of(weapon("Buster Sword"));
        QCOMPARE(buster.last(5), QStringList({"Forge", "Always available", "Iron Ore ×3", "??????", "Flat Ruststone 70%"}));
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        user_data::owned_records::open(file).replace_owned(
            user_data::save_source("/saves/MHP2NDG.BIN", 0, "New", "2026-12-25T10:00:00Z"),
            user_data::owned_list({}, {}, {}, {}, 1000, search_logic::hunter_sex::male, user_data::hunter_progress({"Flat Ruststone"}, 0)));
        owned_state owned;
        owned.set_file(file);
        QCOMPARE(tip_of(weapon("Rusted Great Sword"), &owned).last(2), QStringList({"??????", "✓ Flat Ruststone 5%"}));
    }

    // having Rusted Great Sword gives Ancient Blade a way without the draw
    void owned_box_replaces_the_draw() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        open_weapon_section(*card);
        choose_weapon_id(*card, reference()->game->get_weapons().find("Ancient Blade")->get_id());
        click_node(*card, "Rusted Great Sword");
        click_owned(*card);
        QVERIFY(std::ranges::contains(owned.get().get_weapons(), std::string("Rusted Great Sword"), &user_data::owned_weapon::get_name));
        QCOMPARE(card->findChild<QLabel*>("weapon_total")->text(), "From Rusted Great Sword (Owned), 2 steps  " + money(42500));
        QVERIFY2(card->cost_text().contains("| Ancient Blade | from Rusted Great Sword, owned, 2 steps | " + money(42500)), qPrintable(card->cost_text()));
    }

    // the target of a tree takes the good colour, the start the highlight of the palette
    void tree_marks_take_role_colours() {
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        const QPalette palette = low_contrast_dark_palette();
        QApplication::setPalette(palette);
        const data_structures::weapon_tree& weapons = reference()->game->get_weapons();
        const data_structures::weapon ancient = weapons.find("Ancient Blade").value();
        const data_structures::weapon rusted = weapons.find("Rusted Great Sword").value();
        weapon_tree_view view(reference()->game, reference()->icons);
        view.show_tree(user_data::layout_chains(weapons.chains_to(ancient.get_id())), rusted.get_id(), {}, {});
        const auto* target = view.findChild<QFrame*>(QString("weapon_node_%1").arg(ancient.get_id()));
        const auto* start = view.findChild<QFrame*>(QString("weapon_node_%1").arg(rusted.get_id()));
        QVERIFY2(target->styleSheet().contains(good_colour(palette).name()), qPrintable(target->styleSheet()));
        QVERIFY2(start->styleSheet().contains(highlight_colour(palette).name()), qPrintable(start->styleSheet()));
    }

    // the window refreshes itself; result_summary shows the search time, so the sets and the form are compared
    void window_matches_after_a_palette_change() {
        // a card under the pointer has another border
        QCursor::setPos(0, 0);
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        const auto searched = [](main_window& window) {
            window.resize(1400, 900);
            window.show();
            window.start_search(user_data::search_conditions({"Guts"}, true, true, 3, "", data_structures::exclusions(), 1000, 100));
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 30000);
            const QList<set_card*> cards = window.findChildren<set_card*>();
            QVERIFY(!cards.isEmpty());
            cards.front()->toggle();
            QTest::mouseClick(diagram_node(window, ""), Qt::LeftButton);
            // the open card settles its layout later, under load only after the first picture; at the end the list scrolls
            // and the cards leave room for the bar, no event may come between this look and the picture
            const QScrollArea* area = child<results_view>(window, "results")->findChild<QScrollArea*>();
            const auto settled = [area] {
                QCoreApplication::processEvents();
                const QScrollBar* bar = area->verticalScrollBar();
                return bar->isVisible() && area->viewport()->width() <= area->contentsRect().width() - bar->width() && area->widget()->width() == area->viewport()->width();
            };
            QTRY_VERIFY_WITH_TIMEOUT(settled(), 10000);
        };
        QApplication::setPalette(picture_palette(true));
        // in Windows the theme icons keep the colour an earlier test drew them in
        QIcon::setFallbackThemeName(QIcon::fallbackThemeName());
        QTemporaryDir fresh_directory;
        QSettings fresh_settings(fresh_directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window fresh(copied_game_data(fresh_directory), fresh_settings);
        searched(fresh);
        const QImage fresh_sets = child<results_view>(fresh, "results")->grab().toImage();
        const QImage fresh_form = child<search_form>(fresh, "search_form")->grab().toImage();
        fresh.hide();
        QApplication::setPalette(picture_palette(false));
        QTemporaryDir switched_directory;
        QSettings switched_settings(switched_directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window switched(copied_game_data(switched_directory), switched_settings);
        searched(switched);
        QApplication::setPalette(picture_palette(true));
        // a new theme of the desktop renews the theme icons too, a palette alone does not
        QIcon::setFallbackThemeName(QIcon::fallbackThemeName());
        QCoreApplication::processEvents();
        QCOMPARE(child<results_view>(switched, "results")->grab().toImage(), fresh_sets);
        QCOMPARE(child<search_form>(switched, "search_form")->grab().toImage(), fresh_form);
        QCOMPARE(child<QLabel>(switched, "result_summary")->palette().color(QPalette::WindowText), muted_colour(picture_palette(true)));
    }

    void weapon_tree_follows_a_palette_change() {
        const data_structures::weapon_tree& weapons = reference()->game->get_weapons();
        const data_structures::weapon ancient = weapons.find("Ancient Blade").value();
        const data_structures::weapon rusted = weapons.find("Rusted Great Sword").value();
        const auto [switched, fresh] = switched_and_fresh(
            [&] {
                auto view = std::make_unique<weapon_tree_view>(reference()->game, reference()->icons);
                view->show_tree(user_data::layout_chains(weapons.chains_to(ancient.get_id())), rusted.get_id(), {}, {});
                return view;
            },
            picture_palette(false), low_contrast_dark_palette());
        QCOMPARE(switched, fresh);
    }

    void cards_follow_a_palette_change() {
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        QTemporaryDir directory;
        goal_state goals;
        const user_data::resolved_goal goal = sketch_goal(directory, goals);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        const data_structures::armor_set& goal_set = *goal.get_set();
        for (const auto& piece : {goal_set.get_helmet(), goal_set.get_plate(), goal_set.get_gauntlets(), goal_set.get_waist(), goal_set.get_leggings()}) {
            QVERIFY(owned.set_armor(std::to_underlying(piece->get_type()) + 1, piece->get_name(), true));
        }
        QVERIFY(owned.write([](user_data::owned_records& store) { store.set_decoration("Fierce Jewel", 5, 0); }));
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", "Only", 1}}));
        exclusion_list exclusions;
        const auto goal_column = [&] {
            auto column = std::make_unique<card_column>();
            auto* layout = new QVBoxLayout(column.get());
            layout->setAlignment(Qt::AlignTop);
            layout->addWidget(new goal_card(goal, reference()->game, reference()->icons, &owned, &goals, column.get()));
            return column;
        };
        {
            // Done comes to a card already shown
            const std::unique_ptr<card_column> column = goal_column();
            const auto* progress = child<QLabel>(*column, "goal_progress");
            QVERIFY(progress->palette().color(QPalette::WindowText).name() != good_colour(QApplication::palette()).name());
            QVERIFY(owned.set_weapon(false, "Knockout Dragonsword", true, false));
            settle();
            QCOMPARE(progress->text(), QString("Done"));
            QCOMPARE(progress->palette().color(QPalette::WindowText).name(), good_colour(QApplication::palette()).name());
        }
        for (const QPalette& to : {picture_palette(true), low_contrast_dark_palette()}) {
            const auto [sketch_switched, sketch_fresh] = switched_and_fresh(
                [&] {
                    auto column = std::make_unique<card_column>();
                    auto* layout = new QVBoxLayout(column.get());
                    layout->setAlignment(Qt::AlignTop);
                    found_card* card = sketch_card(*set, &exclusions, &owned).release();
                    card->setParent(column.get());
                    layout->addWidget(card);
                    card->toggle();
                    (void)QTest::qWaitFor([&] { return fact(*card, "weapon_damage") != QString("…"); }, 300000);
                    return column;
                },
                picture_palette(false), to, QSize(980, 1400));
            QCOMPARE(sketch_switched, sketch_fresh);
            const auto [goal_switched, goal_fresh] = switched_and_fresh(goal_column, picture_palette(false), to);
            QCOMPARE(goal_switched, goal_fresh);
            const auto [search_switched, search_fresh] = switched_and_fresh(
                [&searches] {
                    auto page = std::make_unique<saved_searches_page>(&searches);
                    page->cards().front()->toggle();
                    return page;
                },
                picture_palette(false), to);
            QCOMPARE(search_switched, search_fresh);
        }
    }

    void empty_states_follow_a_palette_change() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const auto [results_switched, results_fresh] = switched_and_fresh(
            [&exclusions] {
                auto view = std::make_unique<results_view>(&exclusions);
                view->set_icons(reference()->icons);
                return view;
            },
            picture_palette(false), picture_palette(true));
        QCOMPARE(results_switched, results_fresh);
        const auto [extra_switched, extra_fresh] = switched_and_fresh(
            [] {
                auto page = std::make_unique<extra_skills_page>();
                page->set_icons(reference()->icons);
                return page;
            },
            picture_palette(false), picture_palette(true));
        QCOMPARE(extra_switched, extra_fresh);
        const auto [searches_switched, searches_fresh] = switched_and_fresh(
            [&searches] {
                auto page = std::make_unique<saved_searches_page>(&searches);
                page->set_game(reference()->game, reference()->icons);
                return page;
            },
            picture_palette(false), picture_palette(true));
        QCOMPARE(searches_switched, searches_fresh);
    }

    // the open card lists the skills below, so its header leaves them out and Torso Inc moves to their place
    void open_card_header_hides_the_skills() {
        exclusion_list exclusions;
        int with_torso_inc = 0;
        for (const reference_search* search : {reference(), penalty_search()}) {
            const auto set = std::ranges::find_if(search->sets, [search](const data_structures::armor_set& one) {
                return user_data::overview_of(one, search->conditions.wanted_thresholds()).has_torso_inc();
            });
            for (const data_structures::armor_set& one : {search->sets.front(), set != search->sets.end() ? *set : search->sets.back()}) {
                const std::unique_ptr<set_card> card = card_of(*search, one, &exclusions);
                card->show();
                const auto* header = card->findChild<QWidget*>("card_header");
                const auto shown_chips = [header] {
                    return std::ranges::count_if(header->findChildren<QLabel*>(), [](const QLabel* label) { return !label->property("chip").toString().isEmpty() && label->isVisible(); });
                };
                const auto folded = shown_chips();
                QVERIFY(folded > 0);
                card->toggle();
                QCOMPARE(shown_chips(), 0);
                QCoreApplication::processEvents();
                for (const QLabel* label : header->findChildren<QLabel*>()) {
                    if (label->text() == "Torso Inc") {
                        QVERIFY(label->isVisible());
                        QCOMPARE(label->pos(), QPoint(0, 0));
                        with_torso_inc++;
                    }
                }
                card->toggle();
                QCOMPARE(shown_chips(), folded);
            }
        }
        QVERIFY(with_torso_inc > 0);
    }

    // what the hunter has and the goal are told in words, a start only by its colour
    void weapon_tree_marks_owned_and_goal() {
        const data_structures::weapon_tree& weapons = reference()->game->get_weapons();
        const int ancient = weapons.find("Ancient Blade")->get_id();
        const int rusted = weapons.find("Rusted Great Sword")->get_id();
        weapon_tree_view view(reference()->game, reference()->icons);
        const user_data::weapon_tree_layout layout = user_data::layout_chains(weapons.chains_to(ancient));
        const auto mark_of = [&view](const int id) {
            const auto* mark = view.findChild<QFrame*>(QString("weapon_node_%1").arg(id))->findChild<QLabel*>("node_mark");
            return mark != nullptr ? mark->text() : QString();
        };
        view.show_tree(layout, rusted, {}, {}, rusted);
        QCOMPARE(mark_of(rusted), QString());
        QCOMPARE(mark_of(ancient), QString("(Goal)"));
        QVERIFY(view.findChild<QFrame*>(QString("weapon_node_%1").arg(rusted))->property("selected").toBool());
        QVERIFY(!view.findChild<QFrame*>(QString("weapon_node_%1").arg(ancient))->property("selected").toBool());
        view.show_tree(layout, rusted, {}, {rusted, ancient});
        QCOMPARE(mark_of(rusted), QString("(Owned)"));
        QCOMPARE(mark_of(ancient), QString("(Owned, Goal)"));
    }

    // a line between two levels further apart goes around the nodes between them
    void tree_lines_avoid_nodes_in_every_tree() {
        const data_structures::weapon_tree& weapons = reference()->game->get_weapons();
        weapon_tree_view view(reference()->game, reference()->icons);
        int crossings = 0;
        QStringList seen;
        for (const data_structures::weapon& weapon : weapons.get_weapons()) {
            const user_data::weapon_tree_layout layout = user_data::layout_chains(weapons.chains_to(weapon.get_id()));
            view.show_tree(layout, -1, {}, {});
            const std::vector<std::pair<std::pair<int, int>, QPainterPath>> lines = view.edge_paths();
            QCOMPARE(lines.size(), layout.get_edges().size());
            for (const auto& [edge, path] : lines) {
                for (int index = 1; index < path.elementCount(); index++) {
                    const QRectF segment = QRectF(QPointF(path.elementAt(index - 1)), QPointF(path.elementAt(index))).normalized().adjusted(-0.5, -0.5, 0.5, 0.5);
                    for (const user_data::weapon_tree_node& node : layout.get_nodes()) {
                        const auto* frame = view.findChild<QFrame*>(QString("weapon_node_%1").arg(node.get_weapon_id()));
                        if (node.get_weapon_id() != edge.first && node.get_weapon_id() != edge.second && frame != nullptr
                            && segment.intersects(QRectF(frame->geometry()))) {
                            crossings++;
                            if (seen.size() < 5) {
                                seen.append(QString::fromStdString(weapon.get_name()));
                            }
                        }
                    }
                }
            }
        }
        QVERIFY2(crossings == 0, qPrintable(QString::number(crossings) + " " + seen.join(", ")));
    }

    void wide_tree_scrolls() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::optional<data_structures::weapon> pincer = reference()->game->get_weapons().find("Violet Pincer");
        QVERIFY(pincer.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "Violet Pincer", !pincer->is_ranged(), true, &exclusions, &owned);
        // narrow enough that the three nodes do not fit
        card.resize(360, 600);
        card.show();
        const double before = processor_ms();
        card.toggle();
        card.findChild<QToolButton*>("weapon_toggle")->click();
        settle();
        const double took = processor_ms() - before;
        QVERIFY2(took <= 200, qPrintable(QString::number(took)));
        auto* scroll = card.findChild<QScrollArea*>("weapon_tree_scroll");
        QVERIFY(scroll != nullptr);
        QCOMPARE(scroll->verticalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
        QVERIFY2(scroll->widget()->width() > scroll->viewport()->width(),
                 qPrintable(QString("%1 %2 %3").arg(scroll->widget()->width()).arg(scroll->viewport()->width()).arg(card.width())));
        QVERIFY(scroll->horizontalScrollBar()->isVisible());
        // the bar lies below the tree, not over it
        QCOMPARE(scroll->viewport()->height(), scroll->widget()->height());
    }

    // with room on the card the whole tree shows, also after the weapon changes
    void tree_fits_a_wide_card() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->resize(980, 1000);
        card->show();
        open_weapon_section(*card);
        auto* scroll = card->findChild<QScrollArea*>("weapon_tree_scroll");
        QVERIFY(scroll != nullptr);
        QVERIFY2(scroll->viewport()->width() >= scroll->widget()->width(),
                 qPrintable(QString("%1 %2").arg(scroll->viewport()->width()).arg(scroll->widget()->width())));
        QVERIFY(!scroll->horizontalScrollBar()->isVisible());
        choose_weapon(*card, "Violet Pincer");
        QVERIFY2(scroll->viewport()->width() >= scroll->widget()->width(),
                 qPrintable(QString("%1 %2").arg(scroll->viewport()->width()).arg(scroll->widget()->width())));
        QVERIFY(!scroll->horizontalScrollBar()->isVisible());
    }

    void card_shows_bowgun_mod_in_table() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card plain(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "", false, true, &exclusions, &owned);
        plain.toggle();
        const QRegularExpression upgrade("Upgrade ([^ ]+)  defence");
        const QString without = upgrade.match(plain.cost_text()).captured(1);
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "Bone Shooter", false, true, &exclusions, &owned);
        open_cost_table(card);
        QVERIFY2(card.cost_text().contains("Mod 1 → 5 | " + money(3920) + " | –"), qPrintable(card.cost_text()));
        QVERIFY(!without.isEmpty());
        QVERIFY2(card.cost_text().contains("Upgrade " + money(347715 + 3920)) && without == money(347715), qPrintable(card.cost_text()));
    }

    void bowgun_mod_defaults_to_the_top() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "Bone Shooter", false, true, &exclusions, &owned);
        open_weapon_section(card);
        auto* target = card.findChild<QComboBox*>("mod_target");
        QVERIFY(target != nullptr);
        QCOMPARE(target->currentText(), QString("Mod 5"));
        QCOMPARE(target->itemText(0), QString("Mod 1"));
        QCOMPARE(card.findChild<QLabel*>("mod_price")->text(), money(3920));
    }

    void bowgun_mod_choice_changes_upgrade() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "Bone Shooter", false, true, &exclusions, &owned);
        open_weapon_section(card);
        const qulonglong before = upgrade_of(card);
        QVERIFY(before > 0);
        auto* target = card.findChild<QComboBox*>("mod_target");
        target->setCurrentIndex(target->findText("Mod 2"));
        settle();
        QCOMPARE(card.findChild<QLabel*>("mod_price")->text(), money(280));
        QCOMPARE(card.findChild<QComboBox*>("mod_target")->currentText(), QString("Mod 2"));
        QCOMPARE(before - upgrade_of(card), qulonglong{3640});
        QVERIFY(mod_box(card, data_structures::bowgun_attachment::shield) != nullptr);
        mod_box(card, data_structures::bowgun_attachment::shield)->click();
        settle();
        QCOMPARE(card.findChild<QLabel*>("mod_price")->text(), money(280 + 420));
        QVERIFY(mod_box(card, data_structures::bowgun_attachment::shield)->isChecked());
        mod_box(card, data_structures::bowgun_attachment::power_barrel)->click();
        settle();
        QVERIFY(mod_box(card, data_structures::bowgun_attachment::power_barrel)->isChecked());
        QVERIFY(!mod_box(card, data_structures::bowgun_attachment::shield)->isChecked());
        QCOMPARE(card.findChild<QComboBox*>("mod_target")->currentText(), QString("Mod 2"));
    }

    void owned_bowgun_starts_at_its_state() {
        QTemporaryDir directory;
        {
            user_data::owned_records store = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3")));
            store.set_weapon(true, "Shooter's Barrel", std::optional(std::optional(data_structures::bowgun_state(1, {data_structures::bowgun_attachment::long_barrel}))));
        }
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "Shooter's Barrel", false, true, &exclusions, &owned);
        open_weapon_section(card);
        auto* target = card.findChild<QComboBox*>("mod_target");
        QVERIFY(target != nullptr);
        QStringList items;
        for (int index = 0; index < target->count(); index++) {
            items.append(target->itemText(index));
        }
        QCOMPARE(items, (QStringList{"Mod 2", "Mod 3", "Mod 4", "Mod 5"}));
        QCOMPARE(target->currentText(), QString("Mod 5"));
        QVERIFY(mod_box(card, data_structures::bowgun_attachment::long_barrel)->isChecked());
        QCOMPARE(card.findChild<QLabel*>("mod_price")->text(), money(2340));
    }

    // a decoration has no other place to choose its recipe
    void decoration_way_choice_changes_cost() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set("Fatalis Head Z", "Artisan Jewel");
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        auto* table = card->findChild<QWidget*>("cost_table");
        auto* way = table->findChild<QComboBox*>();
        QVERIFY(way != nullptr);
        const QString name = way->objectName();
        const int other = way->currentIndex() == 0 ? 1 : 0;
        const QString label = way->itemText(other);
        const QString before = card->cost_text();
        way->setCurrentIndex(other);
        settle();
        QCOMPARE(card->findChildren<QComboBox*>(name).size(), qsizetype{1});
        QCOMPARE(card->findChild<QComboBox*>(name)->currentText(), label);
        QVERIFY(card->cost_text() != before);
    }

    // a lock lies on the icon of what the smithy does not offer yet, by the progress of the hunter
    void locked_gear_is_marked() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        const user_data::save_source source("/saves/MHP2NDG.BIN", 0, "New", "2026-12-25T10:00:00Z");
        const auto hunter = [](std::vector<user_data::owned_decoration> jewels, std::optional<user_data::hunter_progress> progress) {
            return user_data::owned_list({}, std::move(jewels), {user_data::owned_armor(1, "Fatalis Head Z", 0)}, {}, 0, search_logic::hunter_sex::male, std::move(progress));
        };
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->show();
        const auto locked = [&card] {
            std::map<QString, int> out;
            for (const QLabel* lock : card->findChildren<QLabel*>("lock_mark")) {
                if (!lock->isHidden()) {
                    out[lock->property("gear").toString()]++;
                }
            }
            return out;
        };
        QVERIFY(locked().empty());
        // no progress known, nothing is told
        user_data::owned_records::open(file).replace_owned(source, hunter({}, std::nullopt));
        owned.set_file(file);
        QVERIFY(locked().empty());
        user_data::owned_records::open(file).replace_owned(source, hunter({}, user_data::hunter_progress({"Iron Ore"}, 4)));
        QVERIFY(owned.reload());
        // the closed card has the icons of the pieces
        const std::map<QString, int> closed{{"Fatalis Hide Z", 1}, {"Fatalis Claw Z", 1}, {"Fatalis Spine Z", 1}, {"Fatalis Feet Z", 1}};
        QCOMPARE(locked(), closed);
        card->toggle();
        const int jewels = static_cast<int>(card->findChildren<QToolButton*>("leave_out_decoration").size());
        QVERIFY(jewels > 0);
        QCOMPARE(locked(), (std::map<QString, int>{{"Fatalis Hide Z", 2}, {"Fatalis Claw Z", 2}, {"Fatalis Spine Z", 2}, {"Fatalis Feet Z", 2}, {"Fierce Jewel", jewels}}));
        for (const QLabel* lock : card->findChildren<QLabel*>("lock_mark")) {
            QVERIFY(lock->parentWidget()->rect().contains(lock->geometry()));
        }
        // what the hunter has is not locked
        QVERIFY(owned.set_decoration("Fierce Jewel", 5));
        QCOMPARE(locked().count("Fierce Jewel"), std::size_t{0});
    }

    // the Have box of a card is the box of the Owned tab
    void card_have_reaches_owned_page() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned_page page(&owned);
        open_owned_page(page, directory);
        QCOMPARE(owned_names(page, 2), QStringList{"Fatalis Head Z"});
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        const auto have_box = [&](const QString& name) -> QCheckBox* {
            for (QCheckBox* box : card->findChildren<QCheckBox*>()) {
                if (box->accessibleName() == "Have " + name) {
                    return box;
                }
            }
            return nullptr;
        };
        QVERIFY(have_box("Fatalis Head Z") != nullptr && have_box("Fatalis Head Z")->isChecked());
        QCheckBox* hide = have_box("Fatalis Hide Z");
        QVERIFY(hide != nullptr && !hide->isChecked());
        hide->click();
        settle();
        QCOMPARE(card->findChildren<QCheckBox*>().size(), qsizetype{6});
        QVERIFY2(card->cost_text().contains("pieces " + money(222220 - 55555)), qPrintable(card->cost_text()));
        QStringList shown = owned_names(page, 2);
        shown.sort();
        QCOMPARE(shown, (QStringList{"Fatalis Head Z", "Fatalis Hide Z"}));
        QVERIFY(have_box("Fatalis Hide Z") != nullptr && have_box("Fatalis Hide Z")->isChecked());
    }

    // without a user file the box cannot hold and goes back
    void card_have_without_file_goes_back() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        have_box(*card, "Fatalis Hide Z")->click();
        settle();
        QVERIFY(have_box(*card, "Fatalis Hide Z") != nullptr && !have_box(*card, "Fatalis Hide Z")->isChecked());
        QVERIFY(card->cost_text().contains("pieces " + money(277775)));
    }

    // a count on the card is the count of the Owned tab
    void card_material_count_reaches_owned_page() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned_page page(&owned);
        open_owned_page(page, directory);
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        have_label* count = count_label(*card, "Firestone");
        QVERIFY2(count != nullptr, qPrintable(card->cost_text()));
        QSpinBox* box = open_count_box(*count);
        QVERIFY(box != nullptr && !box->isHidden() && box->minimum() == 0 && box->maximum() == HIGHEST_COUNT && box->value() == 0);
        // the box reads as the text it covers
        QCOMPARE(box->prefix(), QString("Firestone "));
        QCOMPARE(box->suffix(), QString("/18"));
        box->setValue(20);
        QTest::keyClick(box, Qt::Key_Return);
        settle();
        QCOMPARE(owned_row(page, 0, "Firestone").data(owned_model::count_role).toInt(), 20);
        QCOMPARE(owned_lines(owned.get()), (std::vector<std::string>{"armor 1 Fatalis Head Z 0", "decoration Fierce Jewel 2 0", "material Firestone 20"}));
        QVERIFY2(card->cost_text().contains("Firestone 20/18 ✓"), qPrintable(card->cost_text()));
        QVERIFY(card->findChild<QSpinBox*>("have_box") == nullptr);
    }

    // the money of the hunter stands beside the cost once a save told it, and follows the next reading
    void card_shows_the_hunters_money() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        settle();
        QCOMPARE(child<QLabel>(*card, "hunter_money")->text(), QString("—"));
        QCOMPARE(child<QLabel>(*card, "hunter_money")->property("tone").toString(), QString());
        QVERIFY2(!card->cost_text().contains("Money"), qPrintable(card->cost_text()));
        const auto* section = child<cost_section>(*card, "cost_section");
        QVERIFY(section->get_cost().has_value());
        const auto total = static_cast<int>(section->get_cost()->get_total_price());
        // as much as the set costs pays for it, one zenny less does not, 0 is money too
        for (const auto& [held, tone] : {std::pair(total, "good"), std::pair(total - 1, "bad"), std::pair(0, "bad")}) {
            QVERIFY(owned.write([held](user_data::owned_records& store) { store.set_money(held); }));
            settle();
            const auto* label = child<QLabel>(*card, "hunter_money");
            QCOMPARE(label->text(), money(static_cast<qulonglong>(held)));
            QCOMPARE(label->property("tone").toString(), QString(tone));
            QVERIFY2(card->cost_text().contains("· Money " + money(static_cast<qulonglong>(held))), qPrintable(card->cost_text()));
        }
    }

    // the money typed on a card is the money of the Owned tab, also before any reading
    void card_money_reaches_owned_page() {
        QTemporaryDir directory;
        owned_state owned;
        owned_page page(&owned);
        open_owned_page(page, directory);
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        card->show();
        QVERIFY(QTest::qWaitForWindowExposed(card.get()));
        for (const auto& [typed, tone] : {std::pair(9999999, "good"), std::pair(5, "bad")}) {
            QTest::mouseClick(child<QLabel>(*card, "hunter_money"), Qt::LeftButton);
            auto* box = child<QSpinBox>(*card, "money_box");
            QTest::keyClicks(box, QString::number(typed));
            QTest::keyClick(box, Qt::Key_Return);
            settle();
            QVERIFY(card->findChild<QSpinBox*>("money_box") == nullptr);
            QCOMPARE(owned.get().get_money(), std::optional<int>(typed));
            QCOMPARE(child<QLabel>(*card, "hunter_money")->text(), money(static_cast<qulonglong>(typed)));
            QCOMPARE(child<QLabel>(*card, "hunter_money")->property("tone").toString(), QString(tone));
            QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(static_cast<qulonglong>(typed)));
        }
        // the click is the money's, the card stays open
        QVERIFY(child<cost_section>(*card, "cost_section")->isVisible());
    }

    // a click on something that takes no focus closes the box too and keeps the count, on the card and in Owned
    void click_beside_closes_the_box() {
        QTemporaryDir directory;
        owned_state owned;
        owned_page page(&owned);
        open_owned_page(page, directory);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        auto* label = child<QLabel>(page, "owned_money");
        auto* read_at = child<QLabel>(page, "read_at");
        QCOMPARE(read_at->focusPolicy(), Qt::NoFocus);
        QTest::mouseClick(label, Qt::LeftButton);
        QTest::mouseClick(read_at, Qt::LeftButton);
        settle();
        QVERIFY(page.findChild<QSpinBox*>("money_box") == nullptr);
        QCOMPARE(owned.get().get_money(), std::optional<int>());
        QTest::mouseClick(label, Qt::LeftButton);
        QTest::keyClicks(child<QSpinBox>(page, "money_box"), "70");
        QTest::mouseClick(read_at, Qt::LeftButton);
        settle();
        QVERIFY(page.findChild<QSpinBox*>("money_box") == nullptr);
        QCOMPARE(owned.get().get_money(), std::optional<int>(70));
        // the label right of its own box closes it too and does not open it again
        label->resize(label->width() + 200, label->height());
        QTest::mouseClick(label, Qt::LeftButton);
        QVERIFY(page.findChild<QSpinBox*>("money_box") != nullptr);
        QTest::mouseClick(label, Qt::LeftButton, {}, QPoint(label->width() - 2, label->height() / 2));
        settle();
        QVERIFY(page.findChild<QSpinBox*>("money_box") == nullptr);
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        card->show();
        QVERIFY(QTest::qWaitForWindowExposed(card.get()));
        open_count_box(*count_label(*card, "Firestone"))->setValue(20);
        QTest::mouseClick(child<QLabel>(*card, "cost_total"), Qt::LeftButton);
        settle();
        QVERIFY(card->findChild<QSpinBox*>("have_box") == nullptr);
        QCOMPARE(owned_lines(owned.get()), (std::vector<std::string>{"material Firestone 20", "money 70"}));
    }

    // money that pays only the known part of the price has no tone
    void card_with_an_unknown_price_has_no_good_money() {
        const user_data::loaded_game& game = *reference()->game;
        const data_structures::armor_costs& costs = game.get_armor_costs(false);
        const auto& records = game.get_data().get_armor_pieces();
        const auto head = std::ranges::find_if(records, [&costs](const data_structures::armor_piece_record& record) {
            const data_structures::armor_piece& piece = *record.get_piece();
            return piece.get_type() == data_structures::armor_piece_type::HELMET && record.is_male() && record.is_blademaster() && costs.knows(piece.get_id()) &&
                costs.ways_to_get(piece.get_id()).empty();
        });
        QVERIFY(head != records.end());
        const std::optional<data_structures::armor_set> set = sketch_set(head->get_piece()->get_name());
        QVERIFY(set.has_value());
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        QVERIFY(owned.write([](user_data::owned_records& store) { store.set_money(9999999); }));
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        settle();
        QVERIFY2(card->cost_text().contains(" + ?"), qPrintable(card->cost_text()));
        QCOMPARE(child<QLabel>(*card, "hunter_money")->property("tone").toString(), QString());
    }

    // the box covers its count and no other text of the card, beside it, above or below
    void count_box_covers_no_other_text() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        QWidget holder;
        auto* layout = new QVBoxLayout(&holder);
        set_card* card = sketch_card(*set, &exclusions, &owned).release();
        layout->addWidget(card);
        layout->addStretch(1);
        open_cost_table(*card);
        settle();
        holder.resize(980, 1400);
        holder.show();
        QCoreApplication::processEvents();
        const auto place = [&holder](const QWidget* widget) { return QRect(widget->mapTo(&holder, QPoint()), widget->size()); };
        for (const QString item : {"Firestone", "Fierce Jewel"}) {
            have_label* count = count_label(*card, item);
            QVERIFY(count != nullptr);
            const QRect covered = place(open_count_box(*count));
            QVERIFY2(covered.contains(place(count).topLeft()), qPrintable(item));
            // within the room of the count itself, so that no style or font makes it reach the next item
            QVERIFY2(covered.right() <= place(count).right(), qPrintable(QString("%1: %2 past %3").arg(item).arg(covered.right()).arg(place(count).right())));
            for (const QLabel* label : card->findChildren<QLabel*>()) {
                QVERIFY2(label == count || !label->isVisible() || label->text().isEmpty() || !covered.intersects(place(label)), qPrintable(item + " covers " + label->text()));
            }
            QTest::keyClick(card->findChild<QSpinBox*>("have_box"), Qt::Key_Escape);
            settle();
        }
    }

    // Enter on a count of the upgrade opens the box, as a click does
    void card_upgrade_count_opens_with_enter() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        have_label* count = count_label(*card, "Ryl Armor Sphere");
        QVERIFY2(count != nullptr, qPrintable(card->cost_text()));
        QTest::keyClick(count, Qt::Key_Return);
        auto* box = card->findChild<QSpinBox*>("have_box");
        QVERIFY(box != nullptr);
        box->setValue(4);
        QTest::keyClick(box, Qt::Key_Enter);
        settle();
        QVERIFY2(card->cost_text().contains("Ryl Armor Sphere 4/15"), qPrintable(card->cost_text()));
    }

    // the jewels in the equipment stay there, the box cannot go below them
    void card_decoration_count_keeps_the_attached() {
        QTemporaryDir directory;
        user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).set_decoration("Fierce Jewel", 1, 1);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        have_label* count = count_label(*card, "Fierce Jewel");
        QVERIFY(count != nullptr);
        QCOMPARE(count->text(), QString("2/5"));
        QSpinBox* box = open_count_box(*count);
        QVERIFY(box != nullptr && box->minimum() == 1 && box->value() == 2);
        QCOMPARE(box->prefix(), QString());
        QCOMPARE(box->suffix(), QString("/5"));
        box->setValue(4);
        QTest::keyClick(box, Qt::Key_Return);
        settle();
        QCOMPARE(owned_lines(owned.get()), std::vector<std::string>{"decoration Fierce Jewel 3 1"});
        QVERIFY(count_label(*card, "Fierce Jewel") != nullptr);
        QCOMPARE(count_label(*card, "Fierce Jewel")->text(), QString("4/5"));
    }

    // the materials of a row in the By piece table are counts of the Owned tab too
    void cost_table_material_count_reaches_owned() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        auto* table = card->findChild<cost_table*>("cost_table");
        QVERIFY(table != nullptr);
        have_label* count = count_label(*table, "Firestone");
        QVERIFY(count != nullptr);
        QSpinBox* box = open_count_box(*count);
        QVERIFY(box != nullptr);
        box->setValue(5);
        QTest::keyClick(box, Qt::Key_Return);
        settle();
        QCOMPARE(owned_lines(owned.get()), (std::vector<std::string>{"armor 1 Fatalis Head Z 0", "decoration Fierce Jewel 2 0", "material Firestone 5"}));
        QVERIFY2(card->cost_text().contains("Firestone 5/18"), qPrintable(card->cost_text()));
    }

    // Escape closes the box and keeps the count
    void card_count_escape_keeps_the_count() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        have_label* count = count_label(*card, "Firestone");
        QVERIFY(count != nullptr);
        QTest::keyClick(count, Qt::Key_Space);
        auto* box = card->findChild<QSpinBox*>("have_box");
        QVERIFY(box != nullptr);
        box->setValue(20);
        QTest::keyClick(box, Qt::Key_Escape);
        settle();
        QVERIFY(card->findChild<QSpinBox*>("have_box") == nullptr);
        QCOMPARE(owned_lines(owned.get()), (std::vector<std::string>{"armor 1 Fatalis Head Z 0", "decoration Fierce Jewel 2 0"}));
        QVERIFY(card->cost_text().contains("Firestone 0/18"));
    }

    // without a user file the count stays as it was
    void card_count_without_file_stays() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        card->toggle();
        have_label* count = count_label(*card, "Firestone");
        QVERIFY(count != nullptr);
        QSpinBox* box = open_count_box(*count);
        QVERIFY(box != nullptr);
        box->setValue(20);
        QTest::keyClick(box, Qt::Key_Return);
        settle();
        QVERIFY(owned.get().get_materials().empty());
        QVERIFY(count_label(*card, "Firestone") != nullptr);
        QCOMPARE(count_label(*card, "Firestone")->text(), QString("Firestone 0/18"));
    }

    // the materials of the weapon section are counts of the Owned tab too
    void weapon_section_count_reaches_owned() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_weapon_section(*card);
        auto* section = card->findChild<QWidget*>("weapon_section");
        QVERIFY(section != nullptr);
        have_label* count = count_label(*section, "Lunastra Horn");
        QVERIFY(count != nullptr);
        QSpinBox* box = open_count_box(*count);
        QVERIFY(box != nullptr);
        box->setValue(3);
        QTest::keyClick(box, Qt::Key_Return);
        settle();
        QCOMPARE(owned_lines(owned.get()), (std::vector<std::string>{"armor 1 Fatalis Head Z 0", "decoration Fierce Jewel 2 0", "material Lunastra Horn 3"}));
        auto* redrawn = card->findChild<weapon_section*>("weapon_section");
        QVERIFY(redrawn != nullptr);
        QVERIFY(card->is_open());
        QVERIFY2(redrawn->text().contains("Lunastra Horn 3/3 ✓"), qPrintable(redrawn->text()));
    }

    // a piece the costs do not know leaves the card open and says so
    void card_cost_of_unknown_piece() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> sketch = sketch_set();
        QVERIFY(sketch.has_value());
        const auto unknown = std::make_shared<data_structures::armor_piece>(999999, 1, "No Such Helm", 10, 0, 0, 0, 0, 0, 0, std::map<int, int>{});
        const data_structures::armor_set set(unknown, sketch->get_plate(), sketch->get_gauntlets(), sketch->get_waist(), sketch->get_leggings(), 0, 1);
        const std::unique_ptr<set_card> card = sketch_card(set, &exclusions, &owned);
        card->toggle();
        QCOMPARE(card->cost_text(), QString("Cost unknown"));
    }

    // level, price and defence of an upgrade each in a column of their own
    void cost_table_upgrade_columns() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        const auto* table = card->findChild<cost_table*>("cost_table");
        QVERIFY(table != nullptr);
        const auto* grid = qobject_cast<QGridLayout*>(table->layout());
        const auto text_at = [grid](const int row, const int column) {
            const QLayoutItem* item = grid->itemAtPosition(row, column);
            const auto* label = item != nullptr ? qobject_cast<QLabel*>(item->widget()) : nullptr;
            return label != nullptr ? label->text() : QString();
        };
        QCOMPARE(text_at(0, 5), QString("Level"));
        QCOMPARE(text_at(0, 6), QString("Price"));
        QCOMPARE(text_at(0, 7), QString("Defence"));
        int found = -1;
        for (int row = 1; row < grid->rowCount(); row++) {
            found = text_at(row, 1) == "Fatalis Hide Z" ? row : found;
        }
        QVERIFY(found > 0);
        const QString level = text_at(found, 5);
        const QString price = text_at(found, 6);
        const QString defence = text_at(found, 7);
        QVERIFY2(QRegularExpression("^0 → \\d+$").match(level).hasMatch(), qPrintable(level));
        QVERIFY2(price.endsWith("z") && price != "–", qPrintable(price));
        QVERIFY2(QRegularExpression("^\\d+ → \\d+$").match(defence).hasMatch(), qPrintable(defence));
        QVERIFY(qobject_cast<QLabel*>(grid->itemAtPosition(found, 6)->widget())->alignment() & Qt::AlignRight);
        const auto line = std::ranges::find_if(table->text_lines(), [](const QString& text) { return text.contains("Fatalis Hide Z"); });
        QVERIFY(line != table->text_lines().end());
        QVERIFY2(line->endsWith(level + " | " + price + " | " + defence), qPrintable(*line));
    }

    // a tick in the table would count the need of one row only; the level shows in Level
    void cost_table_marks_only_the_sum() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).set_material("HrdFatlisCrmHorn", 10);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        const QStringList lines = card->cost_text().split('\n');
        QVERIFY2(QRegularExpression("HrdFatlisCrmHorn 10/\\d+ ✓").match(lines.join('\n')).hasMatch(), qPrintable(card->cost_text()));
        int rows = 0;
        for (const QString& line : lines) {
            if (line.contains(" | ")) {
                rows++;
                QVERIFY2(!line.contains("✓"), qPrintable(line));
            }
            if (line.contains("Fatalis Hide Z") || line.contains("Fatalis Head Z")) {
                QVERIFY2(QRegularExpression("\\| 0 → \\d+ \\| ").match(line).hasMatch(), qPrintable(line));
            }
        }
        QCOMPARE(rows, 7);
    }

    // each material of a row on its own line with its icon, no tick, a rule between the rows
    void cost_table_lists_materials() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        // enough for the set, the summary ticks it and the rows do not
        user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).set_material("HrdFatlisCrmHorn", 10);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        open_cost_table(*card);
        card->resize(1400, 900);
        card->show();
        QCoreApplication::processEvents();
        const auto* table = card->findChild<QWidget*>("cost_table");
        QVERIFY(table != nullptr);
        const QList<QWidget*> cells = table->findChildren<QWidget*>("row_materials");
        QCOMPARE(cells.size(), 7);
        QCOMPARE(table->findChildren<QFrame*>("cost_table_rule").size(), 6);
        const auto* section = card->findChild<cost_section*>("cost_section");
        QVERIFY(section != nullptr && section->get_cost().has_value());
        const std::vector<user_data::cost_row>& rows = section->get_cost()->get_rows();
        QCOMPARE(rows.size(), std::size_t(7));
        int listed = 0;
        for (qsizetype line = 0; line < cells.size(); line++) {
            const QWidget* cell = cells.at(line);
            const std::vector<user_data::material_need>& needs = rows.at(static_cast<std::size_t>(line)).get_materials();
            const auto looks = std::ranges::count_if(needs, [](const user_data::material_need& need) { return reference()->game->item_look(need.get_item_id()).has_value(); });
            QList<QLabel*> texts;
            int icons = 0;
            for (QLabel* label : cell->findChildren<QLabel*>()) {
                if (dynamic_cast<ratio_label*>(label) == nullptr) {
                    texts.append(label);
                }
                else if (label->objectName() != "key_mark") {
                    icons++;
                }
            }
            if (texts.size() == 1 && texts.front()->text() == "–") {
                QCOMPARE(texts.front()->property("muted").toBool(), true);
                continue;
            }
            QCOMPARE(texts.size(), static_cast<qsizetype>(needs.size()));
            QCOMPARE(icons, static_cast<int>(looks));
            for (qsizetype index = 0; index < texts.size(); index++) {
                QVERIFY2(QRegularExpression("^.+ \\d+/\\d+$").match(texts.at(index)->text()).hasMatch(), qPrintable(texts.at(index)->text()));
                QVERIFY(!texts.at(index)->property("covered").toBool());
                if (index > 0) {
                    QVERIFY(texts.at(index)->mapTo(cell, QPoint()).y() > texts.at(index - 1)->mapTo(cell, QPoint()).y());
                }
            }
            listed += static_cast<int>(texts.size());
        }
        QVERIFY(listed >= 10);
    }

    // in a row the first line of every cell shares one middle, the combo box of Way included, and a row without materials is one line high
    void cost_table_rows_line_up() {
        QTemporaryDir directory;
        own_the_sketch_start(directory);
        owned_state some;
        some.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state nothing;
        exclusion_list exclusions;
        // Artisan Jewel has two recipes, so its row has a choice
        const std::optional<data_structures::armor_set> set = sketch_set("Fatalis Head Z", "Artisan Jewel");
        QVERIFY(set.has_value());
        int combos = 0;
        int empty = 0;
        for (owned_state* owned : {&nothing, &some}) {
            const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, owned);
            open_cost_table(*card);
            card->resize(1400, 900);
            card->show();
            QCoreApplication::processEvents();
            auto* table = card->findChild<QWidget*>("cost_table");
            QVERIFY(table != nullptr);
            auto* grid = qobject_cast<QGridLayout*>(table->layout());
            QVERIFY(grid != nullptr);
            for (int line = 1; line < grid->rowCount(); line++) {
                QLayoutItem* materials_item = grid->itemAtPosition(line, 4);
                if (materials_item == nullptr || materials_item->widget() == nullptr || materials_item->widget()->objectName() != "row_materials") {
                    continue;
                }
                const QWidget* materials = materials_item->widget();
                const QWidget* name = grid->itemAtPosition(line, 1)->widget();
                const QWidget* first = materials->layout()->itemAt(0)->widget();
                const int middle = name->geometry().center().y();
                QCOMPARE(name->y(), materials->y());
                for (const QWidget* other : {grid->itemAtPosition(line, 0)->widget(), grid->itemAtPosition(line, 2)->widget(), grid->itemAtPosition(line, 3)->widget(),
                                             grid->itemAtPosition(line, 5)->widget()}) {
                    QVERIFY2(std::abs(other->geometry().center().y() - middle) <= 1, qPrintable(QString("%1 in line %2").arg(other->metaObject()->className()).arg(line)));
                    if (const auto* label = qobject_cast<const QLabel*>(other)) {
                        QVERIFY2(label->alignment() & Qt::AlignVCenter, qPrintable(label->text()));
                    }
                }
                QVERIFY2(std::abs(first->mapTo(table, first->rect().center()).y() - middle) <= 1, qPrintable(QString("materials in line %1").arg(line)));
                if (qobject_cast<const QComboBox*>(grid->itemAtPosition(line, 2)->widget()) != nullptr) {
                    combos++;
                }
                if (materials->findChildren<QLabel*>().size() == 1 && materials->findChild<QLabel*>()->text() == "–") {
                    QCOMPARE(materials->height(), name->height());
                    empty++;
                }
            }
        }
        QVERIFY(combos > 0);
        QVERIFY(empty > 0);
    }

    void folded_card_has_no_cost() {
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const std::unique_ptr<set_card> card = sketch_card(*set, &exclusions, &owned);
        QVERIFY(card->cost_text().isEmpty());
        card->toggle();
        QVERIFY(!card->cost_text().isEmpty());
        card->toggle();
        QVERIFY(card->cost_text().isEmpty());
    }

    // an owned change on a hidden body is drawn when it opens again
    void set_body_catches_up_when_opened() {
        QTemporaryDir directory;
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const card_set content(*set, {}, "Knockout Dragonsword", true, true, reference()->game->get_weapons().find("Knockout Dragonsword")->get_id(), {});
        set_body body(content, reference()->game, reference()->icons, nullptr, &owned, nullptr, nullptr);
        body.hide();
        QVERIFY2(body.cost_text().contains("pieces " + money(277775)), qPrintable(body.cost_text()));
        QVERIFY(owned.set_armor(std::to_underlying(set->get_plate()->get_type()) + 1, "Fatalis Hide Z", true));
        settle();
        QVERIFY2(body.cost_text().contains("pieces " + money(277775)), qPrintable(body.cost_text()));
        body.show();
        body.catch_up();
        settle();
        QVERIFY2(body.cost_text().contains("pieces " + money(222220)), qPrintable(body.cost_text()));
    }

    // the rows of Leave Out have the icons of the Owned tab, also the left out ones
    void leave_out_rows_have_game_icons() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        owned_page owned;
        open_owned_page(owned, directory);
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(user_data::choices_of(*found->game));
        page.set_game(found->game, found->icons);
        const auto image = [](const QIcon& icon) { return icon.pixmap(QSize(16, 16), 1.0).toImage().convertToFormat(QImage::Format_ARGB32); };
        for (const auto& [picker_name, kind, item] : {std::tuple<const char*, int, QString>("excluded_pieces", 2, "Fatalis Head Z"),
                                                     {"excluded_decorations", 1, "Fierce Jewel"}, {"excluded_materials", 0, "Firestone"}}) {
            own(owned, kind, {item});
            const QImage expected = image(owned_row(owned, kind, item).data(Qt::DecorationRole).value<QIcon>());
            QVERIFY(has_drawn_pixels(expected));
            const auto* picker = child<exclusion_picker>(page, picker_name);
            const QList<QListWidgetItem*> rows = child<QListWidget>(*picker, "names")->findItems(item, Qt::MatchExactly);
            QCOMPARE(rows.size(), qsizetype{1});
            QVERIFY2(image(rows.front()->icon()) == expected, picker_name);
            rows.front()->setCheckState(Qt::Checked);
            auto* left_out = child<QListWidget>(*picker, "left_out");
            QCOMPARE(left_out->count(), 1);
            QVERIFY2(image(left_out->item(0)->icon()) == expected, picker_name);
        }
        // without game data no row has an icon
        page.set_game(nullptr, game_icons::none());
        auto* pieces = child<QListWidget>(*child<exclusion_picker>(page, "excluded_pieces"), "names");
        QVERIFY(pieces->item(0)->icon().isNull());
        QVERIFY(child<QListWidget>(*child<exclusion_picker>(page, "excluded_pieces"), "left_out")->item(0)->icon().isNull());
    }

    // a skill has the icon of its decorations, one that only armor gives the armor in the colour of its rarity
    void skill_picker_rows_have_icons() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(user_data::choices_of(*found->game));
        form.set_skill_icons(std::make_shared<const skill_icons>(found->game.get(), found->icons));
        const auto image = [](const QIcon& icon) { return icon.pixmap(QSize(16, 16), 1.0).toImage().convertToFormat(QImage::Format_ARGB32); };
        const auto* names = child<QListWidget>(*child<name_picker>(form, "skill_picker"), "names");
        const auto shown = [&](const char* name) {
            const QList<QListWidgetItem*> rows = names->findItems(name, Qt::MatchExactly);
            return rows.size() == 1 ? image(rows.front()->icon()) : QImage();
        };
        const auto jewel = [&](const char* name) {
            const auto one = std::ranges::find(found->game->get_data().get_decorations(), std::string(name), &data_structures::decoration::get_name);
            const QColor colour = QColor::fromRgb(static_cast<QRgb>(found->game->decoration_colour_of(one->get_id()).value()));
            return found->icons->decoration(colour, 16, 1.0).toImage().convertToFormat(QImage::Format_ARGB32);
        };
        QCOMPARE(shown("Attack Up (Small)"), jewel("Attack Jewel"));
        QCOMPARE(shown("Attack Up (Large)"), jewel("Attack Jewel"));
        QCOMPARE(shown("Sharpening Skl Inc"), jewel("Grinder Jewel"));
        QVERIFY(jewel("Attack Jewel") != jewel("Grinder Jewel"));
        const QImage armor = found->icons->piece(data_structures::armor_piece_type::PLATE, rarity_color(10), 16, 1.0).toImage().convertToFormat(QImage::Format_ARGB32);
        for (const char* name : {"Emboldened", "Fiery Protection", "Frosty Protection", "Metallic Protection", "Self-Defense", "Stellar Hunter", "Straight & True"}) {
            QVERIFY2(shown(name) == armor, name);
        }
        QVERIFY(names->count() > 100);
        int with_jewel = 0;
        for (int row = 0; row < names->count(); row++) {
            const QImage icon = image(names->item(row)->icon());
            QVERIFY2(has_drawn_pixels(icon), qPrintable(names->item(row)->text()));
            const int skill = found->game->get_data().thresholds_of_names({names->item(row)->text().toStdString()}).front().get_skill_id();
            // every decoration that raises the skill has its colour, one that lowers it may have another
            for (const data_structures::decoration& one : found->game->get_data().get_decorations()) {
                const auto points = one.get_skills_with_points().find(skill);
                if (points != one.get_skills_with_points().end() && points->second > 0) {
                    QVERIFY2(icon == jewel(one.get_name().c_str()), qPrintable(names->item(row)->text()));
                    with_jewel++;
                }
            }
        }
        QVERIFY(with_jewel > 100);
        // new choices keep the icons
        form.set_choices(user_data::choices_of(*found->game));
        QCOMPARE(shown("Attack Up (Small)"), jewel("Attack Jewel"));
    }

    // a check or a removal moves no list and changes no height
    void leave_out_lists_keep_their_place() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(user_data::choices_of(*found->game));
        page.resize(900, 600);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const auto* picker = child<exclusion_picker>(page, "excluded_pieces");
        auto* names = child<QListWidget>(*picker, "names");
        auto* left_out = child<QListWidget>(*picker, "left_out");
        const auto* tabs = child<QTabWidget>(page, "leave_out_kinds");
        // the left out list and its empty state share one place
        const QWidget* left_out_place = left_out->parentWidget();
        const QRect names_at = names->geometry();
        const QRect left_out_at = left_out_place->geometry();
        const QRect tabs_at = tabs->geometry();
        const auto in_place = [&] {
            QApplication::processEvents();
            return names->geometry() == names_at && left_out_place->geometry() == left_out_at && left_out->geometry() == left_out_place->rect() &&
                   tabs->geometry() == tabs_at;
        };
        for (int row = 0; row < 5; row++) {
            names->item(row)->setCheckState(Qt::Checked);
            QVERIFY(in_place());
        }
        QCOMPARE(exclusions.names(exclusion_kind::piece).size(), std::size_t(5));
        for (int removed = 0; removed < 2; removed++) {
            QTest::mouseClick(left_out->viewport(), Qt::LeftButton, {}, left_out->visualItemRect(left_out->item(0)).center());
            QVERIFY(in_place());
        }
        QCOMPARE(exclusions.names(exclusion_kind::piece).size(), std::size_t(3));
    }

    void reset_returns_the_default_leave_out() {
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(made_up_choices());
        auto* reset = child<QPushButton>(page, "reset_leave_out");
        QCOMPARE(reset->text(), QString("Reset"));
        // Reset shares the corner with the history
        QVERIFY(child<QTabWidget>(page, "leave_out_kinds")->cornerWidget(Qt::TopRightCorner)->isAncestorOf(reset));
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        exclusions.toggle(exclusion_kind::decoration, "Guts Jewel");
        exclusions.toggle(exclusion_kind::material, "Bone");
        QVERIFY(reset->isEnabled());
        reset->click();
        QVERIFY(exclusions.names(exclusion_kind::piece) == std::vector<std::string>({"Mail A"}));
        QVERIFY(exclusions.names(exclusion_kind::decoration).empty());
        QVERIFY(exclusions.names(exclusion_kind::material).empty());
        QVERIFY(!reset->isEnabled());
        exclusions.toggle(exclusion_kind::piece, "Mail A");
        QVERIFY(reset->isEnabled());
        exclusions.toggle(exclusion_kind::piece, "Mail A");
        QVERIFY(!reset->isEnabled());
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        exclusions.set_locked(true);
        QVERIFY(!reset->isEnabled());
    }

    void reset_is_written_as_the_current_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        {
            main_window window(files, settings);
            auto* exclusions = child<exclusion_list>(window, "exclusions");
            exclusions->toggle(exclusion_kind::piece, "Blast Piercing");
            exclusions->toggle(exclusion_kind::material, "Iron Ore");
            child<QPushButton>(window, "reset_leave_out")->click();
        }
        const main_window again(files, settings);
        const auto* exclusions = child<exclusion_list>(again, "exclusions");
        std::vector<std::string> pieces = exclusions->names(exclusion_kind::piece);
        std::ranges::sort(pieces);
        QVERIFY(pieces == TRAINING_PIERCINGS);
        QVERIFY(exclusions->names(exclusion_kind::material).empty());
    }

    void leave_out_summary_opens_the_tab() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        QCOMPARE(tabs->currentIndex(), 0);
        child<QPushButton>(window, "leave_out_summary")->click();
        QCOMPARE(tabs->currentWidget(), child<leave_out_page>(window, "leave_out_page"));
    }

    void leave_out_is_locked_while_searching() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        auto* exclusions = child<exclusion_list>(window, "exclusions");
        auto* page = child<leave_out_page>(window, "leave_out_page");
        QVERIFY(page->isEnabled());
        // a weak cut, this search would run for a long time
        window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        QVERIFY(!page->isEnabled());
        // the search took its own exclusions into the form
        const std::vector<std::string> before = exclusions->names(exclusion_kind::piece);
        exclusions->toggle(exclusion_kind::piece, "Kirin Piercing");
        QVERIFY(exclusions->names(exclusion_kind::piece) == before);
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(page->isEnabled(), 30000);
    }

    void progress_text_shows_while_searching() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        // a weak cut, this search would run for a long time
        window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        auto* text = child<QLabel>(window, "progress_text");
        QTRY_VERIFY_WITH_TIMEOUT(!text->isHidden() && text->text().contains(" s"), 10000);
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(text->isHidden(), 30000);
    }

    // minutes make the line long, it stays one line and takes no room from the window
    void progress_text_stays_on_one_line() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.resize(1000, 700);
        window.show();
        window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        auto* text = child<QLabel>(window, "progress_text");
        QTRY_VERIFY_WITH_TIMEOUT(!text->isHidden() && text->text().contains(" s"), 10000);
        const QSize before = window.size();
        text->setText("50% · 12 min 55 s · 12 min 55 s left");
        // the form gives way to the longer line a round of events later
        QTRY_VERIFY_WITH_TIMEOUT(text->width() >= text->fontMetrics().horizontalAdvance(text->text()), 1000);
        QVERIFY(text->sizeHint().height() < 2 * text->fontMetrics().height());
        QCOMPARE(window.size(), before);
        const auto* right = child<QTabWidget>(window, "right_tabs");
        QVERIFY(child<QPushButton>(window, "save_button")->geometry().right() <= right->geometry().right());
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(text->isHidden(), 30000);
    }

    void search_shows_the_sets_tab() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        auto* results = child<results_view>(window, "results");
        tabs->setCurrentWidget(child<owned_page>(window, "owned_page"));
        window.start_search(user_data::search_conditions({"Guts"}, true, true, 3, "", data_structures::exclusions(), 1000, 100));
        QCOMPARE(tabs->currentWidget(), results);
        QCOMPARE(tabs->tabText(tabs->indexOf(results)), QString("Sets"));
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 30000);
        const QString count = child<QLabel>(window, "result_summary")->text().section(' ', 0, 0);
        QCOMPARE(tabs->tabText(tabs->indexOf(results)), QString("Sets (%1)").arg(count));
    }

    void restart_offers_search_again() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        user_data::current_search::open(files.get_user_data()).save_current(user_data::search_conditions({"Guts"}, true, true, 3, "", data_structures::exclusions(), 1000, 100));
        main_window window(files, settings);
        auto* results = child<results_view>(window, "results");
        QCOMPARE(empty_title(*results, "results_empty"), QString("No sets yet"));
        QCOMPARE(empty_line(*results, "results_empty"), QString("Press Search to find them."));
        auto* action = results->findChild<QPushButton*>("empty_action");
        QVERIFY(action != nullptr && action->isVisibleTo(results));
        QCOMPARE(action->text(), QString("Search"));
        action->click();
        QTRY_VERIFY_WITH_TIMEOUT(!child<QLabel>(window, "result_summary")->text().isEmpty(), 30000);
    }

    void save_hidden_before_first_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        QVERIFY(child<QLineEdit>(window, "save_name")->isHidden());
        QVERIFY(child<QPushButton>(window, "save_button")->isHidden());
        QVERIFY(child<reason_line>(window, "save_reason")->isHidden());
    }

    void stopped_search_tells_why_it_cannot_be_saved() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        // a weak cut, this search would run for a long time
        window.show();
        window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        QVERIFY(!child<QPushButton>(window, "save_button")->isHidden());
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        QApplication::processEvents();
        const QPoint tabs_at = tabs->mapTo(&window, QPoint());
        child<QPushButton>(window, "stop_button")->click();
        auto* reason = child<reason_line>(window, "save_reason");
        QTRY_VERIFY_WITH_TIMEOUT(!reason->isHidden(), 30000);
        QCOMPARE(reason->findChild<QLabel*>("reason_sentence")->text(), QString("Only a finished search can be saved."));
        QVERIFY(!child<QPushButton>(window, "save_button")->isEnabled());
        QCOMPARE(tabs->currentWidget(), child<results_view>(window, "results"));
        // the reason stands in place of the name, which nothing saves, and does not move the tabs
        QVERIFY(child<QLineEdit>(window, "save_name")->isHidden());
        QApplication::processEvents();
        QCOMPARE(tabs->mapTo(&window, QPoint()), tabs_at);
    }

    void finished_search_hides_the_reason() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        child<QPushButton>(window, "stop_button")->click();
        auto* reason = child<reason_line>(window, "save_reason");
        QTRY_VERIFY_WITH_TIMEOUT(!reason->isHidden(), 30000);
        window.start_search(user_data::search_conditions({"Guts"}, true, true, 3, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(reason->isHidden());
        QVERIFY(!child<QLineEdit>(window, "save_name")->isHidden());
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 30000);
        QVERIFY(reason->isHidden());
        QCOMPARE(child<QPushButton>(window, "save_button")->text(), QString("Save Search"));
        QCOMPARE(child<QLineEdit>(window, "save_name")->placeholderText(), QString("Search name"));
    }

    void window_remembers_its_layout() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        QSize size;
        QList<int> sides;
        QList<int> skills;
        {
            main_window window(files, settings);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            // the offscreen screen is 800 wide, a restored window is fitted into it
            window.resize(760, 560);
            auto* main_splitter = child<QSplitter>(window, "main_splitter");
            main_splitter->setSizes({320, 440});
            auto* skills_splitter = child<QSplitter>(window, "skills_splitter");
            skills_splitter->setSizes({90, 300});
            // only a size the player chose is remembered
            Q_EMIT skills_splitter->splitterMoved(skills_splitter->sizes().at(0), 1);
            size = window.size();
            sides = main_splitter->sizes();
            skills = skills_splitter->sizes();
            window.close();
        }
        main_window again(files, settings);
        again.show();
        QVERIFY(QTest::qWaitForWindowExposed(&again));
        QCOMPARE(again.size(), size);
        QCOMPARE(child<QSplitter>(again, "main_splitter")->sizes(), sides);
        // the form is laid out once more after the window is there
        QTRY_COMPARE(child<QSplitter>(again, "skills_splitter")->sizes(), skills);
    }

    void bad_window_state_is_ignored() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        for (const char* key : {"window/geometry", "window/splitter", "window/skills_splitter"}) {
            settings.setValue(key, QByteArray("\x01\x02 not a state"));
        }
        main_window window(copied_game_data(directory), settings);
        QCOMPARE(window.size(), QSize(1280, 820));
        // the splitters keep the sizes of a first start and the diagram still fits the tree
        QTemporaryDir plain_directory;
        QSettings plain_settings(plain_directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window plain(copied_game_data(plain_directory), plain_settings);
        window.show();
        plain.show();
        QApplication::processEvents();
        QCOMPARE(child<QSplitter>(window, "main_splitter")->sizes(), child<QSplitter>(plain, "main_splitter")->sizes());
        QCOMPARE(child<QSplitter>(window, "skills_splitter")->sizes(), child<QSplitter>(plain, "skills_splitter")->sizes());
        QVERIFY(window.findChild<search_form*>()->skills_layout().isEmpty());
    }

    void search_needs_a_skill() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        QPushButton* search = form.findChild<QPushButton*>("search_button");
        QVERIFY(search != nullptr && !search->isEnabled());
        form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(search->isEnabled());
        QSignalSpy requested(&form, &search_form::search_requested);
        search->click();
        QCOMPARE(requested.count(), 1);
    }

    void form_keeps_the_highest_threshold_of_a_saved_search() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::search_conditions wanted({"Attack Up (Medium)", "Guts", "Attack Up (Small)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        QVERIFY(form.set_conditions(wanted).empty());
        QCOMPARE(form.conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Medium)", "Guts"}));
        const QListWidget* names = child<name_picker>(form, "skill_picker")->findChild<QListWidget*>("names");
        QVERIFY(!(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled));

        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const user_data::search_conditions saved({"Attack Up (Medium)", "Attack Up (Large)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        int id = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            id = store.save("2026-11-11T10:00:00Z", "Attack", saved, {});
        }
        main_window window(files, settings);
        window.open_saved(id);
        QCOMPARE(child<search_form>(window, "search_form")->conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)"}));
        const std::optional<user_data::search_conditions> current = user_data::current_search::open(files.get_user_data()).load_current();
        QVERIFY(current.has_value());
        QCOMPARE(current->wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)"}));
    }

    void cards_follow_the_result_order() {
        const reference_search* found = reference();
        QCOMPARE(found->sets.size(), std::size_t(100));
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show_sets(optional_sets(found->sets), {}, {}, found->game, found->icons, found->conditions);
        QCOMPARE(view.set_count(), std::size_t(100));
        const std::vector<QString> headers = view.shown_headers();
        QCOMPARE(headers.size(), std::size_t(100));
        for (size_t index = 0; index < headers.size(); index++) {
            QVERIFY2(headers.at(index).startsWith(QString::number(found->sets.at(index).get_final_defence() + 1) + " "), qPrintable(headers.at(index)));
        }
    }

    // coloured text on an open card takes the role colours of the application, though the card style changes the card's own palette
    void open_card_colours_come_from_the_application() {
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        const QPalette palette = low_contrast_dark_palette();
        QApplication::setPalette(palette);
        const reference_search* found = reference();
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show_sets(optional_sets(found->sets), {}, {}, found->game, found->icons, found->conditions);
        view.resize(980, 800);
        view.show();
        QCoreApplication::processEvents();
        set_card* card = view.findChildren<set_card*>().front();
        card->toggle();
        QCoreApplication::processEvents();
        int coloured = 0;
        for (QLabel* label : card->findChildren<QLabel*>()) {
            if (!label->property("tone").toString().isEmpty()) {
                coloured++;
                label->ensurePolished();
                const QString colour = label->palette().color(QPalette::WindowText).name();
                QVERIFY2(colour == good_colour(palette).name() || colour == bad_colour(palette).name(), qPrintable(label->text() + " " + colour));
            }
        }
        QVERIFY(coloured > 0);
    }

    void card_header_names_the_status() {
        const reference_search* found = reference();
        int with_penalties = 0;
        int with_torso_inc = 0;
        exclusion_list exclusions;
        for (const reference_search* search : {found, penalty_search()}) {
            for (const data_structures::armor_set& set : search->sets) {
                const user_data::set_overview overview = user_data::overview_of(set, search->conditions.wanted_thresholds());
                const QString header = card_of(*search, set, &exclusions)->header_text();
                QVERIFY2(!header.contains("No penalties"), qPrintable(header));
                with_penalties += overview.get_penalties().empty() ? 0 : 1;
                for (const std::string& name : search->conditions.wanted_thresholds()) {
                    QVERIFY2(header.contains(QString::fromStdString(name)), qPrintable(header));
                }
                for (const std::string& name : overview.get_penalties()) {
                    QVERIFY2(header.contains(QString::fromStdString(name)), qPrintable(header));
                }
                for (const std::string& name : overview.get_extras()) {
                    QVERIFY2(header.contains(QString::fromStdString(name)), qPrintable(header));
                }
                QCOMPARE(header.contains("Torso Inc"), overview.has_torso_inc());
                with_torso_inc += overview.has_torso_inc() ? 1 : 0;
                QVERIFY2(header.endsWith(decos_text(overview.get_decoration_count())), qPrintable(header));
            }
        }
        // both kinds of header were seen
        QCOMPARE(with_penalties, 36);
        QVERIFY(with_torso_inc > 0 && with_torso_inc < 200);
    }

    // the wanted skills first and grey, then the extra ones green, the penalties last and red; the open card has the same
    void card_colours_the_skills() {
        const reference_search* search = penalty_search();
        const auto set = std::ranges::find_if(search->sets, [&](const data_structures::armor_set& one) {
            const user_data::set_overview overview = user_data::overview_of(one, search->conditions.wanted_thresholds());
            return !overview.get_penalties().empty() && !overview.get_extras().empty();
        });
        QVERIFY(set != search->sets.end());
        const user_data::set_overview overview = user_data::overview_of(*set, search->conditions.wanted_thresholds());
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = card_of(*search, *set, &exclusions);
        // the page of the cards sets their style
        card->setStyleSheet(set_card::style_sheet());
        card->show();
        const auto chips_of = [](const QWidget* part) {
            QStringList out;
            for (const QLabel* label : part->findChildren<QLabel*>()) {
                if (const QString chip = label->property("chip").toString(); !chip.isEmpty()) {
                    out << chip + ":" + label->text();
                }
            }
            return out;
        };
        QStringList expected;
        for (const std::string& name : overview.get_wanted()) {
            expected << "wanted:" + QString::fromStdString(name);
        }
        QCOMPARE(expected, QStringList({"wanted:Attack Up (Large)"}));
        for (const std::string& name : overview.get_extras()) {
            expected << "extra:" + QString::fromStdString(name);
        }
        for (const std::string& name : overview.get_penalties()) {
            expected << "penalty:" + QString::fromStdString(name);
        }
        auto* header = card->findChild<QWidget*>("card_header");
        QCOMPARE(chips_of(header), expected);
        // the hue of the drawn ground tells the kinds apart
        for (const QLabel* label : header->findChildren<QLabel*>()) {
            const QString chip = label->property("chip").toString();
            if (chip.isEmpty()) {
                continue;
            }
            const QColor ground = const_cast<QLabel*>(label)->grab().toImage().pixelColor(5, label->height() / 2);
            const int green = ground.green() - std::max(ground.red(), ground.blue());
            const int red = ground.red() - std::max(ground.green(), ground.blue());
            QVERIFY2((chip == "extra") == (green > 8), qPrintable(chip + " " + ground.name()));
            QVERIFY2((chip == "penalty") == (red > 8), qPrintable(chip + " " + ground.name()));
        }
        QTest::mouseClick(header, Qt::LeftButton);
        QVERIFY(card->is_open());
        QCOMPARE(chips_of(card->findChild<set_body*>()), expected);
    }

    void card_opens_on_click() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = card_of(*found, found->sets.front(), &exclusions);
        card->show();
        QVERIFY(!card->is_open());
        QWidget* header = card->findChild<QWidget*>("card_header");
        QVERIFY(header != nullptr);
        QTest::mouseClick(header, Qt::LeftButton);
        QVERIFY(card->is_open());
        QTest::mouseClick(header, Qt::LeftButton);
        QVERIFY(!card->is_open());
    }

    void show_more_adds_cards() {
        const reference_search* found = reference();
        const std::vector<data_structures::armor_set> copies(450, found->sets.front());
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show();
        view.show_sets(optional_sets(copies), {}, {}, found->game, found->icons, found->conditions);
        QCOMPARE(view.set_count(), std::size_t(450));
        QCOMPARE(view.shown_headers().size(), std::size_t(200));
        QPushButton* more = view.findChild<QPushButton*>("show_more");
        QVERIFY(more != nullptr && more->isVisible());
        QTest::mouseClick(more, Qt::LeftButton);
        QCOMPARE(view.shown_headers().size(), std::size_t(400));
        QTest::mouseClick(more, Qt::LeftButton);
        QCOMPARE(view.shown_headers().size(), std::size_t(450));
        QVERIFY(!more->isVisible());
        // a new result starts again from the first cards
        view.show_sets(optional_sets(copies), {}, {}, found->game, found->icons, found->conditions);
        QCOMPARE(view.shown_headers().size(), std::size_t(200));
        QVERIFY(more->isVisible());
    }

    // the window hands an empty set when new game data fails to load, the shown sets keep the icons of their game
    void show_more_keeps_the_icons_of_the_shown_game() {
        const reference_search* found = reference();
        const std::vector<data_structures::armor_set> copies(250, found->sets.front());
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show();
        view.set_icons(found->icons);
        view.show_sets(optional_sets(copies), {}, {}, found->game, found->icons, found->conditions);
        view.set_icons(game_icons::none());
        QTest::mouseClick(view.findChild<QPushButton*>("show_more"), Qt::LeftButton);
        const QList<set_card*> cards = view.findChildren<set_card*>();
        QCOMPARE(cards.size(), 250);
        set_card* last = cards.back();
        last->toggle();
        QVERIFY(has_drawn_pixels(child<QLabel>(*last, "weapon_icon")->pixmap().toImage()));
    }

    // a search of a million sets would otherwise be held twice more
    void finished_result_is_shared_not_copied() {
        const reference_search* found = reference();
        user_data::live_results live(100);
        const auto result = std::make_shared<const search_logic::search_result>(user_data::run_search(found->conditions, *found->game, live));
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show_result(result, found->game, found->icons, found->conditions);
        QCOMPARE(view.set_count(), std::size_t(100));
        QCOMPARE(view.shown_headers().size(), std::size_t(100));
        QVERIFY(view.set_at(0) == &result->get_sets().front());
        QVERIFY(view.set_at(99) == &result->get_sets().back());
    }

    void torso_inc_card_shows_the_factor() {
        const reference_search* found = reference();
        const auto torso_inc = std::ranges::find_if(found->sets, [](const data_structures::armor_set& set) { return set.has_torso_inc(); });
        QVERIFY(torso_inc != found->sets.end());
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = card_of(*found, *torso_inc, &exclusions);
        QVERIFY(card->header_text().contains("Torso Inc"));
        const QString factor = QString("×%1").arg(torso_inc->get_torso_inc_factor());
        QVERIFY(!has_label(*card, factor));
        card->toggle();
        QVERIFY(has_label(*card, factor));
        // a set without Torso Inc shows no factor
        const std::unique_ptr<set_card> plain =
            card_of(*found, *std::ranges::find_if(found->sets, [](const data_structures::armor_set& set) { return !set.has_torso_inc(); }), &exclusions);
        plain->toggle();
        QVERIFY(!has_label(*plain, "×1"));
    }

    void card_leaves_out_a_piece() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = card_of(*found, found->sets.front(), &exclusions);
        card->show();
        QVERIFY(!badge_shown(*card));
        card->toggle();
        const QList<QToolButton*> buttons = card->findChildren<QToolButton*>("leave_out_piece");
        QCOMPARE(buttons.size(), 5);
        const std::string helmet = found->sets.front().get_helmet()->get_name();
        const QList<QLabel*> names = labels_reading(*card, QString::fromStdString(helmet));
        QCOMPARE(names.size(), 1);
        QVERIFY(!names.front()->font().strikeOut());
        QTest::mouseClick(buttons.front(), Qt::LeftButton);
        QVERIFY(exclusions.names(exclusion_kind::piece) == std::vector<std::string>({helmet}));
        QVERIFY(names.front()->font().strikeOut());
        QVERIFY(buttons.front()->isChecked());
        QVERIFY(!buttons.at(1)->isChecked());
        QVERIFY(badge_shown(*card));
        QTest::mouseClick(buttons.front(), Qt::LeftButton);
        QVERIFY(exclusions.names(exclusion_kind::piece).empty());
        QVERIFY(!names.front()->font().strikeOut());
        QVERIFY(!buttons.front()->isChecked());
        QVERIFY(!badge_shown(*card));
        // a card opened after the name was left out shows it at once
        exclusions.toggle(exclusion_kind::piece, helmet);
        const std::unique_ptr<set_card> later = card_of(*found, found->sets.front(), &exclusions);
        later->toggle();
        QVERIFY(labels_reading(*later, QString::fromStdString(helmet)).front()->font().strikeOut());
        QVERIFY(later->findChildren<QToolButton*>("leave_out_piece").front()->isChecked());
    }

    void card_leaves_out_every_copy_of_a_jewel() {
        const reference_search* found = reference();
        const std::map<int, data_structures::decoration>& lookup = found->game->get_decoration_lookup();
        // a set with the same jewel in two pieces
        const data_structures::armor_set* twice = nullptr;
        std::string jewel;
        for (const data_structures::armor_set& set : found->sets) {
            const user_data::decoration_placement placement = user_data::place_decorations(set, lookup);
            std::map<int, int> rows;
            for (const std::vector<int>& jewels : placement.get_containers()) {
                for (const int id : std::set<int>(jewels.begin(), jewels.end())) {
                    rows[id]++;
                }
            }
            const auto shared = std::ranges::find_if(rows, [](const std::pair<const int, int>& entry) { return entry.second > 1; });
            if (shared != rows.end()) {
                twice = &set;
                jewel = lookup.at(shared->first).get_name();
                break;
            }
        }
        QVERIFY(twice != nullptr);
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = card_of(*found, *twice, &exclusions);
        card->show();
        card->toggle();
        const QList<QLabel*> names = labels_reading(*card, QString::fromStdString(jewel));
        QVERIFY(names.size() > 1);
        QList<QToolButton*> buttons;
        for (QToolButton* button : card->findChildren<QToolButton*>("leave_out_decoration")) {
            if (button->accessibleName() == QString("Leave out %1").arg(QString::fromStdString(jewel))) {
                buttons.append(button);
            }
        }
        QCOMPARE(buttons.size(), names.size());
        QTest::mouseClick(buttons.back(), Qt::LeftButton);
        QVERIFY(exclusions.names(exclusion_kind::decoration) == std::vector<std::string>({jewel}));
        QVERIFY(exclusions.names(exclusion_kind::piece).empty());
        for (const QLabel* name : names) {
            QVERIFY(name->font().strikeOut());
        }
        for (const QToolButton* button : buttons) {
            QVERIFY(button->isChecked());
        }
        QVERIFY(badge_shown(*card));
    }

    void exclusion_shows_on_every_card() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show_sets(optional_sets(found->sets), {}, {}, found->game, found->icons, found->conditions);
        const QList<set_card*> cards = view.findChildren<set_card*>();
        QCOMPARE(cards.size(), 100);
        const std::string helmet = found->sets.front().get_helmet()->get_name();
        exclusions.toggle(exclusion_kind::piece, helmet);
        int with = 0;
        for (int index = 0; index < cards.size(); index++) {
            const bool has = found->sets.at(static_cast<std::size_t>(index)).get_helmet()->get_name() == helmet;
            QCOMPARE(badge_shown(*cards.at(index)), has);
            with += has ? 1 : 0;
        }
        QVERIFY(with > 0 && with < 100);
        exclusions.toggle(exclusion_kind::piece, helmet);
        QVERIFY(std::ranges::none_of(cards, [](const set_card* card) { return badge_shown(*card); }));
        // a jewel of the plate counts too, also the one of Torso Inc
        const auto torso_inc = std::ranges::find_if(found->sets, [](const data_structures::armor_set& set) {
            return set.has_torso_inc() && !set.get_plate_decorations().empty();
        });
        QVERIFY(torso_inc != found->sets.end());
        const int plate_jewel = torso_inc->get_plate_decorations().begin()->first;
        exclusions.toggle(exclusion_kind::decoration, found->game->get_decoration_lookup().at(plate_jewel).get_name());
        QVERIFY(badge_shown(*cards.at(static_cast<int>(torso_inc - found->sets.begin()))));
    }

    void card_buttons_wait_for_the_search() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        exclusions.set_locked(true);
        const std::unique_ptr<set_card> card = card_of(*found, found->sets.front(), &exclusions);
        card->show();
        card->toggle();
        const QList<QToolButton*> buttons = leave_out_buttons(*card);
        QVERIFY(buttons.size() > 5);
        QVERIFY(std::ranges::none_of(buttons, [](const QToolButton* button) { return button->isEnabled(); }));
        QTest::mouseClick(buttons.front(), Qt::LeftButton);
        QVERIFY(exclusions.names(exclusion_kind::piece).empty());
        exclusions.set_locked(false);
        QVERIFY(std::ranges::all_of(buttons, [](const QToolButton* button) { return button->isEnabled(); }));
        exclusions.set_locked(true);
        QVERIFY(std::ranges::none_of(buttons, [](const QToolButton* button) { return button->isEnabled(); }));
    }

    void cards_share_one_style_sheet() {
        const reference_search* found = reference();
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show_sets(optional_sets(found->sets), {}, {}, found->game, found->icons, found->conditions);
        const QList<set_card*> cards = view.findChildren<set_card*>();
        QCOMPARE(cards.size(), 100);
        cards.front()->toggle();
        QVERIFY(std::ranges::all_of(cards, [](const set_card* card) { return card->styleSheet().isEmpty(); }));
        QCOMPARE(cards.front()->parentWidget()->styleSheet(), set_card::style_sheet());
        QVERIFY(!set_card::style_sheet().isEmpty());
    }

    void results_stay_after_leaving_out() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        window.show();
        window.start_search(found->conditions);
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        const std::vector<std::string> texts = window.result_texts();
        set_card* first = child<results_view>(window, "results")->findChildren<set_card*>().front();
        first->toggle();
        QToolButton* button = first->findChildren<QToolButton*>("leave_out_piece").front();
        QTRY_VERIFY(button->isVisible() && button->width() > 0);
        // the open card settles over more than one layout pass, a scroll bar can appear, so the click waits until the button stays put
        QPoint settled(-1, -1);
        QTRY_VERIFY(std::exchange(settled, button->mapTo(&window, QPoint(0, 0))) == button->mapTo(&window, QPoint(0, 0)));
        QTest::mouseClick(button, Qt::LeftButton);
        const std::string helmet = found->sets.front().get_helmet()->get_name();
        const std::vector<std::string> left_out = child<exclusion_list>(window, "exclusions")->names(exclusion_kind::piece);
        QVERIFY2(left_out == std::vector<std::string>({helmet}), qPrintable(QString("%1 / %2").arg(left_out.size()).arg(QString::fromStdString(helmet))));
        QVERIFY(window.result_texts() == texts);
        child<QPushButton>(window, "save_button")->click();
        {
            const user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            const std::vector<user_data::search_summary> listed = store.list();
            QCOMPARE(listed.size(), std::size_t(1));
            QVERIFY(store.load(listed.front().get_id()).value().get_conditions() == found->conditions);
        }
        const user_data::search_conditions again = child<search_form>(window, "search_form")->conditions();
        QVERIFY(again.get_excluded().get_piece_names() == std::vector<std::string>({helmet}));
        window.start_search(again);
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        user_data::live_results live(100);
        std::vector<std::string> expected;
        for (const data_structures::armor_set& set : user_data::run_search(again, *found->game, live).get_sets()) {
            expected.push_back(set.to_string(found->game->get_decoration_lookup()));
        }
        QVERIFY(window.result_texts() == expected);
        QVERIFY(window.result_texts() != texts);
    }

    void reference_search_matches_the_command_line() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        QCOMPARE(window.current_page(), QString("search"));
        window.start_search(found->conditions);
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        search_logic::console_listener listener(std::cout);
        const search_logic::search_result expected =
            search_logic::search::find_solutions(search_logic::apply_exclusions(found->game->get_data(), found->game->get_recipes(), data_structures::exclusions()),
                                                 search_logic::search_request(search_logic::threshold_group::all_of(found->conditions.wanted_thresholds()),
                                                                              search_logic::hunter_class::gunner, search_logic::hunter_sex::male)
                                                     .with_weapon_decoration_slots(3),
                                                 0, listener);
        QCOMPARE(expected.get_sets().size(), std::size_t(100));
        QVERIFY(window.result_texts() == search_logic::set_texts(expected.get_sets(), found->game->get_data()));
        QCOMPARE(child<QLineEdit>(window, "save_name")->text(), QString("Guts, Abnormal Sts Atk Up, Focus, Bullet Limit"));
        QVERIFY2(label_text(window, "result_summary").startsWith("100 sets · "), qPrintable(label_text(window, "result_summary")));
    }

    void stopped_search_leaves_the_window_usable() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        window.start_search(found->conditions);
        QVERIFY(!child<QPushButton>(window, "search_button")->isEnabled());
        QVERIFY(child<QPushButton>(window, "stop_button")->isVisible());
        child<QPushButton>(window, "stop_button")->click();
        // the end of the search comes through the event loop, until then the list says what the click did
        QCOMPARE(label_text(window, "results_state"), QString("Stopping"));
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "search_button")->isEnabled(), 5000);
        QCOMPARE(label_text(window, "results_state"), QString("Stopped"));
        QVERIFY(!child<QPushButton>(window, "save_button")->isEnabled());
        QVERIFY(child<QProgressBar>(window, "progress")->isHidden());
    }

    void saved_search_survives_a_restart() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        std::vector<std::string> texts;
        {
            main_window window(files, settings);
            QCOMPARE(tab_text(window, "saved_searches_page"), QString("Searches (0)"));
            window.start_search(found->conditions);
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
            texts = window.result_texts();
            child<QLineEdit>(window, "save_name")->setText("Reference");
            child<QPushButton>(window, "save_button")->click();
            QVERIFY(!child<QPushButton>(window, "save_button")->isEnabled());
            QCOMPARE(tab_text(window, "saved_searches_page"), QString("Searches (1)"));
        }
        main_window again(files, settings);
        const saved_searches_page* page = child<saved_searches_page>(again, "saved_searches_page");
        QCOMPARE(page->cards().size(), std::size_t(1));
        search_card* card = page->cards().front();
        QCOMPARE(label_text(*card, "search_title"), QString("Reference"));
        auto* open = child<QPushButton>(*card, "search_open");
        QVERIFY(open->isEnabled());
        // the form is the search that was saved, Open does not ask
        open->click();
        QVERIFY(again.findChild<QMessageBox*>("open_question") == nullptr || again.findChild<QMessageBox*>("open_question")->isHidden());
        QCOMPARE(texts.size(), std::size_t(100));
        QVERIFY(again.result_texts() == texts);
        QVERIFY(child<search_form>(again, "search_form")->conditions() == found->conditions);
        QVERIFY(!child<QPushButton>(again, "save_button")->isEnabled());
        QVERIFY2(label_text(again, "result_summary").startsWith("100 sets · saved "), qPrintable(label_text(again, "result_summary")));
        card->toggle();
        child<QPushButton>(*card, "search_delete")->click();
        settle();
        QVERIFY(page->cards().empty());
        QCOMPARE(tab_text(again, "saved_searches_page"), QString("Searches (0)"));
    }

    void open_asks_when_the_form_is_not_saved() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
        main_window window(files, settings);
        window.show();
        auto* form = child<search_form>(window, "search_form");
        form->add_skills({"Guts"});
        const user_data::search_conditions typed = form->conditions();
        click_open(window, 0);
        auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question != nullptr);
        QTRY_VERIFY(question->isVisible());
        QCOMPARE(question->text(), QString("Open Attack? The current search is not saved and will be replaced."));
        question->button(QMessageBox::Cancel)->click();
        QTRY_VERIFY(question->isHidden());
        QVERIFY(form->conditions() == typed);
        click_open(window, 0);
        QTRY_VERIFY(question->isVisible());
        open_button_of(*question)->click();
        QTRY_VERIFY(question->isHidden());
        QCOMPARE(form->conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)"}));
    }

    // switched off skills are still the player's tree
    void open_asks_when_every_skill_is_off() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
        main_window window(files, settings);
        window.show();
        auto* form = child<search_form>(window, "search_form");
        const user_data::condition_group off("", std::nullopt, true, {user_data::condition_leaf("Guts", false)}, {});
        (void) form->set_conditions(user_data::search_conditions(off, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(form->conditions().wanted_thresholds().empty());
        click_open(window, 0);
        auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question != nullptr);
        QTRY_VERIFY(question->isVisible());
    }

    void open_does_not_ask_for_a_saved_form() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        int attack = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            attack = store.save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
            (void) store.save("2026-11-28T11:00:00Z", "Guts", user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100), {});
        }
        main_window window(files, settings);
        window.show();
        // the form keeps only the highest threshold of Attack, the saved search has both
        window.open_saved(attack);
        click_open(window, 0);
        settle();
        auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question == nullptr || question->isHidden());
        QCOMPARE(child<search_form>(window, "search_form")->conditions().wanted_thresholds(), std::vector<std::string>({"Guts"}));
    }

    // after a restart the form holds what the game data knows of a saved search, that is no search of its own
    void restart_does_not_ask_about_missing_names() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        int old = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            (void) store.save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
            old = store.save("2026-11-28T11:00:00Z", "Old", search_with_missing_names(), {});
        }
        {
            main_window window(files, settings);
            window.open_saved(old);
        }
        main_window window(files, settings);
        window.show();
        QCOMPARE(child<search_form>(window, "search_form")->conditions().wanted_thresholds(), std::vector<std::string>({"Guts"}));
        click_open(window, 1);
        settle();
        const auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question == nullptr || question->isHidden());
        QCOMPARE(child<search_form>(window, "search_form")->conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)"}));
    }

    void open_still_asks_about_an_unsaved_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        int old = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            (void) store.save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
            old = store.save("2026-11-28T11:00:00Z", "Old", search_with_missing_names(), {});
        }
        {
            main_window window(files, settings);
            window.open_saved(old);
            child<search_form>(window, "search_form")->add_skills({"Attack Up (Small)"});
        }
        main_window window(files, settings);
        window.show();
        click_open(window, 1);
        const auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question != nullptr);
        QTRY_VERIFY(question->isVisible());
    }

    // a search saved for a woman fills the form of a man whose save is read, with his sex
    void restart_does_not_ask_about_a_locked_sex() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        write_new_hunter(files);
        int female = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            (void) store.save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
            female = store.save("2026-11-28T11:00:00Z", "Guts",
                                user_data::search_conditions({"Guts"}, true, false, 0, "", data_structures::exclusions(), 1000, 100), {});
        }
        {
            main_window window(files, settings);
            window.open_saved(female);
        }
        main_window window(files, settings);
        window.show();
        QVERIFY(child<search_form>(window, "search_form")->conditions().is_male());
        click_open(window, 1);
        settle();
        const auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question == nullptr || question->isHidden());
    }

    void as_filled_matches_the_form() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        auto* form = child<search_form>(window, "search_form");
        const user_data::search_conditions gunner({"Guts"}, false, false, 2, "", data_structures::exclusions({"Leather Helm"}, {}, {}, 3, 8), 0, 50);
        const user_data::search_conditions armed({"Guts"}, true, true, 0, "Knockout Dragonsword", data_structures::exclusions(), 1000, 100);
        for (const std::optional<search_logic::hunter_sex> locked : {std::optional<search_logic::hunter_sex>(), std::optional(search_logic::hunter_sex::male)}) {
            for (const bool reach_known : {false, true}) {
                form->set_hunter_sex(locked);
                form->set_reach_known(reach_known);
                for (const user_data::search_conditions& wanted : {attack_search(), search_with_missing_names(), gunner, armed, gunner.with_only_reachable(true)}) {
                    const user_data::search_conditions filled = form->as_filled(wanted);
                    (void) form->set_conditions(wanted);
                    QVERIFY(form->conditions() == filled);
                }
            }
        }
    }

    // the form of an opened search without the names the game data lacks comes back by opening it again
    void open_does_not_ask_after_opening_a_search_with_missing_names() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        int missing = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            (void) store.save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
            missing = store.save("2026-11-28T11:00:00Z", "Old", user_data::search_conditions({"Guts", "Nope"}, true, true, 0, "", data_structures::exclusions(), 1000, 100), {});
        }
        main_window window(files, settings);
        window.show();
        window.open_saved(missing);
        QCOMPARE(child<search_form>(window, "search_form")->conditions().wanted_thresholds(), std::vector<std::string>({"Guts"}));
        // Attack is the second card, Old is newer
        click_open(window, 1);
        settle();
        auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question == nullptr || question->isHidden());
        QCOMPARE(child<search_form>(window, "search_form")->conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)"}));
        // a change after Open is the player's again
        child<search_form>(window, "search_form")->add_skills({"Guts"});
        click_open(window, 0);
        QTRY_VERIFY(question != nullptr && question->isVisible());
    }

    void open_does_not_ask_for_an_empty_form() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
        main_window window(files, settings);
        window.show();
        QVERIFY(child<search_form>(window, "search_form")->conditions().wanted_thresholds().empty());
        click_open(window, 0);
        settle();
        auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question == nullptr || question->isHidden());
        QCOMPARE(child<search_form>(window, "search_form")->conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)"}));
    }

    void open_switches_to_sets_and_clears_history() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
        main_window window(files, settings);
        window.show();
        auto* form = child<search_form>(window, "search_form");
        auto* exclusions = child<exclusion_list>(window, "exclusions");
        form->add_skills({"Guts"});
        exclusions->toggle(exclusion_kind::decoration, "Guts Jewel");
        QVERIFY(form->skills_history()->count() > 0);
        QVERIFY(exclusions->history()->count() > 0);
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        show_saved(window, "saved_searches_page");
        click_open(window, 0);
        auto* question = window.findChild<QMessageBox*>("open_question");
        QVERIFY(question != nullptr);
        QTRY_VERIFY(question->isVisible());
        open_button_of(*question)->click();
        QCOMPARE(form->skills_history()->count(), 0);
        QCOMPARE(exclusions->history()->count(), 0);
        QCOMPARE(tabs->currentWidget(), child<QWidget>(window, "results"));
    }

    void startup_has_no_history() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        {
            main_window window(files, settings);
            child<search_form>(window, "search_form")->add_skills({"Guts"});
            child<exclusion_list>(window, "exclusions")->toggle(exclusion_kind::decoration, "Guts Jewel");
        }
        main_window again(files, settings);
        auto* form = child<search_form>(again, "search_form");
        QCOMPARE(form->conditions().wanted_thresholds(), std::vector<std::string>({"Guts"}));
        QCOMPARE(form->skills_history()->count(), 0);
        QCOMPARE(child<exclusion_list>(again, "exclusions")->history()->count(), 0);
    }

    void history_waits_while_searching() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
        main_window window(files, settings);
        window.show();
        auto* open = child<QPushButton>(*child<saved_searches_page>(window, "saved_searches_page")->cards().front(), "search_open");
        QVERIFY(open->isEnabled());
        window.start_search(found->conditions);
        QVERIFY(!child<history_buttons>(window, "skills_history")->isEnabled());
        QVERIFY(!child<history_buttons>(window, "leave_out_history")->isEnabled());
        QVERIFY(!open->isEnabled());
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "search_button")->isEnabled(), 5000);
        QVERIFY(child<history_buttons>(window, "skills_history")->isEnabled());
        QVERIFY(child<history_buttons>(window, "leave_out_history")->isEnabled());
        QVERIFY(open->isEnabled());
    }

    void saved_searches_tab_counts() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            (void) store.save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
            (void) store.save("2026-11-28T11:00:00Z", "Again", attack_search(), {});
        }
        main_window window(files, settings);
        auto* tabs = child<QTabWidget>(window, "saved_tabs");
        const int index = tabs->indexOf(child<saved_searches_page>(window, "saved_searches_page"));
        QCOMPARE(index, tabs->indexOf(child<QWidget>(window, "saved_sets_page")) + 1);
        QVERIFY(tabs->isTabEnabled(index));
        QCOMPARE(tabs->tabText(index), QString("Searches (2)"));
        search_card* card = child<saved_searches_page>(window, "saved_searches_page")->cards().front();
        card->toggle();
        child<QPushButton>(*card, "search_delete")->click();
        settle();
        QCOMPARE(tabs->tabText(index), QString("Searches (1)"));
        QVERIFY(window.menuBar()->findChild<QMenu*>("searches_open") == nullptr);
    }

    void saved_tab_holds_sets_and_searches() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        const auto* tabs = child<QTabWidget>(window, "right_tabs");
        QCOMPARE(tabs->count(), 6);
        QCOMPARE(tabs->tabText(4), QString("Saved"));
        QCOMPARE(tabs->tabText(5), QString("Reference"));
        const auto* saved = child<QTabWidget>(window, "saved_tabs");
        QVERIFY(tabs->widget(4)->isAncestorOf(saved));
        QCOMPARE(saved->count(), 2);
        QCOMPARE(saved->tabText(saved->indexOf(child<QWidget>(window, "saved_sets_page"))), QString("Sets (0)"));
        QCOMPARE(saved->tabText(saved->indexOf(child<QWidget>(window, "saved_searches_page"))), QString("Searches (0)"));
        window.start_search(attack_search());
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        child<QPushButton>(window, "save_button")->click();
        QCOMPARE(saved->tabText(saved->indexOf(child<QWidget>(window, "saved_searches_page"))), QString("Searches (1)"));
    }

    // a long goal name is shortened, the progress on the right stays in sight
    void saved_set_card_fits() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const QString name = "Attack Up (Large) · Guts · Evasion +2 · Sharpness +1 · Earplugs · Health +50 · Speed Setup · Recoil Down +2";
        (void) user_data::goal_records::open(files.get_user_data())
            .add_goal("2026-11-21T12:00:00Z", name.toStdString(), user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {}));
        main_window window(files, settings);
        window.resize(1400, 900);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        show_saved(window, "saved_sets_page");
        QTest::qWait(300);
        QCOMPARE(window.width(), 1400);
        const auto* page = child<saved_sets_page>(window, "saved_sets_page");
        QCOMPARE(page->cards().size(), std::size_t(1));
        const auto* scroll = page->findChild<QScrollArea*>();
        QVERIFY(!scroll->horizontalScrollBar()->isVisible());
        const goal_card* card = page->cards().front();
        const auto* progress = child<QLabel>(*card, "goal_progress");
        QVERIFY(progress->mapTo(scroll->viewport(), QPoint(progress->width(), 0)).x() <= scroll->viewport()->width());
        const auto* title = child<QLabel>(*card, "goal_title");
        QCOMPARE(title->text(), name);
        QCOMPARE(title->toolTip(), name);
    }

    // the names are checked, the theme of the tests may have no pictures
    void standard_actions_have_theme_icons() {
        const test_icon_theme theme({"document-import", "application-exit", "help-about", "edit-find", "process-stop", "document-save", "document-open", "edit-delete",
                                     "edit-clear"});
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        {
            const std::filesystem::path store_file = files.get_user_data();
            user_data::saved_searches searches = user_data::saved_searches::open(store_file);
            user_data::goal_records goal_rows = user_data::goal_records::open(store_file);
            (void) searches.save("2026-11-28T10:00:00Z", "Attack", attack_search(), {});
            (void) goal_rows.add_goal("2026-11-21T12:00:00Z", "Goal", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {}));
        }
        main_window window(files, settings);
        const auto icon_of_action = [&window](const QString& text) {
            for (const QAction* menu : window.menuBar()->actions()) {
                for (const QAction* item : menu->menu()->actions()) {
                    if (item->text() == text) {
                        return item->icon().name();
                    }
                }
            }
            return QString("not found");
        };
        QCOMPARE(child<QAction>(window, "action_import_again")->icon().name(), QString("document-import"));
        QCOMPARE(child<QAction>(window, "action_import_other")->icon().name(), QString("document-import"));
        QCOMPARE(icon_of_action("Quit"), QString("application-exit"));
        QCOMPARE(icon_of_action("About MH Setsmith"), QString("help-about"));
        QCOMPARE(child<QPushButton>(window, "search_button")->icon().name(), QString("edit-find"));
        QCOMPARE(child<QPushButton>(window, "stop_button")->icon().name(), QString("process-stop"));
        QCOMPARE(child<QPushButton>(window, "save_button")->icon().name(), QString("document-save"));
        QCOMPARE(child<QPushButton>(window, "read_save")->icon().name(), QString("document-open"));
        QCOMPARE(child<QPushButton>(window, "owned_reset")->icon().name(), QString("edit-clear"));
        search_card* search = child<saved_searches_page>(window, "saved_searches_page")->cards().front();
        search->toggle();
        QCOMPARE(child<QPushButton>(*search, "search_open")->icon().name(), QString("document-open"));
        QCOMPARE(child<QPushButton>(*search, "search_delete")->icon().name(), QString("edit-delete"));
        goal_card* goal = child<saved_sets_page>(window, "saved_sets_page")->cards().front();
        goal->toggle();
        QCOMPARE(child<QPushButton>(*goal, "goal_delete")->icon().name(), QString("edit-delete"));
        QTemporaryDir goals_directory;
        goal_state goals;
        goals.set_file(to_path(goals_directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        owned_state owned;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, "", true, true, &exclusions, &owned, &goals);
        card.toggle();
        QCOMPARE(save_set(card)->icon().name(), QString("document-save"));
    }

    void window_title_names_the_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        QCOMPARE(window.windowTitle(), QString("MH Setsmith"));
        window.start_search({{"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100});
        QCOMPARE(window.windowTitle(), QString::fromUtf8("Guts — MH Setsmith"));
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "search_button")->isEnabled(), 5000);
    }

    // the sets of the search before the import are no longer shown, so they cannot be saved
    void import_again_forgets_the_shown_search() {
        const QString iso = qEnvironmentVariable("SETSMITH_ISO");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings, nullptr, quick_import());
        window.start_search(attack_search());
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        window.start_import(iso);
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        QCOMPARE(empty_title(window, "results_empty"), QString("No sets yet"));
        QVERIFY(!child<QPushButton>(window, "save_button")->isEnabled());
        QCOMPARE(label_text(window, "result_summary"), QString());
        QCOMPARE(tab_text(window, "results"), QString("Sets"));
        QCOMPARE(window.windowTitle(), QString("MH Setsmith"));
    }

    // a stored search the form refuses is not searched from the empty state either
    void empty_state_search_follows_the_form() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        user_data::current_search::open(files.get_user_data())
            .save_current(user_data::search_conditions(std::vector<std::string>{}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        main_window window(files, settings);
        QCOMPARE(empty_title(window, "results_empty"), QString("No sets yet"));
        QVERIFY(!child<QPushButton>(window, "search_button")->isEnabled());
        child<QPushButton>(*child<empty_state>(window, "results_empty"), "empty_action")->click();
        QVERIFY(!child<QPushButton>(window, "stop_button")->isEnabled() || child<QPushButton>(window, "stop_button")->isHidden());
        QCOMPARE(empty_title(window, "results_empty"), QString("No sets yet"));
    }

    void welcome_page_has_the_plain_title() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        window.start_search({{"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100});
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "search_button")->isEnabled(), 5000);
        QVERIFY(window.windowTitle() != QString("MH Setsmith"));
        QVERIFY(QFile::remove(to_qstring(files.get_game_data())));
        window.start_import(directory.filePath("none.iso"));
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("welcome"), 300000);
        QCOMPARE(window.windowTitle(), QString("MH Setsmith"));
    }

    void missing_names_are_left_out_of_the_form() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        int id = 0;
        {
            const user_data::saved_set real = user_data::saved_set_of(found->sets.front(), found->game->get_data());
            std::array<std::string, 5> pieces = real.get_pieces();
            pieces.at(0) = "Gone Helm";
            const user_data::saved_set gone(pieces, real.get_weapon_decoration_slots(), real.get_equipped_decorations(), real.get_plate_decorations(), real.get_free_1_slots(),
                                            real.get_free_2_slots(), real.get_free_3_slots(), real.get_free_plate_slots(), real.get_reached_thresholds());
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            id = store.save("2026-11-09T10:00:00Z", "Old", user_data::search_conditions({"Guts", "Nope"}, false, true, 3, "", data_structures::exclusions(), 1000, 100),
                            {gone});
        }
        main_window window(files, settings);
        window.open_saved(id);
        const QString notice = label_text(window, "missing_notice");
        QVERIFY2(notice.contains("Nope") && notice.contains("Gone Helm"), qPrintable(notice));
        QVERIFY(child<search_form>(window, "search_form")->conditions().wanted_thresholds() == std::vector<std::string>{"Guts"});
        QVERIFY(child<QPushButton>(window, "search_button")->isEnabled());
        child<QPushButton>(window, "search_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        QVERIFY(!window.result_texts().empty());
    }

    void import_is_disabled_while_searching() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.start_search(found->conditions);
        QVERIFY(!child<QAction>(window, "action_import_again")->isEnabled());
        QVERIFY(!child<QAction>(window, "action_import_other")->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        QVERIFY(child<QAction>(window, "action_import_again")->isEnabled());
        QVERIFY(child<QAction>(window, "action_import_other")->isEnabled());
    }

    void closing_during_search_stops_it() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        auto* window = new main_window(copied_game_data(directory), settings);
        window->setAttribute(Qt::WA_DeleteOnClose);
        const QPointer<main_window> alive(window);
        window->show();
        // a weak cut, this search would run for a long time and gather many sets
        window->start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        QTest::qWait(2000);
        QElapsedTimer timer;
        timer.start();
        window->close();
        QVERIFY(!window->isVisible());
        QVERIFY2(timer.elapsed() < 200, qPrintable(QString::number(timer.elapsed())));
        // the window waits for the search and then closes
        QTRY_VERIFY_WITH_TIMEOUT(alive.isNull(), 120000);
    }

    // Qt ends the program only for an accepted close of a visible window, a hidden one would leave the process running
    void close_during_search_is_accepted() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        QCloseEvent event;
        QCoreApplication::sendEvent(&window, &event);
        QVERIFY(event.isAccepted());
        QVERIFY(window.isVisible());
    }

    void close_during_extra_is_accepted() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        window.start_extra(one_extra_threshold());
        QCloseEvent event;
        QCoreApplication::sendEvent(&window, &event);
        QVERIFY(event.isAccepted());
        // without the stop the run ends complete and the state counts the extra skills
        QTRY_COMPARE_WITH_TIMEOUT(child<QLabel>(window, "extra_state")->text(), QString("Stopped"), 3000);
    }

    void extra_button_follows_the_search_button() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.resize(420, 800);
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        auto* extra = child<QPushButton>(form, "extra_button");
        const auto* search = child<QPushButton>(form, "search_button");
        QCOMPARE(extra->text(), QString("Find Extra Skills"));
        QVERIFY(!extra->isEnabled());
        form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(extra->isEnabled());
        QCOMPARE(extra->geometry().top(), search->geometry().top());
        QVERIFY(extra->geometry().left() > search->geometry().left());
        QSignalSpy requested(&form, &search_form::extra_requested);
        extra->click();
        QCOMPARE(requested.count(), 1);
    }

    void extra_add_adds_once() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        extra_skills_page page;
        QObject::connect(&page, &extra_skills_page::combination_chosen, &form, &search_form::add_skills);
        page.resize(600, 400);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.show_running({"Guts"});
        QCOMPARE(child<QLabel>(page, "extra_for")->text(), QString("For: Guts"));
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}, {{"Attack Up (Small)"}, 240, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QCOMPARE(list->topLevelItemCount(), 2);
        QCOMPARE(list->topLevelItem(1)->text(0), QString("Attack Up (Small)"));
        QCOMPARE(list->topLevelItem(1)->text(1), QString("240"));
        QVERIFY(child<QLabel>(page, "extra_state")->text().startsWith("2 extra skills · "));
        const QRect list_at = list->geometry();
        for (int click = 0; click < 2; click++) {
            qobject_cast<QPushButton*>(list->itemWidget(list->topLevelItem(0), 4))->click();
            QApplication::processEvents();
            QVERIFY(form.conditions().wanted_thresholds() == std::vector<std::string>({"Guts", "Focus"}));
            QCOMPARE(list->geometry(), list_at);
            QCOMPARE(list->topLevelItem(0)->text(0), QString("Focus"));
        }
        page.show_finished(user_data::extra_result({}, {}, true, true), 0.5);
        QCOMPARE(child<QLabel>(page, "extra_state")->text(), QString("No extra skills"));
        page.show_finished(user_data::extra_result({}, {}, true, false), 0.5);
        QCOMPARE(child<QLabel>(page, "extra_state")->text(), QString("Stopped"));
    }

    void form_shows_the_players_tree_whole() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(child<search_form>(window, "search_form")->set_conditions(players_conditions()).empty());
        QApplication::processEvents();
        const auto* scroll = child<QScrollArea>(window, "diagram_scroll");
        QVERIFY(scroll->widget()->width() <= scroll->viewport()->width());
    }

    // at a first start the left part fits a tree of one group with the widest skill name, in the font the window has
    void form_shows_the_widest_group_whole() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto* scroll = child<QScrollArea>(window, "diagram_scroll");
        QVERIFY(child<search_form>(window, "search_form")->set_conditions(widest_group_conditions(files, scroll->widget()->font())).empty());
        QApplication::processEvents();
        QCOMPARE(scroll->widget()->findChildren<QFrame*>("diagram_leaf").size(), 5);
        QVERIFY(scroll->verticalScrollBar()->isVisible());
        QVERIFY(scroll->widget()->width() <= scroll->viewport()->width());
    }

    // a window closed before the import has not fitted its left part, so the next one still does
    void left_part_fits_after_a_start_on_the_welcome_page() {
        const QFont before = QApplication::font();
        const auto restore = qScopeGuard([&before] { QApplication::setFont(before); });
        QFont wide = before;
        wide.setPointSize(12);
        QApplication::setFont(wide);
        const auto sizes_of_first_start = [](const app_files& files, QSettings& settings) {
            main_window window(files, settings);
            window.show();
            (void) QTest::qWaitForWindowExposed(&window);
            QCoreApplication::processEvents();
            return child<QSplitter>(window, "main_splitter")->sizes();
        };
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        {
            main_window window(app_files::in(directory.filePath("empty")), settings);
            window.show();
            QCOMPARE(window.current_page(), QString("welcome"));
            QVERIFY(window.close());
        }
        // the stored window is only as wide as the screen of the tests
        settings.remove("window/geometry");
        const app_files files = copied_game_data(directory);
        QTemporaryDir fresh_directory;
        QSettings fresh(fresh_directory.filePath("settings.ini"), QSettings::IniFormat);
        const QList<int> fitted = sizes_of_first_start(files, fresh);
        QVERIFY2(fitted.at(0) > 600, qPrintable(QString::number(fitted.at(0))));
        QCOMPARE(sizes_of_first_start(files, settings), fitted);
    }

    // game data imported after the window opened fits the left part too
    void imported_game_shows_the_widest_group_whole() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        main_window window(files, settings, nullptr, quick_import());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(window.current_page(), QString("welcome"));
        window.start_import(qEnvironmentVariable("SETSMITH_ISO"));
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        const auto* scroll = child<QScrollArea>(window, "diagram_scroll");
        QVERIFY(child<search_form>(window, "search_form")->set_conditions(widest_group_conditions(files, scroll->widget()->font())).empty());
        QApplication::processEvents();
        QCOMPARE(scroll->widget()->findChildren<QFrame*>("diagram_leaf").size(), 5);
        QVERIFY(scroll->verticalScrollBar()->isVisible());
        QVERIFY(scroll->widget()->width() <= scroll->viewport()->width());
    }

    void many_branches_are_shown() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        window.start_search(one_of_three_groups(found->game->get_data(), 7));
        QTRY_VERIFY_WITH_TIMEOUT(notice_sentence(window, "run_notice").contains("2187 skill combinations, the search may be slow."), 300000);
        QCOMPARE(shown_notice(window, "run_notice")->kind(), notice_kind::info);
        // a closed message stays closed on the next ticks of the same search
        child<QToolButton>(*shown_notice(window, "run_notice"), "notice_close")->click();
        QTest::qWait(500);
        QVERIFY(shown_notice(window, "run_notice") == nullptr);
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "search_button")->isEnabled(), 300000);
        window.start_search(found->conditions);
        QVERIFY(!notice_sentence(window, "run_notice").contains("branches"));
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "search_button")->isEnabled(), 300000);
    }

    void extra_round_buttons_follow_the_state() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        auto* list = child<QTreeWidget>(window, "extra_list");
        auto* all = child<QPushButton>(window, "extra_next_all");
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        QVERIFY(list->topLevelItemCount() > 0);
        QVERIFY(all->isEnabled());
        QVERIFY(next_button(list, 0)->isEnabled());
        next_button(list, 0)->click();
        QVERIFY(!child<QPushButton>(window, "stop_button")->isHidden());
        QVERIFY(!all->isEnabled());
        QVERIFY(!next_button(list, 0)->isEnabled());
        wait_for_extra(window);
        QVERIFY(all->isEnabled());
        window.start_extra(few_pieces_attack());
        child<QPushButton>(window, "stop_button")->click();
        QCOMPARE(child<QLabel>(window, "extra_state")->text(), QString("Stopping"));
        wait_for_extra(window);
        QCOMPARE(child<QLabel>(window, "extra_state")->text(), QString("Stopped"));
        QVERIFY(!all->isEnabled());
        for (int row = 0; row < list->topLevelItemCount(); row++) {
            QVERIFY(!next_button(list, row)->isEnabled());
        }
    }

    void extra_next_round_keeps_the_form() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.resize(1400, 900);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* list = child<QTreeWidget>(window, "extra_list");
        auto* form = child<search_form>(window, "search_form");
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        const int singles = list->topLevelItemCount();
        QVERIFY(singles > 1);
        const QString first = list->topLevelItem(0)->text(0);
        qobject_cast<QPushButton*>(list->itemWidget(list->topLevelItem(0), 4))->click();
        const user_data::search_conditions chosen = form->conditions();
        QCOMPARE(chosen.wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)", first.toStdString()}));
        const QString extended = list->topLevelItem(1)->text(0);
        next_button(list, 1)->click();
        wait_for_extra(window);
        // every pair of the row is known now, the other rows still have some
        QVERIFY(!next_button(list, list->indexOfTopLevelItem(extra_row(list, extended)))->isEnabled());
        QVERIFY(next_button(list, list->indexOfTopLevelItem(extra_row(list, first)))->isEnabled());
        QVERIFY(form->conditions() == chosen);
        QCOMPARE(child<QLabel>(window, "extra_for")->text(), QString("For: Attack Up (Large)"));
        QVERIFY(list->topLevelItemCount() > singles);
        for (int row = 0; row < list->topLevelItemCount(); row++) {
            const qsizetype size = list->topLevelItem(row)->data(0, Qt::UserRole).toStringList().size();
            QVERIFY(size == 1 || size == 2);
        }
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        QCOMPARE(tabs->tabText(tabs->indexOf(child<extra_skills_page>(window, "extra_skills_page"))), QString("Extra Skills (%1)").arg(list->topLevelItemCount()));
    }

    void extra_next_round_after_stop_adds_no_twins() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        auto* list = child<QTreeWidget>(window, "extra_list");
        auto* all = child<QPushButton>(window, "extra_next_all");
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        const int singles = list->topLevelItemCount();
        all->click();
        // stopped once the first pairs are in the list
        QTRY_VERIFY_WITH_TIMEOUT(list->topLevelItemCount() > singles, 300000);
        child<QPushButton>(window, "stop_button")->click();
        wait_for_extra(window);
        QCOMPARE(child<QLabel>(window, "extra_state")->text(), QString("Stopped"));
        QVERIFY(all->isEnabled());
        all->click();
        wait_for_extra(window);
        const QStringList rows = extra_rows(list);
        QCOMPARE(QSet<QString>(rows.begin(), rows.end()).size(), rows.size());
        int pairs = 0;
        for (int row = 0; row < list->topLevelItemCount(); row++) {
            pairs += list->topLevelItem(row)->data(0, Qt::UserRole).toStringList().size() == 2 ? 1 : 0;
        }
        QVERIFY(pairs > 0);
    }

    void extra_page_shows_the_reference() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        auto* page = child<extra_skills_page>(window, "extra_skills_page");
        QCOMPARE(tabs->indexOf(page), 1);
        QCOMPARE(tabs->indexOf(child<leave_out_page>(window, "leave_out_page")), 2);
        QCOMPARE(tabs->tabText(1), QString("Extra Skills"));
        window.start_extra(reference_extra_conditions());
        QCOMPARE(tabs->currentWidget(), page);
        auto* form = child<search_form>(window, "search_form");
        QVERIFY(!form->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(form->isEnabled(), 300000);
        QCOMPARE(tabs->tabText(1), QString("Extra Skills (2)"));
        QCOMPARE(child<QLabel>(window, "extra_for")->text(), QString("For: Guts, Abnormal Sts Atk Up, Focus, Bullet Limit"));
        auto* list = child<QTreeWidget>(window, "extra_list");
        QCOMPARE(list->topLevelItemCount(), 2);
        QVERIFY(extra_row(list, "TerrainDamageHalf") != nullptr);
        QVERIFY(extra_row(list, "TerrainDamageNegate") != nullptr);
        QVERIFY(child<QLabel>(window, "extra_state")->text().startsWith("2 extra skills · "));
        // the summary belongs to the sets
        QVERIFY(child<QLabel>(window, "result_summary")->text().isEmpty());
        Q_EMIT page->combination_chosen({"TerrainDamageHalf"});
        Q_EMIT page->combination_chosen({"TerrainDamageHalf"});
        const std::vector<std::string> chosen = form->conditions().wanted_thresholds();
        QCOMPARE(std::ranges::count(chosen, std::string("TerrainDamageHalf")), 1);
        QCOMPARE(chosen.size(), std::size_t(5));
    }

    void extra_locks_the_form() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.start_extra(one_extra_threshold());
        auto* form = child<search_form>(window, "search_form");
        QVERIFY(!form->isEnabled());
        QVERIFY(!child<leave_out_page>(window, "leave_out_page")->isEnabled());
        auto* list = child<QTreeWidget>(window, "extra_list");
        // the list can be read, only adding waits
        QVERIFY(list->isEnabled());
        // at once, so that the run of a few seconds cannot end before the stop
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(form->isEnabled(), 30000);
        QCOMPARE(child<QLabel>(window, "extra_state")->text(), QString("Stopped"));
        QVERIFY(child<leave_out_page>(window, "leave_out_page")->isEnabled());
    }

    void extra_keeps_the_last_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        // every helmet of rarity 1 a male blademaster can wear is left out, as in nothing_to_search_is_complete
        const user_data::search_conditions nothing({"Guts"}, true, true, 0, "",
                                                   data_structures::exclusions({"Chain Helm", "Hunter's Cap", "Hunter's Helm", "Leather Helm", "Mafumofu Hood"}, {}, {}, 1, 1),
                                                   1000, 100);
        window.start_search(nothing);
        auto* save = child<QPushButton>(window, "save_button");
        QTRY_VERIFY_WITH_TIMEOUT(save->isEnabled(), 30000);
        const QString summary = child<QLabel>(window, "result_summary")->text();
        QVERIFY(summary.startsWith("0 sets · "));
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        auto* page = child<extra_skills_page>(window, "extra_skills_page");
        window.start_extra(nothing);
        QVERIFY(!save->isEnabled());
        QCOMPARE(child<QLabel>(window, "result_summary")->text(), summary);
        QTRY_COMPARE_WITH_TIMEOUT(child<QLabel>(window, "extra_state")->text(), QString("No sets found"), 30000);
        QCOMPARE(tabs->tabText(tabs->indexOf(page)), QString("Extra Skills (0)"));
        QCOMPARE(child<QLabel>(window, "result_summary")->text(), summary);
        QVERIFY(save->isEnabled());
    }

    void extra_without_base_sets_says_so() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        // every helmet of rarity 1 a male blademaster can wear is left out
        window.start_extra(user_data::search_conditions(
            {"Guts"}, true, true, 0, "", data_structures::exclusions({"Chain Helm", "Hunter's Cap", "Hunter's Helm", "Leather Helm", "Mafumofu Hood"}, {}, {}, 1, 1),
            1000, 100));
        QTRY_COMPARE_WITH_TIMEOUT(child<QLabel>(window, "extra_state")->text(), QString("No sets found"), 30000);
        QCOMPARE(child<QTreeWidget>(window, "extra_list")->topLevelItemCount(), 0);
    }

    void first_start_leaves_out_the_training_piercings() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const main_window window(copied_game_data(directory), settings);
        const auto* exclusions = child<exclusion_list>(window, "exclusions");
        std::vector<std::string> pieces = exclusions->names(exclusion_kind::piece);
        std::ranges::sort(pieces);
        QVERIFY(pieces == TRAINING_PIERCINGS);
        QVERIFY(exclusions->names(exclusion_kind::decoration).empty());
        QVERIFY(exclusions->names(exclusion_kind::material).empty());
    }

    void current_search_survives_a_restart() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const std::string jewel = user_data::choices_of(*found->game).get_decorations().front();
        std::optional<user_data::search_conditions> before;
        {
            main_window window(files, settings);
            auto* exclusions = child<exclusion_list>(window, "exclusions");
            exclusions->toggle(exclusion_kind::piece, "Kirin Piercing");
            exclusions->toggle(exclusion_kind::decoration, jewel);
            child<QSpinBox>(window, "max_solutions")->setValue(50);
            before = child<search_form>(window, "search_form")->conditions();
        }
        QCOMPARE(before->get_max_solutions(), std::uint32_t(50));
        QVERIFY(before->get_excluded().get_decoration_names() == std::vector<std::string>({jewel}));
        const main_window again(files, settings);
        QVERIFY(child<search_form>(again, "search_form")->conditions() == before.value());
        QVERIFY(!child<exclusion_list>(again, "exclusions")->contains(exclusion_kind::piece, "Kirin Piercing"));
    }

    void opening_twice_keeps_the_current_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        std::optional<user_data::search_conditions> first;
        {
            main_window window(files, settings);
            child<QSpinBox>(window, "max_solutions")->setValue(70);
            first = child<search_form>(window, "search_form")->conditions();
        }
        for (int time = 0; time < 2; time++) {
            const main_window window(files, settings);
            QVERIFY(child<search_form>(window, "search_form")->conditions() == first.value());
        }
    }

    void current_search_follows_an_opened_saved_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const user_data::search_conditions saved({"Guts"}, true, true, 0, "", data_structures::exclusions({"Kirin Piercing"}, {}, {}, 2, 9), 1000, 100);
        int id = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            id = store.save("2026-11-10T10:00:00Z", "Guts", saved, {});
        }
        {
            main_window window(files, settings);
            window.open_saved(id);
            QVERIFY(child<search_form>(window, "search_form")->conditions() == saved);
        }
        const main_window again(files, settings);
        QVERIFY(child<search_form>(again, "search_form")->conditions() == saved);
    }

    void current_search_reports_missing_names() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        {
            user_data::current_search store = user_data::current_search::open(files.get_user_data());
            store.save_current(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions({"No Such Piece", "Kirin Piercing"}, {}, {}, 1, 10),
                                                            1000, 100));
        }
        const main_window window(files, settings);
        QVERIFY2(label_text(window, "missing_notice").contains("No Such Piece"), qPrintable(label_text(window, "missing_notice")));
        QVERIFY(child<exclusion_list>(window, "exclusions")->names(exclusion_kind::piece) == std::vector<std::string>({"Kirin Piercing"}));
    }

    // the window does not write the current search on every keystroke, it waits a moment and writes once, and at the end
    void current_search_is_written_after_a_pause() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const auto current = [&files] { return user_data::current_search::open(files.get_user_data()).load_current(); };
        main_window window(files, settings);
        auto* max_solutions = child<QSpinBox>(window, "max_solutions");
        max_solutions->setValue(51);
        max_solutions->setValue(52);
        QVERIFY(!current().has_value());
        QTRY_VERIFY(current().has_value() && current()->get_max_solutions() == 52);
    }

    // a failed write of the current search stays in the notice when the search starts or a saved one opens
    void failed_current_save_is_shown() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        int id = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            id = store.save("2026-11-10T10:00:00Z", "Guts", found->conditions, {});
        }
        main_window window(files, settings);
        const QString user_file = to_qstring(files.get_user_data());
        QVERIFY(QFile::setPermissions(user_file, QFileDevice::ReadOwner));
        window.start_search(found->conditions);
        const QString after_start = notice_sentence(window, "data_notice");
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        window.open_saved(id);
        const QString after_open = notice_sentence(window, "data_notice");
        QFile::setPermissions(user_file, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QVERIFY2(after_start == "The saved data file cannot be written.", qPrintable(after_start));
        QVERIFY2(after_open == "The saved data file cannot be written.", qPrintable(after_open));
    }

    // an import does not hide an error of the user file from before it
    void import_keeps_a_data_error() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        write_text(directory.filePath("bad.iso"), "not an image of a disc");
        main_window window(files, settings);
        const QString user_file = to_qstring(files.get_user_data());
        QVERIFY(QFile::setPermissions(user_file, QFileDevice::ReadOwner));
        window.start_search(found->conditions);
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        QFile::setPermissions(user_file, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        window.start_import(directory.filePath("bad.iso"));
        QTRY_COMPARE(window.current_page(), QString("search"));
        QCOMPARE(notice_sentence(window, "data_notice"), QString("The saved data file cannot be written."));
    }

    // a write of the current search that works again ends its own error
    void current_save_error_clears_after_a_write() {
        const reference_search* found = reference();
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        const QString user_file = to_qstring(files.get_user_data());
        QVERIFY(QFile::setPermissions(user_file, QFileDevice::ReadOwner));
        window.start_search(found->conditions);
        const QString failed = notice_sentence(window, "data_notice");
        QFile::setPermissions(user_file, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QCOMPARE(failed, QString("The saved data file cannot be written."));
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        window.start_search(found->conditions);
        QVERIFY(notice_sentence(window, "data_notice").isEmpty());
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 300000);
    }

    void start_right_after_finished_starts() {
        const reference_search* found = reference();
        // short searches, so that many starts fall right after the end of the last one
        const user_data::search_conditions conditions({"Guts"}, true, true, 3, "", data_structures::exclusions(), 1000, 1);
        search_runner runner;
        int finished = 0;
        QObject::connect(&runner, &search_runner::finished, &runner, [&](const std::shared_ptr<const search_logic::search_result>& result) {
            QVERIFY(result != nullptr);
            finished++;
            if (finished < 30) {
                runner.start(found->game, conditions);
            }
        });
        runner.start(found->game, conditions);
        QTRY_COMPARE_WITH_TIMEOUT(finished, 30, 300000);
    }

    void start_during_a_search_starts_again() {
        const reference_search* found = reference();
        search_runner runner;
        std::vector<std::shared_ptr<const search_logic::search_result>> results;
        QObject::connect(&runner, &search_runner::finished, &runner,
                         [&results](const std::shared_ptr<const search_logic::search_result>& result) { results.push_back(result); });
        runner.start(found->game, user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
        runner.start(found->game, found->conditions);
        QTRY_COMPARE_WITH_TIMEOUT(results.size(), std::size_t(2), 300000);
        QVERIFY(results.front() != nullptr && !results.front()->is_complete());
        QVERIFY(results.back() != nullptr && results.back()->is_complete());
        QCOMPARE(results.back()->get_sets().size(), std::size_t(100));
    }

    void extra_runner_reports_the_reference() {
        const reference_search* found = reference();
        extra_runner runner;
        std::vector<std::shared_ptr<const user_data::extra_result>> results;
        QObject::connect(&runner, &extra_runner::finished, &runner,
                         [&results](const std::shared_ptr<const user_data::extra_result>& result) { results.push_back(result); });
        runner.start(found->game, reference_extra_conditions());
        QTRY_COMPARE_WITH_TIMEOUT(results.size(), std::size_t(1), 300000);
        QVERIFY(results.front() != nullptr && results.front()->is_complete());
        QCOMPARE(results.front()->get_found().size(), std::size_t(2));
        QCOMPARE(results.front()->get_found().front().get_skills(), std::vector<std::string>({"TerrainDamageHalf"}));
        QVERIFY((runner.progress()->progress() == std::pair<std::size_t, std::size_t>(144, 144)));
        QVERIFY(!runner.is_running());
    }

    void extra_start_during_a_run_starts_again() {
        const reference_search* found = reference();
        extra_runner runner;
        std::vector<std::shared_ptr<const user_data::extra_result>> results;
        QObject::connect(&runner, &extra_runner::finished, &runner,
                         [&results](const std::shared_ptr<const user_data::extra_result>& result) { results.push_back(result); });
        runner.start(found->game, user_data::search_conditions({"Attack Up (Large)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        runner.start(found->game, reference_extra_conditions());
        QTRY_COMPARE_WITH_TIMEOUT(results.size(), std::size_t(2), 300000);
        QVERIFY(results.front() != nullptr && !results.front()->is_complete());
        QVERIFY(results.back() != nullptr && results.back()->is_complete());
        QCOMPARE(results.back()->get_found().size(), std::size_t(2));
    }

    void extra_stop_ends_early() {
        const reference_search* found = reference();
        extra_runner runner;
        std::vector<std::shared_ptr<const user_data::extra_result>> results;
        QObject::connect(&runner, &extra_runner::finished, &runner,
                         [&results](const std::shared_ptr<const user_data::extra_result>& result) { results.push_back(result); });
        QVERIFY(runner.progress() == nullptr);
        runner.start(found->game, user_data::search_conditions({"Attack Up (Large)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        runner.stop();
        QTRY_COMPARE_WITH_TIMEOUT(results.size(), std::size_t(1), 300000);
        QVERIFY(results.front() != nullptr && !results.front()->is_complete());
    }

    // an extra skill the search asked for is green in both places, Save Set keeps it with the wanted ones
    void card_shows_the_extra_skill_in_green() {
        user_data::extra_progress progress;
        const user_data::extra_sets sets = user_data::find_extra_sets(one_extra_threshold(), *reference()->game, {"Guts"}, 0, progress);
        QVERIFY(sets.get_best().has_value());
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        exclusion_list exclusions;
        found_card card(*sets.get_best(), reference()->game, reference()->icons, sets.get_wanted(), "", true, true, &exclusions, nullptr, &goals, {"Guts"});
        const auto chip_of = [](const QWidget* part, const QString& skill) {
            for (const QLabel* label : part->findChildren<QLabel*>()) {
                if (label->text() == skill && !label->property("chip").toString().isEmpty()) {
                    return label->property("chip").toString();
                }
            }
            return QString();
        };
        card.toggle();
        for (const QWidget* part : {card.findChild<QWidget*>("card_header"), static_cast<QWidget*>(card.findChild<set_body*>())}) {
            QCOMPARE(chip_of(part, "Guts"), QString("extra"));
            QCOMPARE(chip_of(part, "Attack Up (Large)"), QString("wanted"));
        }
        save_set(card)->click();
        QCOMPARE(goals.get().size(), std::size_t(1));
        QCOMPARE(goals.get().front().get_content().get_desired_thresholds(), std::vector<std::string>({"Attack Up (Large)", "Guts"}));
    }

    void extra_sets_come_in_the_order_asked() {
        extra_sets_queue queue;
        std::vector<std::pair<int, std::shared_ptr<const user_data::extra_sets>>> results;
        QObject::connect(&queue, &extra_sets_queue::found, &queue,
                         [&results](const int ticket, const std::shared_ptr<const user_data::extra_sets>& sets) { results.emplace_back(ticket, sets); });
        QVERIFY(queue.is_idle());
        const std::vector<std::string> extras = {"Guts", "Earplug", "Focus"};
        std::vector<int> tickets;
        for (const std::string& extra : extras) {
            tickets.push_back(queue.request(reference()->game, one_extra_threshold(), {extra}, 0));
        }
        QVERIFY(!queue.is_idle());
        QTRY_COMPARE_WITH_TIMEOUT(results.size(), std::size_t(3), 300000);
        for (std::size_t index = 0; index < extras.size(); index++) {
            QCOMPARE(results.at(index).first, tickets.at(index));
            QVERIFY(results.at(index).second != nullptr);
            QCOMPARE(results.at(index).second->get_wanted(), std::vector<std::string>({"Attack Up (Large)", extras.at(index)}));
            QVERIFY(results.at(index).second->get_best().has_value());
        }
        QVERIFY(queue.is_idle());
    }

    // nothing of the time before clear is told, what is asked after it is
    void cleared_extra_sets_are_forgotten() {
        extra_sets_queue queue;
        std::vector<int> told;
        QObject::connect(&queue, &extra_sets_queue::found, &queue, [&told](const int ticket) { told.push_back(ticket); });
        queue.request(reference()->game, one_extra_threshold(), {"Guts"}, 0);
        queue.request(reference()->game, one_extra_threshold(), {"Earplug"}, 0);
        queue.clear();
        const int after = queue.request(reference()->game, one_extra_threshold(), {"Focus"}, 0);
        QTRY_VERIFY_WITH_TIMEOUT(queue.is_idle(), 300000);
        QCOMPARE(told, std::vector<int>({after}));
    }

    // a branch out of range throws on the worker, the next search still runs
    void failed_extra_sets_do_not_block_the_queue() {
        extra_sets_queue queue;
        std::vector<bool> found;
        QObject::connect(&queue, &extra_sets_queue::found, &queue,
                         [&found](int, const std::shared_ptr<const user_data::extra_sets>& sets) { found.push_back(sets != nullptr); });
        queue.request(reference()->game, one_extra_threshold(), {"Guts"}, 7);
        queue.request(reference()->game, one_extra_threshold(), {"Guts"}, 0);
        QTRY_COMPARE_WITH_TIMEOUT(found.size(), std::size_t(2), 300000);
        QCOMPARE(found, std::vector<bool>({false, true}));
    }

    // a queue going away in the middle of a search waits for it
    void extra_sets_queue_ends_during_a_search() {
        for (int run = 0; run < 5; run++) {
            extra_sets_queue queue;
            queue.request(reference()->game, one_extra_threshold(), {"Guts"}, 0);
            queue.request(reference()->game, one_extra_threshold(), {"Focus"}, 0);
        }
    }

    // Attack Up (Medium) and one of three sharpness skills; a button per branch that reaches the row, the best one first
    void extra_panel_chooses_a_branch() {
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Medium)"}},
                                              {{"Sharpening", 1, true, {{"Sharpness +1"}, {"Sharp Sword"}, {"Sharpening Skl Inc"}}, {}}});
        const user_data::search_conditions conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        user_data::extra_progress progress;
        const user_data::extra_result found = user_data::find_combinations(conditions, *reference()->game, {{"Guts"}, {"Attack Up (Large)"}, {"Carving Celebrity"}}, progress);
        exclusion_list exclusions;
        bool unreached = false;
        for (const user_data::extra_combination& row : found.get_found()) {
            extra_sets_queue queue;
            extra_sets_panel panel(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr), &queue, row, found.get_branch_names());
            panel.show();
            QList<QPushButton*> buttons = panel.findChildren<QPushButton*>("extra_branch");
            const auto reached = std::ranges::count_if(row.get_branch_defences(), [](const std::optional<int>& defence) { return defence.has_value(); });
            QCOMPARE(buttons.size(), reached);
            unreached = unreached || reached < 3;
            QVERIFY(panel.findChild<found_card*>() == nullptr);
            panel.search();
            QCOMPARE(child<QLabel>(panel, "extra_waiting")->isVisible(), true);
            QTRY_VERIFY_WITH_TIMEOUT(panel.findChild<found_card*>() != nullptr, 300000);
            QVERIFY(!child<QLabel>(panel, "extra_waiting")->isVisible());
            const auto shown_defence = [&panel] {
                for (const found_card* card : panel.findChildren<found_card*>()) {
                    if (card->isVisible()) {
                        return card->findChild<QLabel*>("defence")->text();
                    }
                }
                return QString();
            };
            // the first card is the one of the row, open at once
            QCOMPARE(shown_defence(), QString::number(row.get_best_defence() + 1));
            QVERIFY(panel.findChild<found_card*>()->is_open());
            for (QPushButton* button : buttons) {
                QVERIFY(button->isVisible());
                button->click();
                QTRY_COMPARE_WITH_TIMEOUT(shown_defence(), button->text().section(' ', -1), 300000);
                QCOMPARE(std::ranges::count_if(buttons, [](const QPushButton* one) { return one->isChecked(); }), 1);
                QVERIFY(button->isChecked());
            }
            // a known branch shows at once, on its old card
            const qsizetype cards = panel.findChildren<found_card*>().size();
            buttons.front()->click();
            QCOMPARE(shown_defence(), buttons.front()->text().section(' ', -1));
            QCOMPARE(panel.findChildren<found_card*>().size(), cards);
        }
        QVERIFY(unreached);
    }

    // every extra skill whose best set has a penalty, with and without a set that has none
    void extra_panel_offers_sets_without_penalties() {
        const user_data::search_conditions conditions = one_extra_threshold();
        int with_clean = 0;
        int without_clean = 0;
        int no_penalty = 0;
        exclusion_list exclusions;
        for (const std::string& extra : user_data::extra_candidates(conditions, *reference()->game)) {
            user_data::extra_progress progress;
            const user_data::extra_sets sets = user_data::find_extra_sets(conditions, *reference()->game, {extra}, 0, progress);
            if (!sets.get_best().has_value() || (!sets.has_penalties() && no_penalty > 0)) {
                continue;
            }
            const int best = sets.get_best()->get_final_defence();
            extra_sets_queue queue;
            extra_sets_panel panel(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr), &queue,
                                   user_data::extra_combination({extra}, best), {});
            panel.show();
            QVERIFY(panel.findChildren<QPushButton*>("extra_branch").isEmpty());
            panel.search();
            QTRY_VERIFY_WITH_TIMEOUT(panel.findChild<found_card*>() != nullptr, 300000);
            auto* any = child<QPushButton>(panel, "extra_any_penalties");
            auto* none = child<QPushButton>(panel, "extra_no_penalties");
            QCOMPARE(any->isVisible(), sets.has_penalties());
            QCOMPARE(none->isVisible(), sets.has_penalties());
            // green in the card, though the search asked for it
            const QList<QLabel*> labels = panel.findChild<found_card*>()->findChildren<QLabel*>();
            QVERIFY(std::ranges::any_of(labels, [&extra](const QLabel* label) {
                return label->text() == QString::fromStdString(extra) && label->property("chip").toString() == "extra";
            }));
            if (!sets.has_penalties()) {
                no_penalty++;
                continue;
            }
            QCOMPARE(any->text(), QString("Any %1").arg(best + 1));
            QVERIFY(any->isChecked());
            if (!sets.get_without_penalties().has_value()) {
                without_clean++;
                QVERIFY(!none->isEnabled());
                QCOMPARE(none->text(), QString("None"));
                continue;
            }
            with_clean++;
            const QString clean = QString::number(sets.get_without_penalties()->get_final_defence() + 1);
            QCOMPARE(none->text(), "None " + clean);
            none->click();
            QCOMPARE(panel.findChildren<found_card*>().size(), 2);
            for (const found_card* card : panel.findChildren<found_card*>()) {
                QCOMPARE(card->isVisible(), card->findChild<QLabel*>("defence")->text() == clean);
            }
        }
        QVERIFY(with_clean > 0 && without_clean > 0 && no_penalty > 0);
    }

    // a click opens the best set under the row, a second click folds it; several stay open
    void extra_row_opens_its_card() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.resize(1400, 900);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* list = child<QTreeWidget>(window, "extra_list");
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        QVERIFY(list->topLevelItemCount() > 2);
        const auto click = [list](const QTreeWidgetItem* row) {
            list->scrollToItem(row);
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(row).center());
        };
        const auto card_of_row = [list](const QTreeWidgetItem* row) {
            const QWidget* panel = list->itemWidget(row->child(0), 0);
            return panel == nullptr ? nullptr : panel->findChild<found_card*>();
        };
        const std::vector<QTreeWidgetItem*> rows = {list->topLevelItem(0), list->topLevelItem(1), list->topLevelItem(2)};
        for (QTreeWidgetItem* row : rows) {
            QVERIFY(!row->icon(0).isNull());
            click(row);
            QVERIFY(row->isExpanded());
        }
        for (const QTreeWidgetItem* row : rows) {
            QTRY_VERIFY_WITH_TIMEOUT(card_of_row(row) != nullptr, 300000);
            QCOMPARE(card_of_row(row)->findChild<QLabel*>("defence")->text(), row->text(1).section(' ', 0, 0));
            QVERIFY(card_of_row(row)->is_open());
            // its cards stand on the ground of the window, whatever the colour of the list
            QWidget* panel = list->itemWidget(row->child(0), 0);
            QCOMPARE(panel->grab().toImage().pixelColor(1, 1), QApplication::palette().color(QPalette::Window));
            QCOMPARE(panel->foregroundRole(), QPalette::WindowText);
        }
        // the row is as high as its panel needs, and follows it
        const auto fits = [list](const QTreeWidgetItem* row) {
            const QWidget* panel = list->itemWidget(row->child(0), 0);
            const int needed = panel->layout()->totalHeightForWidth(panel->width());
            // the widgets stand where the list draws their rows, also the button of the next row
            QTreeWidgetItem* next = list->itemBelow(row->child(0));
            const QWidget* add = next != nullptr && next->parent() == nullptr ? list->itemWidget(next, 4) : nullptr;
            return std::abs(list->visualItemRect(row->child(0)).height() - needed) <= 2 && panel->height() == list->visualItemRect(row->child(0)).height()
                && panel->y() == list->visualItemRect(row->child(0)).y() && (add == nullptr || std::abs(add->y() - list->visualItemRect(next).y()) <= 2);
        };
        for (const int width : {1280, 2200, 1400}) {
            window.resize(width, 900);
            QTRY_VERIFY(fits(rows.front()));
        }
        const int open_height =list->visualItemRect(rows.front()->child(0)).height();
        card_of_row(rows.front())->toggle();
        QTRY_VERIFY(list->visualItemRect(rows.front()->child(0)).height() < open_height / 2);
        card_of_row(rows.front())->toggle();
        QTRY_VERIFY(fits(rows.front()));
        // sorting keeps the cards at their rows
        const found_card* first = card_of_row(rows.front());
        list->sortByColumn(0, Qt::DescendingOrder);
        QCOMPARE(card_of_row(rows.front()), first);
        QVERIFY(rows.front()->isExpanded());
        // a round adds rows and leaves the open cards
        next_button(list, list->indexOfTopLevelItem(rows.at(1)))->click();
        wait_for_extra(window);
        QCOMPARE(card_of_row(rows.front()), first);
        click(rows.front());
        QVERIFY(!rows.front()->isExpanded());
        // opened again it is the same card
        click(rows.front());
        QCOMPARE(card_of_row(rows.front()), first);
    }

    // at the width the window starts with nothing is cut, neither in Sets nor under an extra skill
    void cards_fit_the_first_window() {
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Medium)"}},
                                              {{"Sharpening", 1, true, {{"Sharpness +1"}, {"Sharp Sword"}, {"Sharpening Skl Inc"}}, {}}});
        const user_data::search_conditions conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        const auto uncut = [](const QWidget* part) {
            for (const QLabel* label : part->findChildren<QLabel*>()) {
                if (label->isVisible() && dynamic_cast<const elided_label*>(label) == nullptr && !label->wordWrap() && label->width() < label->sizeHint().width()) {
                    qWarning() << label->text() << label->width() << label->sizeHint().width();
                    return false;
                }
            }
            return true;
        };
        exclusion_list exclusions;
        extra_skills_page page;
        page.resize(632, 700);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        user_data::extra_progress progress;
        const user_data::extra_result found = user_data::find_combinations(conditions, *reference()->game, {{"Damage Rec Speed +1"}}, progress);
        page.show_running("Attack Up (Medium), Sharpening");
        page.set_cards(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr));
        page.set_branch_names(found.get_branch_names());
        page.show_found(found.get_found());
        auto* list = child<QTreeWidget>(page, "extra_list");
        QTreeWidgetItem* row = list->topLevelItem(0);
        row->setExpanded(true);
        const QWidget* panel = list->itemWidget(row->child(0), 0);
        QTRY_VERIFY_WITH_TIMEOUT(panel->findChild<found_card*>() != nullptr, 300000);
        QTRY_COMPARE(panel->height(), panel->layout()->totalHeightForWidth(panel->width()));
        QCOMPARE(list->horizontalScrollBar()->maximum(), 0);
        QVERIFY(panel->minimumSizeHint().width() <= panel->width());
        QVERIFY(uncut(panel));
        const reference_search* search = penalty_search();
        results_view results(&exclusions);
        results.resize(632, 700);
        results.show();
        user_data::live_results live(100);
        results.show_result(std::make_shared<const search_logic::search_result>(user_data::run_search(conditions, *search->game, live)), search->game, search->icons, conditions);
        const auto* scroll = results.findChild<QScrollArea*>();
        const QList<set_card*> shown = results.findChildren<set_card*>();
        QVERIFY(!shown.isEmpty());
        for (set_card* card : shown) {
            card->toggle();
            QCoreApplication::processEvents();
            QCOMPARE(scroll->horizontalScrollBar()->maximum(), 0);
            QVERIFY(!card->is_open() || uncut(card));
            card->toggle();
        }
    }

    // None belongs to the branch it was chosen for, another branch starts with its best set
    void each_branch_starts_with_its_best_set() {
        // two skills whose best set has a penalty and which also have a set without
        const user_data::search_conditions attack = one_extra_threshold();
        std::vector<user_data::condition_leaf> both;
        for (const std::string& skill : user_data::extra_candidates(attack, *reference()->game)) {
            user_data::extra_progress progress;
            if (both.size() < 2 && user_data::find_extra_sets(attack, *reference()->game, {skill}, 0, progress).get_without_penalties().has_value()) {
                both.emplace_back(skill);
            }
        }
        QCOMPARE(both.size(), 2);
        const user_data::condition_group tree("", std::nullopt, true, {}, {{"One", 1, true, both, {}}});
        const user_data::search_conditions conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        user_data::extra_progress progress;
        const user_data::extra_result found = user_data::find_combinations(conditions, *reference()->game, {{"Attack Up (Large)"}}, progress);
        QCOMPARE(found.get_found().size(), 1);
        exclusion_list exclusions;
        extra_sets_queue queue;
        extra_sets_panel panel(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr), &queue, found.get_found().front(),
                               found.get_branch_names());
        panel.show();
        panel.search();
        const QList<QPushButton*> branches = panel.findChildren<QPushButton*>("extra_branch");
        QCOMPARE(branches.size(), 2);
        auto* any = child<QPushButton>(panel, "extra_any_penalties");
        auto* none = child<QPushButton>(panel, "extra_no_penalties");
        for (QPushButton* branch : {branches.front(), branches.back(), branches.front()}) {
            branch->click();
            QTRY_VERIFY_WITH_TIMEOUT(any->isVisible(), 300000);
            QVERIFY(any->isChecked());
            QCOMPARE(any->text().section(' ', -1), branch->text().section(' ', -1));
            none->click();
            QVERIFY(none->isChecked());
        }
    }

    // the keys of a card stay in the card: Enter names the set, it does not add the skills of the row
    // Save Set is disabled and the name goes away once the set is saved, the focus stays on the card and the list where it is
    void saving_an_extra_set_does_not_scroll() {
        for (const bool by_enter : {false, true}) {
            QTemporaryDir directory;
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
            main_window window(copied_game_data(directory), settings);
            window.show();
            window.activateWindow();
            QVERIFY(QTest::qWaitForWindowActive(&window));
            window.start_extra(few_pieces_attack());
            wait_for_extra(window);
            auto* list = child<QTreeWidget>(window, "extra_list");
            QTreeWidgetItem* row = list->topLevelItem(1);
            QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(row).center());
            const QWidget* panel = list->itemWidget(row->child(0), 0);
            QTRY_VERIFY_WITH_TIMEOUT(panel->findChild<found_card*>() != nullptr, 300000);
            QTest::qWait(100);
            const int place = list->verticalScrollBar()->value();
            const QTreeWidgetItem* current = list->currentItem();
            auto* card = panel->findChild<found_card*>();
            if (by_enter) {
                auto* name = panel->findChild<QLineEdit*>("save_name");
                name->setFocus();
                QTest::keyClick(name, Qt::Key_Return);
            }
            else {
                QTest::mouseClick(save_set(*card), Qt::LeftButton);
            }
            QCOMPARE(save_set(*card)->text(), QString("Saved"));
            QTest::qWait(100);
            QCOMPARE(list->currentItem(), current);
            QCOMPARE(list->verticalScrollBar()->value(), place);
            QCOMPARE(QApplication::focusWidget(), card);
        }
    }
    // the window gives the page the levels of the search, the first round has more than one level of a skill
    void extra_levels_come_from_the_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.start_extra(one_extra_threshold());
        wait_for_extra(window);
        auto* list = child<QTreeWidget>(window, "extra_list");
        QVERIFY(!list->isColumnHidden(5));
        QCOMPARE(extra_row(list, "Defense +20")->text(5), QString("1"));
        QCOMPARE(extra_row(list, "Defense +30")->text(5), QString("2"));
        QCOMPARE(extra_row(list, "Defense +40")->text(5), QString("3"));
    }
    void extra_card_keeps_its_keys() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        auto* list = child<QTreeWidget>(window, "extra_list");
        QTreeWidgetItem* row = list->topLevelItem(0);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(row).center());
        const QWidget* panel = list->itemWidget(row->child(0), 0);
        QTRY_VERIFY_WITH_TIMEOUT(panel->findChild<found_card*>() != nullptr, 300000);
        QSignalSpy chosen(child<extra_skills_page>(window, "extra_skills_page"), &extra_skills_page::combination_chosen);
        auto* name = panel->findChild<QLineEdit*>("save_name");
        QVERIFY(name != nullptr);
        QSignalSpy entered(name, &QLineEdit::returnPressed);
        name->setFocus();
        QTest::keyClicks(name, "My set");
        QTest::keyClick(name, Qt::Key_Down);
        QCOMPARE(list->currentItem(), row);
        QTest::keyClick(name, Qt::Key_Return);
        QCOMPARE(entered.count(), 1);
        QCOMPARE(chosen.count(), 0);
        // in the list itself Enter adds
        list->setFocus();
        QTest::keyClick(list, Qt::Key_Return);
        QCOMPARE(chosen.count(), 1);
    }

    // some desktops activate with one click, which here only opens the row
    void one_click_never_adds() {
        class single_click_style : public QProxyStyle {
        public:
            int styleHint(const StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* data) const override {
                return hint == SH_ItemView_ActivateItemOnSingleClick ? 1 : QProxyStyle::styleHint(hint, option, widget, data);
            }
        };
        single_click_style style;
        extra_skills_page page;
        page.resize(900, 500);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        auto* list = child<QTreeWidget>(page, "extra_list");
        list->setStyle(&style);
        page.show_running("Attack Up (Large)");
        page.show_found({{{"Guts"}, 300, {}}});
        QSignalSpy chosen(&page, &extra_skills_page::combination_chosen);
        const QPoint at = list->visualItemRect(list->topLevelItem(0)).center();
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, at);
        QCOMPARE(chosen.count(), 0);
        QTest::mouseDClick(list->viewport(), Qt::LeftButton, {}, at);
        QCOMPARE(chosen.count(), 1);
        list->setStyle(nullptr);
    }

    // the card of a clicked row comes into view, also at the bottom of the list and under other cards that arrive
    void opened_extra_card_is_in_view() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.start_extra(one_extra_threshold());
        wait_for_extra(window);
        auto* list = child<QTreeWidget>(window, "extra_list");
        const auto click = [list](const QTreeWidgetItem* row) { QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualItemRect(row).center()); };
        const auto has_card = [list](const QTreeWidgetItem* row) { return list->itemWidget(row->child(0), 0)->findChild<found_card*>() != nullptr; };
        // the row is not above the list, and its card is whole or starts at the top
        const auto in_view = [list](const QTreeWidgetItem* row) {
            const int top = list->visualItemRect(row).top();
            const int bottom = list->visualItemRect(row->child(0)).bottom();
            return bottom - top > 200 && top >= 0 && (top <= 1 || bottom <= list->viewport()->height());
        };
        QTreeWidgetItem* low = list->topLevelItem(0);
        while (list->visualItemRect(list->itemBelow(low)).bottom() < list->viewport()->height()) {
            low = list->itemBelow(low);
        }
        QVERIFY(list->indexOfTopLevelItem(low) > 5);
        click(low);
        QTRY_VERIFY_WITH_TIMEOUT(has_card(low), 300000);
        QTRY_VERIFY(in_view(low));
        // folded and opened again at the bottom, its card is made already
        low->setExpanded(false);
        list->verticalScrollBar()->setValue(0);
        click(low);
        QTRY_VERIFY(in_view(low));
        low->setExpanded(false);
        list->verticalScrollBar()->setValue(0);
        QTreeWidgetItem* first = list->topLevelItem(0);
        QTreeWidgetItem* second = list->topLevelItem(1);
        click(first);
        click(second);
        QTRY_VERIFY_WITH_TIMEOUT(has_card(first) && has_card(second), 300000);
        QTRY_VERIFY(in_view(second));
        // a card the player works on later does not scroll the list, also when its end is out of view
        const int room = list->viewport()->height() - list->visualItemRect(second->child(0)).bottom();
        // down, also when the card is higher than the list: the player clicks its header
        list->verticalScrollBar()->setValue(list->verticalScrollBar()->value() - std::max(room + 50, 100));
        const int top = list->visualItemRect(second).top();
        QVERIFY(!in_view(second));
        for (int fold = 0; fold < 2; fold++) {
            list->itemWidget(second->child(0), 0)->findChild<found_card*>()->toggle();
            QTest::qWait(100);
            QCOMPARE(list->visualItemRect(second).top(), top);
        }
        // the row clicked last moves only as far as its card needs, with room for both cards not at all; a screen may cut the window
        window.resize(1400, 1900);
        QTreeWidgetItem* third = list->topLevelItem(2);
        QTreeWidgetItem* fourth = list->topLevelItem(3);
        first->setExpanded(false);
        second->setExpanded(false);
        QTRY_VERIFY(list->viewport()->height() > 800);
        // the list settles between the steps of a player
        QTest::qWait(100);
        list->verticalScrollBar()->setValue(0);
        click(third);
        QCoreApplication::processEvents();
        const int place = list->visualItemRect(fourth).top();
        click(fourth);
        QTRY_VERIFY_WITH_TIMEOUT(has_card(third) && has_card(fourth), 300000);
        QTRY_VERIFY(in_view(fourth));
        const int card_end = list->visualItemRect(fourth->child(0)).bottom() + 1 - list->visualItemRect(fourth).top();
        QCOMPARE(list->visualItemRect(fourth).top(), std::min(place, std::max(0, list->viewport()->height() - card_end)));
    }

    // two groups of three make 9 branches, a list of them instead of a wall of buttons
    void many_branches_are_a_list() {
        const user_data::condition_group tree("", std::nullopt, true, {},
                                              {{"One", 1, true, {{"Sharpness +1"}, {"Sharp Sword"}, {"Sharpening Skl Inc"}}, {}},
                                               {"Two", 1, true, {{"Alchemy"}, {"Antiseptic"}, {"Bomber"}}, {}}});
        const user_data::search_conditions conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        user_data::extra_progress progress;
        const user_data::extra_result found = user_data::find_combinations(conditions, *reference()->game, {{"Capacity Up"}}, progress);
        QCOMPARE(found.get_branch_names().size(), 9);
        QCOMPARE(found.get_found().size(), 1);
        const user_data::extra_combination& row = found.get_found().front();
        const auto reached = std::ranges::count_if(row.get_branch_defences(), [](const std::optional<int>& defence) { return defence.has_value(); });
        QVERIFY(reached > 6);
        exclusion_list exclusions;
        extra_sets_queue queue;
        extra_sets_panel panel(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr), &queue, row, found.get_branch_names());
        panel.show();
        QVERIFY(panel.findChildren<QPushButton*>("extra_branch").isEmpty());
        auto* branches = child<QComboBox>(panel, "extra_branches");
        QCOMPARE(branches->count(), reached);
        QCOMPARE(branches->currentText().section(' ', -1), QString::number(row.get_best_defence() + 1));
        QVERIFY(panel.needed_height(576) < 120);
        QVERIFY(panel.minimumSizeHint().width() <= 576);
        panel.search();
        const auto shown_defence = [&panel] {
            for (const found_card* card : panel.findChildren<found_card*>()) {
                if (card->isVisible()) {
                    return card->findChild<QLabel*>("defence")->text();
                }
            }
            return QString();
        };
        for (const int index : {branches->currentIndex(), 0, branches->count() - 1}) {
            branches->setCurrentIndex(index);
            QTRY_COMPARE_WITH_TIMEOUT(shown_defence(), branches->currentText().section(' ', -1), 300000);
        }
        // two branches of many skills, too long for buttons
        const std::string skills = "Sharpness +1, Attack Up (Large), Abnormal Sts Atk Up, Backpacking Expert";
        const extra_sets_panel two(card_context(reference()->game, reference()->icons, conditions, &exclusions, nullptr, nullptr), &queue,
                                   user_data::extra_combination({"Capacity Up"}, 500, {490, 500}), {skills + ", Alchemy", skills + ", Bomber"});
        QVERIFY(two.findChildren<QPushButton*>("extra_branch").isEmpty());
        QCOMPARE(child<QComboBox>(two, "extra_branches")->currentIndex(), 1);
        QVERIFY(two.minimumSizeHint().width() <= 576);
    }

    // the chosen one of the buttons has a border in the highlight colour, as the chosen part of the condition
    void chosen_branch_stands_out() {
        for (const bool dark : {false, true}) {
            const QPalette before = QApplication::palette();
            const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
            QApplication::setPalette(picture_palette(dark));
            exclusion_list exclusions;
            extra_sets_queue queue;
            extra_sets_panel panel(card_context(reference()->game, reference()->icons, one_extra_threshold(), &exclusions, nullptr, nullptr), &queue,
                                   user_data::extra_combination({"Guts"}, 500, {500, 490}), {"A", "B"});
            panel.show();
            const QList<QPushButton*> buttons = panel.findChildren<QPushButton*>("extra_branch");
            QCOMPARE(buttons.size(), 2);
            const auto border = [](QPushButton* button) { return button->grab().toImage().pixelColor(button->width() / 2, 0); };
            QVERIFY(buttons.front()->isChecked());
            QCOMPARE(border(buttons.front()).rgb(), highlight_colour(QApplication::palette()).rgb());
            QVERIFY(border(buttons.back()).rgb() != highlight_colour(QApplication::palette()).rgb());
        }
    }

    // a double click adds the skills, as Enter does
    void extra_row_double_click_adds() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.resize(1400, 900);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* list = child<QTreeWidget>(window, "extra_list");
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        QSignalSpy chosen(child<extra_skills_page>(window, "extra_skills_page"), &extra_skills_page::combination_chosen);
        const QPoint at = list->visualItemRect(list->topLevelItem(0)).center();
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, at);
        QTest::mouseDClick(list->viewport(), Qt::LeftButton, {}, at);
        QCOMPARE(chosen.count(), 1);
    }

    // rows found meanwhile come above the open card, the player keeps reading in place
    void new_extra_rows_do_not_move_the_open_one() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        exclusion_list exclusions;
        extra_skills_page page;
        page.resize(900, 500);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.show_running("Attack Up (Large)");
        page.set_cards(card_context(reference()->game, reference()->icons, one_extra_threshold(), &exclusions, nullptr, nullptr));
        page.show_found({{{"Guts"}, 300, {}}});
        auto* list = child<QTreeWidget>(page, "extra_list");
        QTreeWidgetItem* row = list->topLevelItem(0);
        row->setExpanded(true);
        QTRY_VERIFY_WITH_TIMEOUT(list->itemWidget(row->child(0), 0)->findChild<found_card*>() != nullptr, 300000);
        QTRY_VERIFY(list->verticalScrollBar()->maximum() > 0);
        const int top = list->visualItemRect(row).top();
        std::vector<user_data::extra_combination> found = {{{"Guts"}, 300, {}}};
        for (const std::string skill : {"Focus", "Earplug", "Bomber"}) {
            found.push_back({{skill}, 400, {}});
        }
        page.show_found(found);
        QCOMPARE(list->indexOfTopLevelItem(row), 3);
        QCOMPARE(list->visualItemRect(row).top(), top);
        QVERIFY(list->verticalScrollBar()->value() > 0);
    }

    // another search, new rows and the end of the window while sets are searched
    void extra_cards_end_with_their_rows() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        auto* list = child<QTreeWidget>(window, "extra_list");
        for (int run = 0; run < 2; run++) {
            window.start_extra(few_pieces_attack());
            wait_for_extra(window);
            for (int row = 0; row < 5; row++) {
                list->topLevelItem(row)->setExpanded(true);
            }
        }
        QVERIFY(list->findChild<found_card*>() == nullptr);
        window.start_search(attack_search());
        QCOMPARE(list->topLevelItemCount(), 0);
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<search_form>(window, "search_form")->isEnabled(), 300000);
        QVERIFY(list->findChild<found_card*>() == nullptr);
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        // the first set that comes is the one of the new row, the searches of the old rows are gone
        const auto* queue = child<extra_skills_page>(window, "extra_skills_page")->findChild<extra_sets_queue*>();
        QVERIFY(queue != nullptr);
        for (int row = 0; row < 5; row++) {
            list->topLevelItem(row)->setExpanded(true);
        }
        window.start_extra(few_pieces_attack());
        QSignalSpy found(queue, &extra_sets_queue::found);
        wait_for_extra(window);
        list->topLevelItem(0)->setExpanded(true);
        const QWidget* panel = list->itemWidget(list->topLevelItem(0)->child(0), 0);
        QTRY_VERIFY_WITH_TIMEOUT(panel->findChild<found_card*>() != nullptr, 300000);
        QCOMPARE(found.count(), 1);
        list->topLevelItem(1)->setExpanded(true);
        window.close();
    }

    void no_sets_shows_limits() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        // every helmet of rarity 1 a male blademaster can wear is left out, as in nothing_to_search_is_complete
        window.start_search({{"Guts"}, true, true, 0, "", data_structures::exclusions({"Chain Helm", "Hunter's Cap", "Hunter's Helm", "Leather Helm", "Mafumofu Hood"}, {}, {}, 1, 1),
                             1000, 100});
        QTRY_COMPARE_WITH_TIMEOUT(empty_title(window, "results_empty"), QString("No sets found"), 300000);
        const QString limits = QString::fromUtf8("Rarity 1\u2013" "1 \u00b7 5 pieces left out");
        QCOMPARE(empty_line(window, "results_empty"), limits);
        QVERIFY(child<QPushButton>(window, "save_button")->isEnabled());
        QVERIFY(window.result_texts().empty());
        // the line keeps the limits of the search, not of the form changed after it
        child<exclusion_list>(window, "exclusions")->toggle(exclusion_kind::piece, "Chain Helm");
        settle();
        QCOMPARE(empty_line(window, "results_empty"), limits);
    }

    void about_counts_the_game() {
        const QString database = qEnvironmentVariable("SETSMITH_DB");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const main_window window(copied_game_data(directory), settings);
        const QString about = window.about_text();
        QVERIFY2(about.contains("Game data: 2075 armor pieces, 168 decorations, 1502 weapons, 99 skills"), qPrintable(about));
        QCOMPARE(count_all(database, "ARMOR_PIECES"), 2075);
        QVERIFY2(about.contains("ISO: "), qPrintable(about));
        QVERIFY2(about.contains("Imported: "), qPrintable(about));
        QVERIFY(about.startsWith("MH Setsmith "));
        bool listed = false;
        for (const QAction* menu : window.menuBar()->actions()) {
            for (const QAction* item : menu->menu()->actions()) {
                listed = listed || item->text() == "About MH Setsmith";
            }
        }
        QVERIFY(listed);
    }

    void about_without_game_data_has_two_lines() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const main_window window(app_files::in(directory.filePath("data")), settings);
        QCOMPARE(window.current_page(), QString("welcome"));
        const QString about = window.about_text();
        QVERIFY2(!about.contains("Game data") && !about.contains("ISO: ") && !about.contains("Imported: "), qPrintable(about));
        QCOMPARE(about.split('\n', Qt::SkipEmptyParts).size(), 2);
    }

    void no_status_bar() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(window.current_page(), QString("search"));
        const auto* bar = window.findChild<QStatusBar*>();
        QVERIFY(bar == nullptr || !bar->isVisible());
    }

    void other_schema() {
        const QString database = qEnvironmentVariable("SETSMITH_DB");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        QVERIFY(QFile::copy(database, to_qstring(files.get_game_data())));
        common::sqlite_database::open_or_create(files.get_game_data()).execute("PRAGMA user_version = 2");
        const main_window window(files, settings);
        QCOMPARE(window.current_page(), QString("search"));
        QCOMPARE(notice_sentence(window, "game_notice"), QString("The game data is from another version of the program. Import it again."));
        QCOMPARE(notice_action(window, "game_notice"), QString("Import Again"));
    }

    // the old game data cannot be used, so the failed import says why as an error
    void failed_import_over_other_schema_says_why() {
        const QString database = qEnvironmentVariable("SETSMITH_DB");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        QVERIFY(QFile::copy(database, to_qstring(files.get_game_data())));
        common::sqlite_database::open_or_create(files.get_game_data()).execute("PRAGMA user_version = 2");
        write_text(directory.filePath("bad.iso"), "not an image of a disc");
        main_window window(files, settings);
        window.start_import(directory.filePath("bad.iso"));
        QTRY_COMPARE(window.current_page(), QString("search"));
        QCOMPARE(notice_sentence(window, "game_notice"), QString("The file is not an ISO image."));
        QCOMPARE(shown_notice(window, "game_notice")->kind(), notice_kind::error);
        QCOMPARE(notice_action(window, "game_notice"), QString("Import Again"));
    }

    void failed_reimport_keeps_old_file() {
        const QString database = qEnvironmentVariable("SETSMITH_DB");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        const QString game_data = to_qstring(files.get_game_data());
        QVERIFY(QFile::copy(database, game_data));
        const QByteArray before = bytes_of(game_data);
        write_text(directory.filePath("bad.iso"), "not an image of a disc");
        main_window window(files, settings);
        QCOMPARE(window.current_page(), QString("search"));
        window.start_import(directory.filePath("bad.iso"));
        QCOMPARE(window.current_page(), QString("importing"));
        QTRY_COMPARE(window.current_page(), QString("search"));
        QCOMPARE(notice_sentence(window, "game_notice"), QString("The file is not an ISO image. The old game data is still in use."));
        QCOMPARE(shown_notice(window, "game_notice")->kind(), notice_kind::warning);
        QCOMPARE(notice_action(window, "game_notice"), QString("Import Again"));
        QVERIFY(bytes_of(game_data) == before);
        QVERIFY(!QFile::exists(game_data + ".new"));
    }

    void failed_import_twice_shows_one_warning() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        QVERIFY(QFile::copy(qEnvironmentVariable("SETSMITH_DB"), to_qstring(files.get_game_data())));
        write_text(directory.filePath("bad.iso"), "not an image of a disc");
        main_window window(files, settings);
        for (int attempt = 0; attempt < 2; attempt++) {
            window.start_import(directory.filePath("bad.iso"));
            QTRY_COMPARE(window.current_page(), QString("search"));
        }
        QCOMPARE(notice_sentence(window, "game_notice"), QString("The file is not an ISO image. The old game data is still in use."));
    }

    // an import that works after damaged game data leaves no error behind
    void import_after_unreadable_clears_error() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        write_text(to_qstring(files.get_game_data()), "not a database");
        main_window window(files, settings, nullptr, quick_import());
        QVERIFY(shown_notice(window, "welcome_notice") != nullptr);
        window.start_import(qEnvironmentVariable("SETSMITH_ISO"));
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        QVERIFY(shown_notice(window, "game_notice") == nullptr);
        QVERIFY(shown_notice(window, "data_notice") == nullptr);
        QVERIFY(shown_notice(window, "run_notice") == nullptr);
    }

    void whole_import() {
        const QString database = qEnvironmentVariable("SETSMITH_DB");
        const QString iso = qEnvironmentVariable("SETSMITH_ISO");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        // a folder name outside ASCII, as a Slovenian or a Japanese user name would give
        const app_files files = app_files::in(directory.filePath("data-č"));
        {
            user_data::saved_searches saved = user_data::saved_searches::open(files.get_user_data());
            (void) saved.save("2026-11-09T16:00:00Z", "Guts", user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100), {});
        }
        const QByteArray user_before = bytes_of(to_qstring(files.get_user_data()));
        main_window window(files, settings, nullptr, quick_import());
        QCOMPARE(window.current_page(), QString("welcome"));
        window.start_import(iso);
        QCOMPARE(window.current_page(), QString("importing"));
        QVERIFY(!window.findChild<QAction*>("action_import_again")->isEnabled());
        QVERIFY(!label_text(window, "import_message").isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        QVERIFY(window.findChild<QAction*>("action_import_again")->isEnabled());
        const QString about = window.about_text();
        QVERIFY2(about.contains(QString("Game data: %1 armor pieces, %2 decorations, %3 weapons, %4 skills")
                                    .arg(count_all(database, "ARMOR_PIECES"))
                                    .arg(count_all(database, "DECORATIONS"))
                                    .arg(count_all(database, "WEAPON"))
                                    .arg(count_all(database, "SKILLS"))),
                 qPrintable(about));
        QVERIFY2(about.contains("ISO: " + iso + "\n"), qPrintable(about));
        QCOMPARE(settings.value("iso/path").toString(), iso);
        QVERIFY(!settings.value("import/finished_at").toString().isEmpty());
        const QDateTime finished = QDateTime::fromString(settings.value("import/finished_at").toString(), Qt::ISODate);
        QVERIFY2(about.contains("Imported: " + QLocale().toString(finished.toLocalTime(), QLocale::ShortFormat)), qPrintable(about));
        QVERIFY(bytes_of(to_qstring(files.get_user_data())) == user_before);
        // the current search stays after the next import
        child<exclusion_list>(window, "exclusions")->toggle(exclusion_kind::piece, "Kirin Piercing");
        child<QSpinBox>(window, "max_solutions")->setValue(60);
        const user_data::search_conditions before = child<search_form>(window, "search_form")->conditions();
        window.start_import(iso);
        QCOMPARE(window.current_page(), QString("importing"));
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        QVERIFY(child<search_form>(window, "search_form")->conditions() == before);
    }

    // the saved cards get the icons of the game data the window imported
    void imported_game_draws_saved_cards() {
        const QString iso = qEnvironmentVariable("SETSMITH_ISO");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        {
            (void) user_data::user_file::open(files.get_user_data());
            goal_state goals;
            goals.set_file(files.get_user_data());
            QVERIFY(goals.add("First", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {})).has_value());
            settle();
        }
        main_window window(files, settings, nullptr, quick_import());
        QCOMPARE(window.current_page(), QString("welcome"));
        window.start_import(iso);
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        show_saved(window, "saved_sets_page");
        const auto [page, text] = saved_tab(window);
        QCOMPARE(page->cards().size(), std::size_t{1});
        goal_card* card = page->cards().front();
        card->toggle();
        QVERIFY(has_drawn_pixels(child<QLabel>(*card, "weapon_icon")->pixmap().toImage()));
    }

    // the rows were found on the old game data, the window forgets them with its book
    // the rows belong to one condition, another search leaves nothing of them
    void another_search_clears_the_extra_rows() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        auto* list = child<QTreeWidget>(window, "extra_list");
        auto* next_all = child<QPushButton>(window, "extra_next_all");
        const auto* tabs = child<QTabWidget>(window, "right_tabs");
        const int tab = tabs->indexOf(child<QWidget>(window, "extra_skills_page"));
        const user_data::search_conditions first = few_pieces_attack();
        window.start_extra(first);
        wait_for_extra(window);
        const int rows = list->topLevelItemCount();
        QVERIFY(rows > 0);
        const auto search = [&](const user_data::condition_group& condition, const std::uint32_t max_solutions) {
            window.start_search(user_data::search_conditions(condition, first.is_blademaster(), first.is_male(), first.get_weapon_decoration_slots(), first.get_weapon_name(),
                                                             first.get_excluded(), first.get_max_negative_thresholds(), max_solutions));
            QTRY_VERIFY_WITH_TIMEOUT(child<search_form>(window, "search_form")->isEnabled(), 300000);
        };
        // the same condition keeps them, the number of shown sets changes nothing about the extra skills
        search(first.get_condition(), first.get_max_solutions() + 1);
        QCOMPARE(list->topLevelItemCount(), rows);
        QVERIFY(next_all->isEnabled());
        search(user_data::condition_group::all_of({"Attack Up (Small)"}), first.get_max_solutions());
        QCOMPARE(list->topLevelItemCount(), 0);
        QVERIFY(!next_all->isEnabled());
        QVERIFY(label_text(window, "extra_for").isEmpty());
        QCOMPARE(tabs->tabText(tab), QString("Extra Skills"));
    }

    void opened_search_clears_the_extra_rows() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T10:00:00Z", "Same", few_pieces_attack(), {});
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T11:00:00Z", "Other", attack_search(), {});
        main_window window(files, settings);
        window.show();
        const auto open = [&window](const int row) {
            click_open(window, row);
            if (auto* question = window.findChild<QMessageBox*>(); question != nullptr && question->isVisible()) {
                open_button_of(*question)->click();
            }
        };
        auto* list = child<QTreeWidget>(window, "extra_list");
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        const int rows = list->topLevelItemCount();
        QVERIFY(rows > 0);
        // the newest is the first row
        open(1);
        QCOMPARE(list->topLevelItemCount(), rows);
        open(0);
        QCOMPARE(list->topLevelItemCount(), 0);
        QVERIFY(label_text(window, "extra_for").isEmpty());
    }

    void new_game_data_clears_the_extra_rows() {
        const QString iso = qEnvironmentVariable("SETSMITH_ISO");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings, nullptr, quick_import());
        auto* list = child<QTreeWidget>(window, "extra_list");
        window.start_extra(few_pieces_attack());
        wait_for_extra(window);
        QVERIFY(list->topLevelItemCount() > 0);
        window.start_import(iso);
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        QCOMPARE(list->topLevelItemCount(), 0);
        QVERIFY(label_text(window, "extra_state").isEmpty());
        QVERIFY(!child<QPushButton>(window, "extra_next_all")->isEnabled());
        const auto* tabs = child<QTabWidget>(window, "right_tabs");
        QCOMPARE(tabs->tabText(tabs->indexOf(child<QWidget>(window, "extra_skills_page"))), QString("Extra Skills"));
    }

    void closing_during_import_keeps_the_old_file() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        // another import of the same ISO would write the same bytes without it
        common::sqlite_database::open_or_create(files.get_game_data()).execute("CREATE TABLE OLD_FILE (ID INTEGER)");
        const QString game_data = to_qstring(files.get_game_data());
        const QByteArray before = bytes_of(game_data);
        auto window = std::make_unique<main_window>(files, settings, nullptr, quick_import(10min));
        window->show();
        window->start_import(qEnvironmentVariable("SETSMITH_ISO"));
        QTRY_VERIFY_WITH_TIMEOUT(label_text(*window, "import_message").startsWith("still importing"), 300000);
        window->close();
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
        // waits for the import
        window.reset();
        QVERIFY(bytes_of(game_data) == before);
        QVERIFY(!QFile::exists(game_data + ".new"));
        QVERIFY(!settings.contains("iso/path"));
    }

    void stopped_import_shows_no_error() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings, nullptr, quick_import(10min));
        window.show();
        window.start_import(qEnvironmentVariable("SETSMITH_ISO"));
        QTRY_VERIFY_WITH_TIMEOUT(label_text(window, "import_message").startsWith("still importing"), 300000);
        window.close();
        // back on the old game data, far sooner than the rest of the import takes
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), 5000);
        QVERIFY(shown_notice(window, "game_notice") == nullptr);
        QVERIFY(shown_notice(window, "data_notice") == nullptr);
        QVERIFY(window.findChild<QAction*>("action_import_again")->isEnabled());
        QVERIFY(!settings.contains("iso/path"));
    }

    // the writing is not stopped, so the window knows of the new game data also when it closed before the end
    void closing_during_the_writing_remembers_the_iso() {
        const QString iso = qEnvironmentVariable("SETSMITH_ISO");
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        auto window = std::make_unique<main_window>(files, settings, nullptr, quick_import(50ms, 3s));
        window->show();
        window->start_import(iso);
        const QString building = to_qstring(files.get_game_data()) + ".new";
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(building), 300000);
        window->close();
        QVERIFY(!window->isVisible());
        window.reset();
        QVERIFY(QFile::exists(to_qstring(files.get_game_data())));
        QVERIFY(!QFile::exists(building));
        QCOMPARE(settings.value("iso/path").toString(), iso);
        QVERIFY(!settings.value("import/finished_at").toString().isEmpty());
    }


    // the stop of one import does not reach the next one
    void runner_starts_again_after_a_stop() {
        const std::filesystem::path iso = to_path(qEnvironmentVariable("SETSMITH_ISO"));
        QTemporaryDir directory;
        const std::filesystem::path game_data = to_path(directory.filePath("game.sqlite3"));
        int finished = 0;
        int stopped = 0;
        bool watching = false;
        import_runner runner(quick_import(10min));
        QObject::connect(&runner, &import_runner::finished, &runner, [&] { finished++; });
        QObject::connect(&runner, &import_runner::stopped, &runner, [&] { stopped++; });
        QObject::connect(&runner, &import_runner::progress, &runner, [&](const QString& line) { watching |= line.startsWith("still importing"); });
        runner.start(iso, game_data);
        runner.stop();
        QTRY_COMPARE_WITH_TIMEOUT(stopped, 1, 300000);
        // what the first one still told came before its end
        watching = false;
        runner.start(iso, game_data);
        QTRY_VERIFY_WITH_TIMEOUT(watching, 300000);
        QCOMPARE(stopped, 1);
        QCOMPARE(finished, 0);
    }

    // the importer itself says that it was stopped
    void stopped_reading_of_the_iso_is_no_error() {
        QTemporaryDir directory;
        int finished = 0;
        int stopped = 0;
        import_runner runner;
        QObject::connect(&runner, &import_runner::finished, &runner, [&] { finished++; });
        QObject::connect(&runner, &import_runner::stopped, &runner, [&] { stopped++; });
        runner.start(to_path(qEnvironmentVariable("SETSMITH_ISO")), to_path(directory.filePath("game.sqlite3")));
        runner.stop();
        QTRY_COMPARE_WITH_TIMEOUT(stopped, 1, 300000);
        QCOMPARE(finished, 0);
        QVERIFY(!QFile::exists(directory.filePath("game.sqlite3")));
    }

    void runner_stops_the_import_when_destroyed() {
        QTemporaryDir directory;
        const QString game_data = directory.filePath("game.sqlite3");
        {
            import_runner runner;
            runner.start(to_path(qEnvironmentVariable("SETSMITH_ISO")), to_path(game_data));
        }
        // the runner waited for the worker, so nothing can come later
        QVERIFY(!QFile::exists(game_data));
        QVERIFY(!QFile::exists(game_data + ".new"));
    }

    void fights_run_on_idle_threads() {
        QTemporaryDir directory;
        const std::filesystem::path game_data = to_path(directory.filePath("game.sqlite3"));
        test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), game_data);
        std::atomic<int> idle = 0;
        std::atomic<int> threads = 0;
        // the real fights, their threads are asked what they are after the window told them
        const fight_source watched = [&] {
            return [&, work = fight_runner::from_iso()](const iso_file& iso, const std::string& monster, const std::filesystem::path& database, importer::fight_watch watch) {
                watch.thread_started = [&, told = watch.thread_started] {
                    told();
                    threads++;
                    idle += common::is_this_thread_idle();
                };
                work(iso, monster, database, watch);
                idle += common::is_this_thread_idle();
            };
        };
        std::optional<fight_outcome> outcome;
        int last = 0;
        fight_runner runner(watched);
        QObject::connect(&runner, &fight_runner::progress, &runner, [&](const int done) { last = done; });
        QObject::connect(&runner, &fight_runner::finished, &runner, [&](const fight_outcome& one) { outcome = one; });
        runner.start(iso_file::of(qEnvironmentVariable("SETSMITH_ISO")), "Gendrome", game_data);
        QVERIFY(runner.is_running());
        QTRY_VERIFY_WITH_TIMEOUT(outcome.has_value(), 300000);
        QVERIFY(!runner.is_running());
        QCOMPARE(outcome->get_end(), fight_end::done);
        QVERIFY(threads > 0 && last > 0);
        QCOMPARE(idle.load(), threads + 1);
        QVERIFY(!common::is_this_thread_idle());
        QVERIFY(!QtConcurrent::run(common::is_this_thread_idle).result());
        // the list is the one of the game data, not of the start
        QCOMPARE(outcome->get_monsters()->not_simulated().size(), std::size_t(58));
        QVERIFY(outcome->get_monsters()->named("Gendrome").is_simulated());
    }

    void the_iso_of_another_time_is_not_taken() {
        QTemporaryDir directory;
        const QString path = directory.filePath("other.iso");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("not an ISO") > 0);
        file.close();
        const iso_file before = iso_file::of(path);
        QVERIFY(before.is_there());
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        QVERIFY(!iso_file::from(settings).is_there());
        before.remember(settings);
        QVERIFY(iso_file::from(settings) == before);
        QVERIFY(file.open(QIODevice::ReadWrite) && file.setFileTime(QDateTime::currentDateTime().addDays(-1), QFileDevice::FileModificationTime));
        file.close();
        QVERIFY(!before.is_there() && !iso_file::of(path).has_content_of(before));
        const std::filesystem::path game_data = to_path(directory.filePath("game.sqlite3"));
        test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), game_data);
        const auto end_with = [&](const iso_file& iso) {
            std::optional<fight_end> end;
            fight_runner runner;
            QObject::connect(&runner, &fight_runner::finished, &runner, [&](const fight_outcome& one) { end = one.get_end(); });
            runner.start(iso, "Gendrome", game_data);
            if (!QTest::qWaitFor([&] { return end.has_value(); }, 300000)) {
                qFatal("the fights never end");
            }
            return *end;
        };
        QCOMPARE(end_with(before), fight_end::no_iso);
        // the same name and time, but no ISO of the game
        QCOMPARE(end_with(iso_file::of(path)), fight_end::no_iso);
        QVERIFY(QFile::remove(path));
        QCOMPARE(end_with(before), fight_end::no_iso);
    }

    void a_stop_of_the_fights_is_quick() {
        QTemporaryDir directory;
        const std::filesystem::path game_data = to_path(directory.filePath("game.sqlite3"));
        test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), game_data);
        std::optional<fight_end> end;
        bool fighting = false;
        int pieces = 0;
        fight_runner runner;
        QObject::connect(&runner, &fight_runner::progress, &runner, [&](const int done, int) {
            fighting = true;
            pieces = done;
        });
        QObject::connect(&runner, &fight_runner::finished, &runner, [&](const fight_outcome& one) { end = one.get_end(); });
        // one of the longest
        runner.start(iso_file::of(qEnvironmentVariable("SETSMITH_ISO")), "Rathian", game_data);
        QTRY_VERIFY_WITH_TIMEOUT(fighting, 300000);
        const int before = pieces;
        QElapsedTimer clock;
        clock.start();
        runner.stop();
        QTRY_VERIFY_WITH_TIMEOUT(end.has_value(), 300000);
        const qint64 taken = clock.elapsed();
        qInfo() << "stopped in" << taken << "ms and" << pieces - before << "pieces";
        // no thread takes another piece, some may have ended before the stop
        QVERIFY(pieces - before <= 2 * static_cast<int>(std::thread::hardware_concurrency()));
#ifndef Q_OS_WIN
        // Windows gives threads of the lowest priority next to nothing while others work
        QVERIFY(taken < 1000);
#endif
        QCOMPARE(*end, fight_end::stopped);
        // a cancelled one tells nothing, and the next one can start at once
        end.reset();
        runner.start(iso_file::of(qEnvironmentVariable("SETSMITH_ISO")), "Rathian", game_data);
        runner.cancel();
        QVERIFY(!runner.is_running());
        fighting = false;
        QTest::qWait(200);
        QVERIFY(!end.has_value() && !fighting);
        QCOMPARE(user_data::monster_list::load(game_data).not_simulated().size(), std::size_t(59));
    }

    void a_failure_of_the_game_data_stops_all_fights() {
        QTemporaryDir directory;
        const auto end_with = [&](const fight_source& source) {
            std::optional<fight_outcome> end;
            fight_runner runner(source);
            QObject::connect(&runner, &fight_runner::finished, &runner, [&](const fight_outcome& one) { end = one; });
            runner.start(iso_file::of("none.iso"), "Rathian", to_path(directory.filePath("game.sqlite3")));
            if (!QTest::qWaitFor([&] { return end.has_value(); }, 300000)) {
                qFatal("the fights never end");
            }
            return *end;
        };
        // no such file
        const fight_outcome no_data = end_with(quick_fights());
        QCOMPARE(no_data.get_end(), fight_end::cannot_go_on);
        QVERIFY(!no_data.get_problem().get_sentence().empty());
        const fight_outcome broken = end_with(quick_fights(1ms, [](const std::string&, int) { throw std::runtime_error("an unknown instruction"); }));
        QCOMPARE(broken.get_end(), fight_end::failed);
        QCOMPARE(QString::fromStdString(broken.get_problem().get_details()), QString("an unknown instruction"));
    }

    // the game data after an import, where only these monsters wait, and the ISO of it
    static app_files game_data_waiting_for(const QTemporaryDir& directory, QSettings& settings, const std::vector<std::string>& monsters) {
        const app_files files = app_files::in(directory.filePath("data"));
        test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), files.get_game_data(), monsters);
        iso_file::of(qEnvironmentVariable("SETSMITH_ISO")).remember(settings);
        return files;
    }

    static QString button_text(const main_window& window, const char* name) {
        return child<QPushButton>(window, name)->text();
    }

    static QString fights_line(const main_window& window) {
        return label_text(window, "fight_line");
    }

    static monster_tile& tile_of(const main_window& window, const QString& name) {
        for (monster_tile* tile : window.findChildren<monster_tile*>()) {
            if (tile->text() == name) {
                return *tile;
            }
        }
        qFatal("no such monster");
    }

    static std::vector<std::string> waiting_in(const app_files& files) {
        return user_data::monster_list::load(files.get_game_data()).not_simulated();
    }

    void the_strip_goes_with_the_last_monster() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian"});
        const fight_gate gate;
        main_window window(files, settings, nullptr, quick_import(), gate.fights());
        window.show();
        const auto* strip = child<QWidget>(window, "fight_strip");
        QVERIFY(strip->isVisible());
        QCOMPARE(fights_line(window), QString("Simulating fights: Khezu, 57 of 59 monsters done"));
        QCOMPARE(button_text(window, "fight_action"), QString("Pause"));
        QTRY_VERIFY(child<QProgressBar>(window, "fight_progress")->value() > 1000 * 57 / 59);
        // the program can be used meanwhile
        QCOMPARE(window.current_page(), QString("search"));
        QVERIFY(child<search_form>(window, "search_form")->isEnabled());
        gate.let_go();
        QTRY_VERIFY_WITH_TIMEOUT(!strip->isVisible(), 300000);
        QVERIFY(waiting_in(files).empty());
        // nothing is left for the next run
        main_window next(files, settings, nullptr, quick_import(), gate.fights());
        next.show();
        QVERIFY(!child<QWidget>(next, "fight_strip")->isVisible());
    }

    void a_pause_lasts_until_resume() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian"});
        const fight_gate gate;
        {
            main_window window(files, settings, nullptr, quick_import(), gate.fights());
            window.show();
            child<QPushButton>(window, "fight_action")->click();
            QCOMPARE(fights_line(window), QString("Fights paused, 57 of 59 monsters done"));
            QCOMPARE(button_text(window, "fight_action"), QString("Resume"));
            QVERIFY(!child<QProgressBar>(window, "fight_progress")->isEnabled());
        }
        gate.let_go();
        main_window window(files, settings, nullptr, quick_import(), gate.fights());
        window.show();
        QCOMPARE(fights_line(window), QString("Fights paused, 57 of 59 monsters done"));
        QTest::qWait(200);
        QCOMPARE(waiting_in(files).size(), std::size_t(2));
        child<QPushButton>(window, "fight_action")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!child<QWidget>(window, "fight_strip")->isVisible(), 300000);
        QVERIFY(waiting_in(files).empty());
        QVERIFY(!settings.contains("fights/paused"));
    }

    void the_chosen_monster_goes_first() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian", "Tigrex"});
        const fight_gate gate;
        main_window window(files, settings, nullptr, quick_import(), gate.fights());
        window.show();
        auto* chosen = window.findChild<owned_state*>()->get_monster();
        QVERIFY(fights_line(window).startsWith("Simulating fights: Khezu"));
        chosen->choose("Tigrex");
        QVERIFY(fights_line(window).startsWith("Simulating fights: Tigrex"));
        QVERIFY(!chosen->get_target().is_simulated());
        QTRY_COMPARE(chosen->get_fight_line(), QString("Simulating fights: Tigrex, 1 of 5"));
        // in a pause it goes alone
        child<QPushButton>(window, "fight_action")->click();
        QVERIFY(fights_line(window).startsWith("Fights paused"));
        chosen->choose("Rathian");
        QVERIFY(fights_line(window).startsWith("Simulating fights: Rathian"));
        gate.let_go();
        QTRY_COMPARE_WITH_TIMEOUT(fights_line(window), QString("Fights paused, 57 of 59 monsters done"), 300000);
        QVERIFY(chosen->get_target().is_simulated());
        QCOMPARE(waiting_in(files), (std::vector<std::string>{"Khezu", "Tigrex"}));
    }

    void the_grid_shows_every_monster() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian", "Tigrex"});
        const auto open = std::make_shared<std::atomic<bool>>(false);
        std::vector<std::string> order;
        main_window window(files, settings, nullptr, quick_import(), quick_fights(1ms, [open, &order](const std::string& monster, const int piece) {
            if (piece == 1) {
                order.push_back(monster);
            }
            while (!*open) {
                std::this_thread::sleep_for(1ms);
            }
        }));
        // the window waits for its fights when a check fails
        const auto let_go = qScopeGuard([open] { *open = true; });
        window.show();
        auto* grid = child<QWidget>(window, "fight_grid");
        auto* details = child<QPushButton>(window, "fight_details");
        QVERIFY(!grid->isVisible());
        QCOMPARE(details->text(), QString("Show Details"));
        details->click();
        QVERIFY(grid->isVisible());
        QCOMPARE(details->text(), QString("Hide Details"));
        QCOMPARE(label_text(window, "fight_note"), QString("Simulated DPM works for monsters in colour."));
        QCOMPARE(window.findChildren<monster_tile*>().size(), qsizetype(59));
        // it does not hold the window high, and leaves most of it to the sets
        window.resize(1024, 640);
        QTRY_COMPARE(window.height(), 640);
        QVERIFY(grid->height() < 640 / 2);
        using status = monster_tile::status;
        QCOMPARE(tile_of(window, "Gendrome").get_status(), status::done);
        QCOMPARE(tile_of(window, "Khezu").get_status(), status::running);
        QCOMPARE(tile_of(window, "Rathian").get_status(), status::waiting);
        // a grey one is next, the one that runs goes on, the others do nothing
        tile_of(window, "Tigrex").click();
        tile_of(window, "Gendrome").click();
        QVERIFY(fights_line(window).startsWith("Simulating fights: Khezu"));
        *open = true;
        QTRY_VERIFY_WITH_TIMEOUT(!child<QWidget>(window, "fight_strip")->isVisible(), 300000);
        QCOMPARE(order, (std::vector<std::string>{"Khezu", "Tigrex", "Rathian"}));
        QVERIFY(!grid->isVisible());
        QCOMPARE(tile_of(window, "Tigrex").get_status(), status::done);
    }

    void fights_without_the_iso_ask_for_it() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu"});
        const QString iso = directory.filePath("game.iso");
        QFile file(iso);
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("made up") > 0);
        file.close();
        iso_file::of(iso).remember(settings);
        const QString moved = directory.filePath("moved.iso");
        QVERIFY(QFile::rename(iso, moved));
        // looks for the ISO as the real ones do
        const fight_source looking = [work = quick_fights()()] {
            return [work](const iso_file& from, const std::string& monster, const std::filesystem::path& database, const importer::fight_watch& watch) {
                if (!from.is_there()) {
                    throw no_iso_error("no ISO");
                }
                work(from, monster, database, watch);
            };
        };
        main_window window(files, settings, nullptr, quick_import(), looking);
        window.show();
        QTRY_COMPARE(fights_line(window), QString("Fights need the ISO, 58 of 59 monsters done"));
        QCOMPARE(button_text(window, "fight_action"), QString("Choose ISO…"));
        QVERIFY(!child<QPushButton>(window, "fight_details")->isVisible());
        // the same one in another place needs no import
        window.use_iso(moved);
        QCOMPARE(window.current_page(), QString("search"));
        QTRY_VERIFY_WITH_TIMEOUT(!child<QWidget>(window, "fight_strip")->isVisible(), 300000);
        QCOMPARE(settings.value("iso/path").toString(), moved);
    }

    void another_iso_is_imported() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu"});
        iso_file::of(directory.filePath("gone.iso")).remember(settings);
        const fight_source none = [] {
            return [](const iso_file&, const std::string&, const std::filesystem::path&, const importer::fight_watch&) { throw no_iso_error("no ISO"); };
        };
        main_window window(files, settings, nullptr, quick_import(), none);
        window.show();
        QTRY_VERIFY(fights_line(window).startsWith("Fights need the ISO"));
        const QString other = qEnvironmentVariable("SETSMITH_ISO");
        window.use_iso(other);
        QCOMPARE(window.current_page(), QString("importing"));
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), longest_import);
        // the quick import has the fights too
        QVERIFY(!child<QWidget>(window, "fight_strip")->isVisible());
        QCOMPARE(settings.value("iso/path").toString(), other);
        QVERIFY(iso_file::from(settings) == iso_file::of(other));
    }

    void failed_fights_can_be_tried_again() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian", "Tigrex"});
        const auto broken = std::make_shared<std::atomic<bool>>(true);
        main_window window(files, settings, nullptr, quick_import(), quick_fights(1ms, [broken](const std::string& monster, int) {
            if (*broken && monster == "Rathian") {
                throw std::runtime_error("an unknown instruction");
            }
        }));
        window.show();
        // the others go on
        QTRY_COMPARE_WITH_TIMEOUT(fights_line(window), QString("Simulating Rathian failed"), 300000);
        QCOMPARE(waiting_in(files), std::vector<std::string>{"Rathian"});
        QCOMPARE(tile_of(window, "Rathian").get_status(), monster_tile::status::failed);
        QCOMPARE(tile_of(window, "Rathian").toolTip(), QString("an unknown instruction"));
        QCOMPARE(button_text(window, "fight_action"), QString("Try Again"));
        *broken = false;
        child<QPushButton>(window, "fight_action")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!child<QWidget>(window, "fight_strip")->isVisible(), 300000);
        QVERIFY(tile_of(window, "Rathian").toolTip().isEmpty());
    }

    // the same would go wrong for every monster, so it is told once
    void game_data_that_cannot_be_written_stop_the_fights() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian", "Tigrex"});
        const QString game_data = to_qstring(files.get_game_data());
        int tried = 0;
        const fight_step count = [&](const std::string&, const int piece) { tried += piece == 1; };
        QVERIFY(QFile::setPermissions(game_data, QFileDevice::ReadOwner));
        main_window window(files, settings, nullptr, quick_import(), quick_fights(1ms, count));
        window.show();
        QTRY_COMPARE_WITH_TIMEOUT(fights_line(window), QString("Simulating Khezu failed"), 300000);
        QTest::qWait(200);
        QCOMPARE(tried, 1);
        QVERIFY(!tile_of(window, "Khezu").toolTip().isEmpty());
        QCOMPARE(tile_of(window, "Rathian").get_status(), monster_tile::status::waiting);
        QVERIFY(QFile::setPermissions(game_data, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        child<QPushButton>(window, "fight_action")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!child<QWidget>(window, "fight_strip")->isVisible(), 300000);
    }

    // the game data file is replaced, on Windows only when nobody has it open
    void an_import_stops_the_fights_first() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian"});
        const auto fighting = std::make_shared<std::atomic<int>>(0);
        const fight_source long_ones = [fighting] {
            return [fighting](const iso_file&, const std::string&, const std::filesystem::path&, const importer::fight_watch& watch) {
                ++*fighting;
                while (!watch.stop.stop_requested()) {
                    std::this_thread::sleep_for(1ms);
                }
                --*fighting;
                throw importer::import_stopped();
            };
        };
        int during_import = -1;
        const import_work import = [&, work = quick_import(100ms)](const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log, const std::stop_token& stop) {
            during_import = *fighting;
            work(iso, database, log, stop);
        };
        main_window window(files, settings, nullptr, import, long_ones);
        window.show();
        QTRY_COMPARE(fighting->load(), 1);
        window.start_import(qEnvironmentVariable("SETSMITH_ISO"));
        QTRY_COMPARE_WITH_TIMEOUT(label_text(window, "import_message").startsWith("still importing"), true, 300000);
        // an import that is stopped leaves the old game data and its fights go on
        window.close();
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), 300000);
        QCOMPARE(during_import, 0);
        QTRY_COMPARE(fighting->load(), 1);
        QVERIFY(fights_line(window).startsWith("Simulating fights: Khezu, 57 of 59"));
    }

    // threads of the lowest priority may need seconds to notice a stop on a busy computer
    void an_import_waits_for_the_fights_without_the_window() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu"});
        const auto fighting = std::make_shared<std::atomic<bool>>(false);
        const auto started = std::make_shared<std::atomic<int>>(0);
        const fight_source slow = [fighting, started] {
            return [fighting, started](const iso_file&, const std::string&, const std::filesystem::path&, const importer::fight_watch& watch) {
                *fighting = true;
                ++*started;
                while (!watch.stop.stop_requested()) {
                    std::this_thread::sleep_for(1ms);
                }
                std::this_thread::sleep_for(1s);
                *fighting = false;
                throw importer::import_stopped();
            };
        };
        int imports = 0;
        bool fought = false;
        const import_work import = [&, work = quick_import(100ms)](const std::filesystem::path& iso, const std::filesystem::path& database, std::ostream& log, const std::stop_token& stop) {
            imports++;
            fought |= *fighting;
            work(iso, database, log, stop);
        };
        main_window window(files, settings, nullptr, import, slow);
        window.show();
        QTRY_VERIFY(*fighting);
        const QString iso = qEnvironmentVariable("SETSMITH_ISO");
        QElapsedTimer clock;
        clock.start();
        window.start_import(iso);
        QVERIFY(clock.elapsed() < 500);
        QCOMPARE(window.current_page(), QString("importing"));
        // closed before it began: it never does, and the fights are not left standing
        window.close();
        QCOMPARE(window.current_page(), QString("search"));
        QTRY_COMPARE(started->load(), 2);
        QCOMPARE(imports, 0);
        window.show();
        window.start_import(iso);
        QCOMPARE(window.current_page(), QString("importing"));
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), 300000);
        QCOMPARE(imports, 1);
        QVERIFY(!fought);
        QVERIFY(!child<QWidget>(window, "fight_strip")->isVisible());
    }

    // the program is open twice and the other one imports again
    void monsters_whose_fights_are_gone_wait_again() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu"});
        const fight_gate gate;
        main_window window(files, settings, nullptr, quick_import(), gate.fights());
        window.show();
        QCOMPARE(fights_line(window), QString("Simulating fights: Khezu, 58 of 59 monsters done"));
        test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), files.get_game_data(), {"Khezu", "Rathian", "Tigrex"});
        gate.let_go();
        QTRY_VERIFY_WITH_TIMEOUT(!child<QWidget>(window, "fight_strip")->isVisible(), 300000);
        QVERIFY(waiting_in(files).empty());
        QCOMPARE(tile_of(window, "Tigrex").get_status(), monster_tile::status::done);
    }

    // that takes no time, so it tells nothing of how long the others take
    void monsters_another_program_did_are_not_timed() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Kirin", "Rathian", "Tigrex"});
        const fight_gate gate;
        const fight_source done_already = [last = gate.fights()()] {
            return [last](const iso_file& iso, const std::string& monster, const std::filesystem::path& database, const importer::fight_watch& watch) {
                if (monster == "Tigrex") {
                    last(iso, monster, database, watch);
                    return;
                }
                test_support::finish_fights_of(monster, to_path(qEnvironmentVariable("SETSMITH_DB")), database);
            };
        };
        main_window window(files, settings, nullptr, quick_import(), done_already);
        window.show();
        QTRY_COMPARE_WITH_TIMEOUT(fights_line(window), QString("Simulating fights: Tigrex, 58 of 59 monsters done"), 300000);
    }

    // a backup or a virus scanner, for a while
    void locked_game_data_are_tried_again() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Rathian"});
        const auto locked = std::make_shared<std::atomic<int>>(3);
        main_window window(files, settings, nullptr, quick_import(), quick_fights(1ms, [locked](const std::string&, int) {
            if (*locked > 0) {
                --*locked;
                throw common::sqlite_error(sqlite_busy, "the database is locked");
            }
        }));
        window.show();
        QTRY_VERIFY_WITH_TIMEOUT(!child<QWidget>(window, "fight_strip")->isVisible(), 300000);
        QVERIFY(waiting_in(files).empty());
        // one that stays locked is told
        test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), files.get_game_data(), {"Khezu", "Rathian"});
        main_window next(files, settings, nullptr, quick_import(), quick_fights(1ms, [](const std::string&, int) { throw common::sqlite_error(sqlite_busy, "the database is locked"); }));
        next.show();
        QTRY_COMPARE_WITH_TIMEOUT(fights_line(next), QString("Simulating Khezu failed"), 300000);
    }

    void closing_during_the_fights_is_quick() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {});
        auto window = std::make_unique<main_window>(files, settings);
        window->show();
        QTRY_VERIFY_WITH_TIMEOUT(child<QProgressBar>(*window, "fight_progress")->value() > 0, 300000);
        QElapsedTimer clock;
        clock.start();
        QVERIFY(window->close());
        window.reset();
        const qint64 taken = clock.elapsed();
        qInfo() << "closed in" << taken << "ms";
        QVERIFY(taken < 2000);
    }

    // the program as it is: the import, the search at once, the damage when the chosen monster is done
    void an_import_can_be_used_before_the_fights() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        main_window window(files, settings);
        window.show();
        window.start_import(qEnvironmentVariable("SETSMITH_ISO"));
        QTRY_COMPARE_WITH_TIMEOUT(window.current_page(), QString("search"), 300000);
        QVERIFY(child<QWidget>(window, "fight_strip")->isVisible());
        QVERIFY(child<search_form>(window, "search_form")->isEnabled());
        auto* chosen = window.findChild<owned_state*>()->get_monster();
        chosen->choose("Kirin");
        QVERIFY(!chosen->get_target().is_simulated());
        QTRY_VERIFY_WITH_TIMEOUT(chosen->get_target().is_simulated(), 300000);
        const user_data::loaded_game& whole = *reference()->game;
        const user_data::weapon_stats& stats = whole.weapon_stats_of(whole.get_weapons().find("Teostra del Sol").value().get_id());
        const auto damage = [&](const user_data::target& monster) { return user_data::damage_with_skills(stats, {}, {}, monster, whole.get_moves()).get_plain().get_total(); };
        QCOMPARE(damage(chosen->get_target()), damage(whole.target_of(chosen->get())));
    }

    void unwritable_folder_keeps_the_form() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const QString data = to_qstring(files.get_game_data().parent_path());
        QVERIFY(set_folder_writable(data, false));
        main_window window(files, settings);
        child<QSpinBox>(window, "max_solutions")->setValue(40);
        child<exclusion_list>(window, "exclusions")->toggle(exclusion_kind::piece, "Kirin Piercing");
        QVERIFY(set_folder_writable(data, true));
        QCOMPARE(window.current_page(), QString("search"));
        QCOMPARE(notice_sentence(window, "data_notice"), QString("The program cannot save here. Move it to another folder."));
        QCOMPARE(child<search_form>(window, "search_form")->conditions().get_max_solutions(), std::uint32_t(40));
    }

    // a user file of a newer program gives no stored hunter, the page still lists the hunters
    void owned_page_survives_a_newer_user_file() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        {
            common::sqlite_database newer = common::sqlite_database::create_new(to_path(directory.filePath("user-data.sqlite3")));
            newer.execute("CREATE TABLE FUTURE (ID INTEGER); PRAGMA user_version = " + std::to_string(user_data::user_file::VERSION + 1));
        }
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        auto* hunter = child<QComboBox>(page, "hunter");
        QCOMPARE(hunter->count(), 2);
        QCOMPARE(hunter->currentIndex(), 0);
    }

    void owned_page_reads_save() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        const std::vector<save_game::hunter_block> hunters = save_game_test::sample_hunters(*reference()->game);
        auto* hunter = child<QComboBox>(page, "hunter");
        // a slot without a name is no hunter
        std::vector<const save_game::hunter_block*> named;
        for (const save_game::hunter_block& block : hunters) {
            if (!block.get_name().empty()) {
                named.push_back(&block);
            }
        }
        QVERIFY(named.size() == 2 && named.at(1)->get_slot() == 1);
        QCOMPARE(hunter->count(), static_cast<int>(named.size()));
        for (std::size_t row = 0; row < named.size(); row++) {
            QCOMPARE(hunter->itemText(static_cast<int>(row)), QString::fromStdString(named.at(row)->get_name()));
            QCOMPARE(hunter->itemData(static_cast<int>(row)).toInt(), named.at(row)->get_slot());
        }
        // the money is known only from a reading
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), QString("—"));
        hunter->setCurrentIndex(1);
        page.read_save();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("Read successful"));
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(static_cast<qulonglong>(named.at(1)->get_money())));
        const user_data::owned_list want = sample_owned(1);
        const auto* kinds = child<QTabWidget>(page, "owned_kinds");
        QCOMPARE(kinds->tabText(0), QString("Materials (%1)").arg(want.get_materials().size()));
        QCOMPARE(kinds->tabText(1), QString("Decorations (%1)").arg(want.get_decorations().size()));
        QCOMPARE(kinds->tabText(2), QString("Armor (%1)").arg(want.get_armor().size()));
        QCOMPARE(kinds->tabText(3), QString("Weapons (%1)").arg(want.get_weapons().size()));
        for (const user_data::owned_material& material : want.get_materials()) {
            QCOMPARE(owned_row(page, 0, QString::fromStdString(material.get_name())).data(owned_model::count_role).toInt(), material.get_count());
        }
        for (const user_data::owned_decoration& decoration : want.get_decorations()) {
            const QModelIndex row = owned_row(page, 1, QString::fromStdString(decoration.get_name()));
            QCOMPARE(row.data(owned_model::count_role).toInt(), decoration.get_in_box());
            QCOMPARE(row.data(owned_model::attached_role).toInt(), decoration.get_attached());
        }
        // armor and weapons show only what the hunter owns
        QCOMPARE(owned_view(page, 2)->model()->rowCount(), static_cast<int>(want.get_armor().size()));
        for (const user_data::owned_armor& piece : want.get_armor()) {
            QCOMPARE(owned_row(page, 2, QString::fromStdString(piece.get_name())).data(owned_model::level_role).toInt(), piece.get_level());
        }
        QCOMPARE(owned_view(page, 3)->model()->rowCount(), static_cast<int>(want.get_weapons().size()));
        QVERIFY(!child<QLabel>(page, "read_at")->text().isEmpty());
        const user_data::owned_records store = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3")));
        const std::optional<user_data::save_source> source = store.load_save_source();
        QVERIFY(source.has_value());
        QCOMPARE(QString::fromStdString(source->get_path()), save);
        QCOMPARE(source->get_hunter(), 1);
        QCOMPARE(source->get_hunter_name(), hunters.at(1).get_name());
        QCOMPARE(store.load_owned().get_materials().size(), want.get_materials().size());
    }

    void read_save_can_be_undone() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        const data_structures::armor_piece& piece = *reference()->game->get_data().get_armor_pieces().front().get_piece();
        const int type = std::to_underlying(piece.get_type()) + 1;
        const user_data::owned_list before({}, {}, {{type, piece.get_name(), 0}}, {}, 1000);
        user_data::owned_records::open(file).replace_owned(user_data::save_source(save.toStdString(), 0, "Old", "2026-11-01T10:00:00Z"), before);
        owned_page page;
        open_owned_page(page, directory);
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(1000));
        page.choose_save(save);
        const QString read_before = child<QLabel>(page, "read_at")->text();
        QVERIFY(!read_before.isEmpty());
        child<QComboBox>(page, "hunter")->setCurrentIndex(1);
        page.read_save();
        const save_game::hunter_block read = save_game_test::sample_hunters(*reference()->game).at(1);
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("Read successful"));
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(static_cast<qulonglong>(read.get_money())));
        QCOMPARE(notice_action(page, "owned_notice"), QString("Undo"));
        QVERIFY(owned_lines(user_data::owned_records::open(file).load_owned()) != owned_lines(before));
        child<QPushButton>(*child<notice_bar>(page, "owned_notice"), "notice_action")->click();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString());
        const user_data::owned_records store = user_data::owned_records::open(file);
        QCOMPARE(owned_lines(store.load_owned()), owned_lines(before));
        QCOMPARE(owned_view(page, 2)->model()->rowCount(), 1);
        const std::optional<user_data::save_source> source = store.load_save_source();
        QVERIFY(source.has_value());
        QCOMPARE(source->get_read_at(), std::string("2026-11-01T10:00:00Z"));
        QCOMPARE(source->get_hunter_name(), std::string("Old"));
        QCOMPARE(child<QLabel>(page, "read_at")->text(), read_before);
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(1000));
        QCOMPARE(child<QComboBox>(page, "hunter")->count(), 2);
        QCOMPARE(child<QComboBox>(page, "hunter")->currentData().toInt(), 0);
    }

    void undo_after_second_read_restores_the_first() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        auto* hunter = child<QComboBox>(page, "hunter");
        hunter->setCurrentIndex(0);
        page.read_save();
        const std::optional<user_data::save_source> first = user_data::owned_records::open(file).load_save_source();
        QVERIFY(first.has_value());
        const QString read_first = child<QLabel>(page, "read_at")->text();
        hunter->setCurrentIndex(1);
        page.read_save();
        QCOMPARE(owned_lines(user_data::owned_records::open(file).load_owned()), owned_lines(sample_owned(1)));
        child<QPushButton>(*child<notice_bar>(page, "owned_notice"), "notice_action")->click();
        const user_data::owned_records store = user_data::owned_records::open(file);
        QCOMPARE(owned_lines(store.load_owned()), owned_lines(sample_owned(0)));
        const std::optional<user_data::save_source> source = store.load_save_source();
        QVERIFY(source.has_value());
        QCOMPARE(source->get_hunter(), first->get_hunter());
        QCOMPARE(source->get_hunter_name(), first->get_hunter_name());
        QCOMPARE(source->get_read_at(), first->get_read_at());
        QCOMPARE(child<QLabel>(page, "read_at")->text(), read_first);
        QCOMPARE(hunter->currentData().toInt(), first->get_hunter());
        // one step back only
        QCOMPARE(notice_sentence(page, "owned_notice"), QString());
    }

    void undo_of_first_read_forgets_the_source() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        page.read_save();
        child<QPushButton>(*child<notice_bar>(page, "owned_notice"), "notice_action")->click();
        const user_data::owned_records store = user_data::owned_records::open(file);
        QVERIFY(owned_lines(store.load_owned()).empty());
        // the chosen save stays, its reading is gone
        const std::optional<user_data::save_source> source = store.load_save_source();
        QVERIFY(source.has_value());
        QCOMPARE(QString::fromStdString(source->get_path()), save);
        QVERIFY(source->get_hunter_name().empty());
        QVERIFY(source->get_read_at().empty());
        QCOMPARE(child<QLabel>(page, "read_at")->text(), QString());
        QCOMPARE(child<QLineEdit>(page, "save_path")->text(), save);
    }

    // a set card changes the shared list, the reading can no longer be undone
    void undo_is_forgotten_after_an_edit() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_state owned;
        owned_page page(&owned);
        open_owned_page(page, directory);
        page.choose_save(save);
        page.read_save();
        QCOMPARE(notice_action(page, "owned_notice"), QString("Undo"));
        const data_structures::armor_piece& piece = *reference()->game->get_data().get_armor_pieces().front().get_piece();
        QVERIFY(owned.set_armor(std::to_underlying(piece.get_type()) + 1, piece.get_name(), true));
        QCOMPARE(notice_sentence(page, "owned_notice"), QString());
    }

    void owned_reset_forgets_the_save_and_the_list() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        child<QComboBox>(page, "hunter")->setCurrentIndex(1);
        page.read_save();
        child<QPushButton>(page, "owned_reset")->click();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("Reset successful"));
        QCOMPARE(notice_action(page, "owned_notice"), QString("Undo"));
        const user_data::owned_records store = user_data::owned_records::open(file);
        QVERIFY(owned_lines(store.load_owned()).empty());
        QVERIFY(!store.load_save_source().has_value());
        QCOMPARE(child<QLineEdit>(page, "save_path")->text(), QString());
        QCOMPARE(child<QComboBox>(page, "hunter")->count(), 0);
        QCOMPARE(child<QLabel>(page, "read_at")->text(), QString());
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), QString("—"));
        const auto* kinds = child<QTabWidget>(page, "owned_kinds");
        QCOMPARE(kinds->tabText(0), QString("Materials (0)"));
        QCOMPARE(kinds->tabText(1), QString("Decorations (0)"));
        QCOMPARE(kinds->tabText(2), QString("Armor (0)"));
        QCOMPARE(kinds->tabText(3), QString("Weapons (0)"));
    }

    // the save, the hunter in the box, the time of the reading and the money come back with the list
    void owned_reset_can_be_undone() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        const data_structures::armor_piece& piece = *reference()->game->get_data().get_armor_pieces().front().get_piece();
        const user_data::owned_list before({}, {}, {{std::to_underlying(piece.get_type()) + 1, piece.get_name(), 0}}, {}, 1000);
        user_data::owned_records::open(file).replace_owned(user_data::save_source(save.toStdString(), 1, "Old", "2026-11-01T10:00:00Z"), before);
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        auto* hunter = child<QComboBox>(page, "hunter");
        QCOMPARE(hunter->currentData().toInt(), 1);
        const QString read_before = child<QLabel>(page, "read_at")->text();
        QVERIFY(!read_before.isEmpty());
        child<QPushButton>(page, "owned_reset")->click();
        child<QPushButton>(*child<notice_bar>(page, "owned_notice"), "notice_action")->click();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString());
        const user_data::owned_records store = user_data::owned_records::open(file);
        QCOMPARE(owned_lines(store.load_owned()), owned_lines(before));
        const std::optional<user_data::save_source> source = store.load_save_source();
        QVERIFY(source.has_value());
        QCOMPARE(QString::fromStdString(source->get_path()), save);
        QCOMPARE(source->get_hunter(), 1);
        QCOMPARE(source->get_hunter_name(), std::string("Old"));
        QCOMPARE(source->get_read_at(), std::string("2026-11-01T10:00:00Z"));
        QCOMPARE(child<QLineEdit>(page, "save_path")->text(), save);
        QCOMPARE(hunter->count(), 2);
        QCOMPARE(hunter->currentData().toInt(), 1);
        QCOMPARE(child<QLabel>(page, "read_at")->text(), read_before);
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(1000));
        QCOMPARE(owned_view(page, 2)->model()->rowCount(), 1);
    }

    void owned_reset_that_fails_leaves_the_page() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const QString user_file = directory.filePath("user-data.sqlite3");
        const data_structures::armor_piece& piece = *reference()->game->get_data().get_armor_pieces().front().get_piece();
        const user_data::owned_list before({}, {}, {{std::to_underlying(piece.get_type()) + 1, piece.get_name(), 0}}, {}, 1000);
        user_data::owned_records::open(to_path(user_file)).replace_owned(user_data::save_source(save.toStdString(), 1, "Old", "2026-11-01T10:00:00Z"), before);
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        const QString read_before = child<QLabel>(page, "read_at")->text();
        QVERIFY(QFile::setPermissions(user_file, QFileDevice::ReadOwner));
        child<QPushButton>(page, "owned_reset")->click();
        const QString failed = notice_sentence(page, "owned_notice");
        const QString action = notice_action(page, "owned_notice");
        QFile::setPermissions(user_file, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QCOMPARE(failed, QString("The saved data file cannot be written."));
        QCOMPARE(action, QString());
        QCOMPARE(child<QLineEdit>(page, "save_path")->text(), save);
        QCOMPARE(child<QComboBox>(page, "hunter")->count(), 2);
        QCOMPARE(child<QLabel>(page, "read_at")->text(), read_before);
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(1000));
        QCOMPARE(owned_view(page, 2)->model()->rowCount(), 1);
    }

    void newer_save_is_told() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        page.read_save();
        // a check right after the reading finds nothing
        page.check_save();
        QVERIFY(notice_sentence(page, "owned_notice").startsWith("Read "));
        QFile file(save);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTimeUtc().addSecs(60), QFileDevice::FileModificationTime));
        file.close();
        page.check_save();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("The save changed."));
        QCOMPARE(notice_action(page, "owned_notice"), QString("Read Save"));
        child<QPushButton>(*child<notice_bar>(page, "owned_notice"), "notice_action")->click();
        QVERIFY(notice_sentence(page, "owned_notice") != QString("The save changed."));
        QVERIFY(notice_sentence(page, "owned_notice").startsWith("Read "));
    }

    void owned_page_names_its_save() {
        owned_page page;
        QVERIFY(child<QPushButton>(page, "read_save")->text() == QString("Read Save"));
        bool labelled = false;
        for (const QLabel* label : page.findChildren<QLabel*>()) {
            labelled = labelled || label->text() == "Save file";
        }
        QVERIFY(labelled);
    }

    void window_activation_checks_the_save() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        auto* page = child<owned_page>(window, "owned_page");
        page->choose_save(save);
        page->read_save();
        QFile file(save);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTimeUtc().addSecs(60), QFileDevice::FileModificationTime));
        file.close();
        // the Owned tab stays hidden, only the window becomes active
        QVERIFY(child<QTabWidget>(window, "right_tabs")->currentWidget() != page);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QTRY_COMPARE(notice_sentence(*page, "owned_notice"), QString("The save changed."));
    }

    // a save whose time is ahead of the clock is told once, not again after it is read
    void save_ahead_of_the_clock_is_told_once() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        page.read_save();
        QFile file(save);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.setFileTime(QDateTime::currentDateTimeUtc().addSecs(3600), QFileDevice::FileModificationTime));
        file.close();
        page.check_save();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("The save changed."));
        child<QPushButton>(*child<notice_bar>(page, "owned_notice"), "notice_action")->click();
        page.check_save();
        QVERIFY(notice_sentence(page, "owned_notice").startsWith("Read "));
    }

    // a closed notice of a newer save stays closed until the save changes again
    void closed_save_notice_stays_closed() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        page.read_save();
        const auto newer = [&save](const int seconds) {
            QFile file(save);
            QVERIFY(file.open(QIODevice::ReadWrite));
            QVERIFY(file.setFileTime(QDateTime::currentDateTimeUtc().addSecs(seconds), QFileDevice::FileModificationTime));
        };
        newer(60);
        page.check_save();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("The save changed."));
        child<QToolButton>(*child<notice_bar>(page, "owned_notice"), "notice_close")->click();
        page.check_save();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString());
        newer(120);
        page.check_save();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("The save changed."));
    }

    void failed_read_keeps_the_list() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        child<QComboBox>(page, "hunter")->setCurrentIndex(1);
        page.read_save();
        const user_data::owned_material first = sample_owned(1).get_materials().front();
        const QModelIndex row = owned_row(page, 0, QString::fromStdString(first.get_name()));
        QVERIFY(owned_view(page, 0)->model()->setData(row, first.get_count() + 5, owned_model::count_role));
        const QString titles = child<QTabWidget>(page, "owned_kinds")->tabText(0);
        QByteArray damaged = bytes_of(save);
        damaged[0x10000] = static_cast<char>(damaged.at(0x10000) ^ 1);
        write_text(directory.filePath("damaged.BIN"), damaged);
        page.choose_save(directory.filePath("damaged.BIN"));
        page.read_save();
        QCOMPARE(notice_sentence(page, "owned_notice"), QString("Damaged save or another game."));
        QCOMPARE(owned_row(page, 0, QString::fromStdString(first.get_name())).data(owned_model::count_role).toInt(), first.get_count() + 5);
        QCOMPARE(child<QTabWidget>(page, "owned_kinds")->tabText(0), titles);
        const user_data::owned_list kept = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).load_owned();
        const auto stored = std::ranges::find(kept.get_materials(), first.get_name(), &user_data::owned_material::get_name);
        QVERIFY(stored != kept.get_materials().end());
        QCOMPARE(stored->get_count(), first.get_count() + 5);
    }

    void owned_find_filters_while_typing() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        own_all(page, 0);
        QCOMPARE(owned_names(page, 0).size(), 744);
        QTest::keyClicks(child<QLineEdit>(*child<QTabWidget>(page, "owned_kinds")->widget(0), "owned_find"), "ore");
        const QStringList names = owned_names(page, 0);
        const auto with_ore = std::ranges::count_if(reference()->game->get_materials(), [](const user_data::material_entry& material) {
            return QString::fromStdString(material.get_name()).contains("ore", Qt::CaseInsensitive);
        });
        QCOMPARE(names.size(), static_cast<int>(with_ore));
        QVERIFY(names.contains("Iron Ore"));
        QVERIFY(std::ranges::all_of(names, [](const QString& name) { return name.contains("ore", Qt::CaseInsensitive); }));
    }

    void reference_lists_every_kind() {
        reference_page page;
        open_reference_page(page);
        const auto* kinds = child<QTabBar>(page, "reference_kinds");
        const auto* list = child<QTreeView>(page, "reference_list");
        const std::vector<std::pair<QString, int>> expected = {{"Materials", 1090}, {"Decorations", 168}, {"Armor", 2075}, {"Weapons", 1502}, {"Quests", 9}, {"Large Monsters", 60}, {"Small Monsters", 23}, {"Zones", 29}, {"Vendors", 9}}; // the groups of the quests
        QCOMPARE(kinds->count(), 9);
        for (int tab = 0; tab < 9; tab++) {
            QCOMPARE(kinds->tabText(tab), expected.at(static_cast<std::size_t>(tab)).first);
            click_reference_tab(page, tab);
            QCOMPARE(kinds->currentIndex(), tab);
            QCOMPARE(list->model()->rowCount(), expected.at(static_cast<std::size_t>(tab)).second);
            const QModelIndex first = reference_indexes(page).at(tab == 4 ? 1 : 0);
            QCOMPARE(reference_choice(page), first.data().toString());
            // the game has no pictures of the vendors
            QVERIFY(tab == 8 || !first.data(Qt::DecorationRole).value<QIcon>().isNull());
        }
        const auto note_of = [&](const QString& name) {
            return reference_indexes(page).value(reference_rows(page).indexOf(name)).data(reference_list_model::note_role).toString();
        };
        QCOMPARE(note_of("Akantor Broadsword"), QString());
        click_reference_tab(page, 2);
        QCOMPARE(note_of("Rathalos Helm"), QString("Head"));
        QCOMPARE(note_of("Rathalos Mail"), QString("Chest"));
        QCOMPARE(note_of("Rathalos Vambraces"), QString("Arms"));
        QCOMPARE(note_of("Rathalos Tasset"), QString("Waist"));
        QCOMPARE(note_of("Rathalos Greaves"), QString("Legs"));
    }

    void reference_sorts_by_name() {
        reference_page page;
        open_reference_page(page);
        auto* order = child<QComboBox>(page, "reference_order");
        QCOMPARE(order->count(), 2);
        QCOMPARE(order->currentText(), QString("Game order"));
        QCOMPARE(order->itemText(1), QString("Name"));
        click_reference_tab(page, 3);
        const QStringList in_game = reference_rows(page);
        click_reference_row(page, "Buster Blade");
        order->setCurrentIndex(1);
        const QStringList named = reference_rows(page);
        QVERIFY(std::ranges::is_sorted(named, {}, [](const QString& name) { return util::string_tools::fold_case(name.toStdString()); }));
        QCOMPARE(named.size(), in_game.size());
        QCOMPARE(reference_choice(page), QString("Buster Blade"));
        // the choice holds for the other tabs
        click_reference_tab(page, 2);
        QVERIFY(std::ranges::is_sorted(reference_rows(page), {}, [](const QString& name) { return util::string_tools::fold_case(name.toStdString()); }));
        click_reference_tab(page, 3);
        order->setCurrentIndex(0);
        QCOMPARE(reference_rows(page), in_game);
        // a search keeps its own order by kind, the choice waits for the list
        child<QLineEdit>(page, "reference_find")->setText("buster");
        QVERIFY(!order->isEnabled());
        child<QLineEdit>(page, "reference_find")->clear();
        QVERIFY(order->isEnabled());
    }

    void reference_finds_in_all_kinds() {
        reference_page page;
        open_reference_page(page);
        auto* find = child<QLineEdit>(page, "reference_find");
        const auto* list = child<QTreeView>(page, "reference_list");
        QTest::keyClicks(find, "guts jewel");
        QCOMPARE(reference_rows(page), QStringList({"Decorations (2)", "Guts Jewel", "More Guts Jewel"}));
        QVERIFY(reference_indexes(page).at(0).data(reference_list_model::heading_role).toBool());
        QVERIFY(!reference_indexes(page).at(1).data(reference_list_model::heading_role).toBool());
        QVERIFY(list->isExpanded(list->model()->index(0, 0)));
        // a heading cannot be chosen, and the search alone chooses nothing
        QCOMPARE(reference_choice(page), QString());
        click_reference_row(page, "Decorations (2)");
        QCOMPARE(reference_choice(page), QString());
        click_reference_row(page, "Guts Jewel");
        QCOMPARE(reference_choice(page), QString("Guts Jewel"));
        QCOMPARE(find->text(), QString("guts jewel"));
        // as many as the names have it, in the order of the tabs
        find->setText("rathalos");
        const user_data::reference_catalog catalog(*reference()->game, reference_book_of_game());
        const QStringList kinds{"Materials", "Decorations", "Armor", "Weapons", "Quests", "Large Monsters", "Small Monsters", "Zones", "Vendors"};
        QStringList headings;
        for (const user_data::reference_kind kind : user_data::REFERENCE_KINDS) {
            const auto count = std::ranges::count_if(catalog.entries(kind), [](const user_data::reference_entry& entry) { return QString::fromStdString(entry.get_name()).contains("rathalos", Qt::CaseInsensitive); });
            if (count > 0) {
                headings << QString("%1 (%2)").arg(kinds.at(static_cast<int>(kind))).arg(count);
            }
        }
        QCOMPARE(reference_rows(page).filter(QRegularExpression("^(" + kinds.join('|') + ") \\(\\d+\\)$")), headings);
        QVERIFY2(headings == QStringList({"Materials (18)", "Armor (55)", "Weapons (4)", "Quests (7)", "Large Monsters (3)"}), qPrintable(headings.join(", ")));
        find->setText("trenya");
        QCOMPARE(reference_rows(page), QStringList({"Vendors (1)", "Trenya"}));
        find->setText("xyzzy");
        QCOMPARE(empty_title(page, "reference_nothing"), QString("Nothing found"));
        QVERIFY(!list->isVisible());
        // also the tab that is already chosen clears the search
        click_reference_tab(page, 1);
        QCOMPARE(find->text(), QString());
        QVERIFY(list->isVisible());
        QCOMPARE(list->model()->rowCount(), 168);
        QCOMPARE(reference_choice(page), QString("Guts Jewel"));
        find->setText("rathalos");
        find->clear();
        QCOMPARE(list->model()->rowCount(), 168);
        find->setText("rathalos");
        click_reference_tab(page, 0);
        QCOMPARE(find->text(), QString());
        QCOMPARE(list->model()->rowCount(), 1090);
    }

    void reference_goes_back_and_forward() {
        reference_page page;
        open_reference_page(page);
        auto* back = child<QToolButton>(page, "reference_back");
        auto* forward = child<QToolButton>(page, "reference_forward");
        const auto* kinds = child<QTabBar>(page, "reference_kinds");
        // a theme may have no arrows, Windows has no theme
        QVERIFY(!back->icon().isNull() || back->arrowType() == Qt::LeftArrow);
        QVERIFY(!forward->icon().isNull() || forward->arrowType() == Qt::RightArrow);
        QVERIFY(!back->isEnabled() && !forward->isEnabled());
        const QString first = reference_choice(page);
        click_reference_row(page, "Iron Ore");
        QVERIFY(back->isEnabled() && !forward->isEnabled());
        click_reference_tab(page, 3);
        click_reference_row(page, "Buster Blade");
        back->click();
        back->click();
        QCOMPARE(kinds->currentIndex(), 0);
        QCOMPARE(reference_choice(page), QString("Iron Ore"));
        QVERIFY(back->isEnabled() && forward->isEnabled());
        back->click();
        QCOMPARE(reference_choice(page), first);
        QVERIFY(!back->isEnabled());
        forward->click();
        forward->click();
        forward->click();
        QCOMPARE(kinds->currentIndex(), 3);
        QCOMPARE(reference_choice(page), QString("Buster Blade"));
        QVERIFY(!forward->isEnabled());
    }

    void reference_open_keeps_a_search_that_has_it() {
        reference_page page;
        open_reference_page(page);
        const user_data::loaded_game& game = *reference()->game;
        auto* find = child<QLineEdit>(page, "reference_find");
        const auto* kinds = child<QTabBar>(page, "reference_kinds");
        find->setText("rathalos");
        const int helm = armor_record("Rathalos Helm").get_piece()->get_id();
        page.open(shown_thing(user_data::gear_ref(user_data::gear_kind::piece, helm)));
        QCOMPARE(find->text(), QString("rathalos"));
        QCOMPARE(reference_choice(page), QString("Rathalos Helm"));
        QCOMPARE(kinds->currentIndex(), 2);
        page.open(shown_thing(*game.find_item("Iron Ore")));
        QCOMPARE(find->text(), QString());
        QCOMPARE(reference_choice(page), QString("Iron Ore"));
        QCOMPARE(kinds->currentIndex(), 0);
        QCOMPARE(child<QTreeView>(page, "reference_list")->model()->rowCount(), 1090);
        // an item that is a decoration
        page.open(shown_thing(*game.find_item("Guts Jewel")));
        QCOMPARE(kinds->currentIndex(), 1);
        QCOMPARE(reference_choice(page), QString("Guts Jewel"));
        QVERIFY(page.knows(shown_thing(*game.find_item("Guts Jewel"))));
        QVERIFY(!page.knows(shown_thing(*game.find_item("Dummy"))));
        page.open(shown_thing(*game.find_item("Dummy")));
        QCOMPARE(reference_choice(page), QString("Guts Jewel"));
    }

    // a thing opened from elsewhere stands in the middle of the list, a click moves nothing
    void reference_shows_the_opened_row() {
        reference_page page;
        open_reference_page(page);
        const auto* list = child<QTreeView>(page, "reference_list");
        const auto place = [&] { return list->visualRect(list->currentIndex()).center().y(); };
        page.open(shown_thing(*reference()->game->find_item("Iron Ore")));
        const int middle = list->viewport()->height() / 2;
        QVERIFY2(std::abs(place() - middle) < 40, qPrintable(QString::number(place())));
        const int before = list->verticalScrollBar()->value();
        const QModelIndex next = list->model()->index(list->currentIndex().row() + 3, 0);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualRect(next).center());
        QCOMPARE(list->currentIndex(), next);
        QCOMPARE(list->verticalScrollBar()->value(), before);
    }

    // the first thing opened from elsewhere is no second step after a first material
    void reference_opens_before_it_is_shown() {
        reference_page page;
        page.set_game(reference()->game, reference()->icons, game_file());
        page.open(shown_thing(*reference()->game->find_item("Iron Ore")));
        page.show();
        QCOMPARE(reference_choice(page), QString("Iron Ore"));
        QVERIFY(!child<QToolButton>(page, "reference_back")->isEnabled());
    }

    void reference_without_a_game_is_disabled() {
        reference_page page;
        page.show();
        QVERIFY(!page.isEnabled());
        QVERIFY(!page.knows(shown_thing(1)));
        page.open(shown_thing(1));
        page.set_game(reference()->game, reference()->icons, game_file());
        QVERIFY(page.isEnabled());
        QCOMPARE(reference_rows(page).size(), 1090);
        page.set_game(nullptr, game_icons::none(), {});
        QVERIFY(!page.isEnabled());
        QVERIFY(reference_rows(page).isEmpty());
    }

    void reference_tells_why_it_cannot_be_read() {
        const QTemporaryDir folder;
        const QString path = folder.filePath("damaged.sqlite3");
        QVERIFY(QFile::copy(QString::fromStdString(game_file().string()), path));
        {
            common::sqlite_database database = common::sqlite_database::open_for_writing(path.toStdString());
            database.execute("UPDATE MAP_PICTURE SET PIXELS = x'00'");
        }
        reference_page page;
        page.set_game(reference()->game, reference()->icons, path.toStdString());
        page.show();
        QStringList told;
        for (const QLabel* label : page.findChildren<QLabel*>()) {
            told << label->text();
        }
        QVERIFY(told.contains("The game data cannot be read"));
        QVERIFY2(!told.filter("The picture of map").isEmpty(), qPrintable(told.join(" / ")));
    }

    void reference_forgets_the_history_with_a_new_game() {
        reference_page page;
        open_reference_page(page);
        const QString first = reference_choice(page);
        click_reference_row(page, "Iron Ore");
        const auto* back = child<QToolButton>(page, "reference_back");
        // the same game again changes nothing
        page.set_game(reference()->game, reference()->icons, game_file());
        QVERIFY(back->isEnabled());
        QCOMPARE(reference_choice(page), QString("Iron Ore"));
        child<QLineEdit>(page, "reference_find")->setText("ore");
        page.set_game(std::make_shared<const user_data::loaded_game>(*reference()->game), reference()->icons, game_file());
        QVERIFY(!back->isEnabled());
        QCOMPARE(child<QLineEdit>(page, "reference_find")->text(), QString());
        QCOMPARE(reference_choice(page), first);
    }

    void panel_tells_a_material() {
        reference_page page;
        open_reference_page(page);
        const user_data::loaded_game& game = *reference()->game;
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const int horn = *game.find_item("HrdFatlisCrmHorn");
        page.open(shown_thing(horn));
        const QStringList lines = panel->text_lines();
        QCOMPARE(lines.value(0), QString("HrdFatlisCrmHorn"));
        QCOMPARE(lines.value(1), QString::fromStdString(game.get_descriptions().of_item(horn)));
        QVERIFY(lines.contains("Used for (10)"));
        // from the tables themselves
        const common::sqlite_database database = common::sqlite_database::open_read_only(to_path(qEnvironmentVariable("SETSMITH_DB")));
        common::sqlite_statement upgrades = database.prepare("SELECT W.NAME, M.AMOUNT FROM WEAPON_MATERIALS M JOIN WEAPON W ON W.ID = M.WEAPON_ID WHERE M.KIND = 'upgrade' AND M.ITEM_ID = " + std::to_string(horn));
        int count = 0;
        while (upgrades.step()) {
            const QString line = QString("%1 | Upgrade | ×%2").arg(QString::fromStdString(upgrades.column_text(0))).arg(upgrades.column_int(1));
            QVERIFY2(lines.contains(line), qPrintable(line));
            count++;
        }
        QCOMPARE(count, 3);
        QCOMPARE(lines.filter(" | Forge | ×").size(), 7);
        page.open(shown_thing(*game.find_item("Armor Sphere")));
        QVERIFY(panel->text_lines().contains("Used for"));
        QVERIFY(panel->text_lines().contains("Armor upgrades"));
        QVERIFY(panel->text_lines().filter(" | Forge").isEmpty());
    }

    // values, recipes, combinations and draws, evenly over the lists
    void panel_tells_the_same_as_the_tip() {
        reference_page page;
        open_reference_page(page);
        const user_data::loaded_game& game = *reference()->game;
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const user_data::reference_catalog catalog(game, reference_book_of_game());
        const user_data::owned_list nothing({}, {}, {}, {});
        int compared = 0;
        for (const user_data::reference_kind kind : user_data::REFERENCE_KINDS) {
            const std::vector<user_data::reference_entry>& entries = catalog.entries(kind);
            for (std::size_t place = 0; place < entries.size(); place += entries.size() / 50) {
                const std::optional<shown_thing> there = thing_of(entries.at(place).get_subject());
                if (!there) {
                    // only the reference shows it
                    break;
                }
                const shown_thing& thing = *there;
                page.open(entries.at(place).get_subject());
                const QStringList lines = panel->text_lines();
                const thing_tip tip(reference()->game, reference()->icons, thing, nothing, QString(), QSize(1920, 1080), nullptr);
                QStringList expected = tip.text_lines();
                // the panel lists what the tip only counts, and marks there what an item is the key for
                if (const qsizetype counted = expected.indexOf("Material for"); counted >= 0) {
                    expected.remove(counted, 2);
                }
                if (const qsizetype keys = expected.indexOf("Key for"); keys >= 0) {
                    for (const QString& gear : expected.mid(keys + 1)) {
                        QVERIFY2(!lines.filter(QRegularExpression("^key " + QRegularExpression::escape(gear) + " \\| Forge")).isEmpty(), qPrintable(expected.front() + ": " + gear));
                    }
                    expected.resize(keys);
                }
                for (const QString& line : expected) {
                    QVERIFY2(lines.contains(line), qPrintable(expected.front() + ": " + line));
                }
                compared++;
            }
        }
        QVERIFY(compared >= 200);
    }

    // the family of a weapon as a tree, a click on a node opens it
    void panel_draws_the_upgrades() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto& weapons = reference()->game->get_weapons();
        const auto id_of = [&](const char* name) { return weapons.find(name)->get_id(); };
        const auto open = [&](const char* name) { page.open(shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, id_of(name)))); };
        const auto node = [&](const char* name) { return panel->findChild<QFrame*>(QString("weapon_node_%1").arg(id_of(name))); };
        open("Buster Blade");
        QVERIFY(panel->text_lines().contains("Upgrades"));
        QVERIFY(panel->text_lines().contains("Buster Blade → Ravager Blade"));
        QVERIFY(panel->text_lines().contains("Buster Sword+ → Buster Blade"));
        for (const char* name : {"Buster Sword", "Buster Sword+", "Buster Blade", "Cat's Soul", "Ravager Blade", "Lacerator Blade"}) {
            QVERIFY2(node(name) != nullptr, name);
        }
        QVERIFY(node("Buster Sword")->y() < node("Buster Sword+")->y() && node("Buster Sword+")->y() < node("Buster Blade")->y());
        QVERIFY(node("Buster Blade")->y() < node("Ravager Blade")->y() && node("Cat's Soul")->y() == node("Ravager Blade")->y());
        // only the weapon itself stands out, the word Goal belongs to a card
        QVERIFY(node("Buster Blade")->styleSheet().contains(highlight_colour(QApplication::palette()).name()));
        QVERIFY(!node("Ravager Blade")->styleSheet().contains(highlight_colour(QApplication::palette()).name()));
        QVERIFY(node("Buster Blade")->findChild<QLabel*>("node_mark") == nullptr);
        QTest::mouseClick(node("Buster Blade"), Qt::LeftButton);
        QCOMPARE(reference_choice(page), QString("Buster Blade"));
        QTest::mouseClick(node("Ravager Blade"), Qt::LeftButton);
        QCOMPARE(reference_choice(page), QString("Ravager Blade"));
        // no upgrades, no tree
        const user_data::reference_catalog catalog(*reference()->game, reference_book_of_game());
        const auto lone = std::ranges::find_if(weapons.get_weapons(), [&](const data_structures::weapon& one) {
            return weapons.chains_to(one.get_id()).front().size() == 1 && catalog.upgrades_of(one.get_id()).empty();
        });
        open(lone->get_name().c_str());
        QVERIFY(!panel->text_lines().contains("Upgrades"));
        QVERIFY(panel->findChild<weapon_family*>() == nullptr);
    }

    // as wide as the window opens with
    void a_narrow_page_cuts_nothing_off() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto* list = child<QTreeView>(page, "reference_list");
        const auto& game = *reference()->game;
        const auto weapon = [&](const char* name) { return shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, game.get_weapons().find(name)->get_id())); };
        page.resize(552, 700);
        QCoreApplication::processEvents();
        QVERIFY2(list->width() <= 200, qPrintable(QString::number(list->width())));
        const user_data::reference_catalog catalog(game, reference_book_of_game());
        const auto places = [&] { return std::pair(panel->findChild<gear_stats*>()->geometry(), panel->findChildren<reference_link*>().front()->geometry()); };
        QStringList cut;
        for (const auto kind : user_data::REFERENCE_KINDS) {
            // what every rank gathers in a zone does not fit, one rank does
            child<QComboBox>(page, "reference_rank")->setCurrentText(kind == user_data::reference_kind::zone ? "High rank" : "All ranks");
            const auto& entries = catalog.entries(kind);
            for (std::size_t index = 0; index < entries.size(); index += kind == user_data::reference_kind::vendor ? 1 : kind < user_data::reference_kind::quest ? 7 : 3) {
                page.open(entries[index].get_subject());
                QCoreApplication::processEvents();
                if (panel->horizontalScrollBar()->maximum() > 0) {
                    cut << QString::fromStdString(entries[index].get_name()) + " " + QString::number(panel->horizontalScrollBar()->maximum());
                }
            }
        }
        QVERIFY2(cut.isEmpty(), qPrintable(QString::number(cut.size()) + ": " + cut.mid(0, 12).join(", ")));
        // the names have the list for themselves
        const auto note = [&] {
            page.open(catalog.entries(user_data::reference_kind::armor).front().get_subject());
            QCoreApplication::processEvents();
            QStyleOptionViewItem row;
            row.rect = list->visualRect(list->currentIndex());
            return reference_row_delegate::note_of(row, list->currentIndex());
        };
        QCOMPARE(note(), QString());
        page.open(weapon("Buster Blade"));
        QCoreApplication::processEvents();
        QVERIFY(places().first.bottom() < places().second.top());
        // beside each other as soon as there is room
        page.resize(1000, 700);
        QCoreApplication::processEvents();
        QVERIFY(places().first.right() < places().second.left());
        QVERIFY(list->width() >= 280);
        // with room no name is cut, and an amount stays by its name
        for (const reference_link* link : panel->findChildren<reference_link*>()) {
            QCOMPARE(link->fontMetrics().elidedText(link->get_name(), Qt::ElideRight, link->name_place().width()), link->get_name());
        }
        const auto labels = panel->findChildren<QLabel*>();
        const auto amount = std::ranges::find_if(labels, [](const QLabel* label) { return label->text() == QString::fromUtf8("×6"); });
        QVERIFY(amount != labels.end());
        QVERIFY((*amount)->geometry().right() < places().second.left() + 220);
        // the width the user gave the list stays
        auto* split = child<QSplitter>(page, "reference_split");
        QTest::mousePress(split->handle(1), Qt::LeftButton, {}, QPoint(1, 50));
        QTest::mouseMove(split->handle(1), QPoint(-60, 50));
        QTest::mouseRelease(split->handle(1), Qt::LeftButton, {}, QPoint(1, 50));
        const int chosen = split->sizes().front();
        QVERIFY(chosen < 280);
        QCOMPARE(note(), QString("Head"));
        page.resize(1100, 700);
        QCoreApplication::processEvents();
        QCOMPARE(split->sizes().front(), chosen);
    }

    // the widest one: the weapon in the middle, children below their own parent, no two nodes over each other
    void panel_draws_a_wide_family() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto& weapons = reference()->game->get_weapons();
        const int blade = weapons.find("Bone Blade")->get_id();
        page.open(shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, blade)));
        QCoreApplication::processEvents();
        const auto* area = panel->findChild<weapon_family*>();
        const auto* tree = area->findChild<weapon_tree_view*>();
        QVERIFY(tree->width() > area->viewport()->width());
        QVERIFY(area->width() <= panel->viewport()->width());
        QVERIFY(panel->horizontalScrollBar()->maximum() == 0);
        QCOMPARE(area->verticalScrollBar()->maximum(), 0);
        const auto* own = tree->findChild<QFrame*>(QString("weapon_node_%1").arg(blade));
        const auto off_centre = [&] { return own->mapTo(area->viewport(), own->rect().center()).x() - area->viewport()->width() / 2; };
        QVERIFY2(std::abs(off_centre()) <= 2, qPrintable(QString::number(off_centre())));
        // a wider window keeps it there, until the user scrolls
        page.resize(page.width() + 200, page.height());
        QCoreApplication::processEvents();
        QVERIFY2(std::abs(off_centre()) <= 2, qPrintable(QString::number(off_centre())));
        area->horizontalScrollBar()->triggerAction(QAbstractSlider::SliderToMinimum);
        page.resize(page.width() - 200, page.height());
        QCoreApplication::processEvents();
        QCOMPARE(area->horizontalScrollBar()->value(), 0);
        const QList<QFrame*> nodes = tree->findChildren<QFrame*>(QRegularExpression("^weapon_node_"));
        QCOMPARE(nodes.size(), 92);
        // the background pulls it sideways
        const int before = area->horizontalScrollBar()->value();
        const QPoint start(area->viewport()->width() / 2, 2);
        QVERIFY(tree->childAt(tree->mapFrom(area->viewport(), start)) == nullptr);
        QTest::mousePress(area->viewport(), Qt::LeftButton, {}, start);
        QTest::mouseMove(area->viewport(), start - QPoint(60, 0));
        QTest::mouseRelease(area->viewport(), Qt::LeftButton, {}, start - QPoint(60, 0));
        QCOMPARE(area->horizontalScrollBar()->value(), before + 60);
    }

    // held by a weapon the tree is pulled too, only a click opens it
    void pulling_by_a_weapon_opens_nothing() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto& weapons = reference()->game->get_weapons();
        page.open(shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, weapons.find("Bone Blade")->get_id())));
        QCoreApplication::processEvents();
        const auto* area = panel->findChild<weapon_family*>();
        const auto node = [&](const char* name) { return area->findChild<QFrame*>(QString("weapon_node_%1").arg(weapons.find(name)->get_id())); };
        const auto move = [&](QWidget* widget, const QEvent::Type type, const QPoint& global) {
            const Qt::MouseButton button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
            const Qt::MouseButtons buttons = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton;
            QMouseEvent event(type, widget->mapFromGlobal(QPointF(global)), global, button, buttons, Qt::NoModifier);
            QApplication::sendEvent(widget, &event);
        };
        for (const char* name : {"Bone Blade+", "Bone Blade"}) {
            QFrame* held = node(name);
            const int before = area->horizontalScrollBar()->value();
            const QPoint start = held->mapToGlobal(held->rect().center());
            move(held, QEvent::MouseButtonPress, start);
            QCOMPARE(area->viewport()->cursor().shape(), Qt::ClosedHandCursor);
            for (const int step : {20, 60, 100}) {
                move(held, QEvent::MouseMove, start - QPoint(step, 0));
            }
            QCOMPARE(area->horizontalScrollBar()->value(), before + 100);
            move(held, QEvent::MouseButtonRelease, start - QPoint(100, 0));
            QCOMPARE(reference_choice(page), QString("Bone Blade"));
            QCOMPARE(area->viewport()->cursor().shape(), Qt::OpenHandCursor);
            // the pull is over
            move(held, QEvent::MouseMove, start);
            QCOMPARE(area->horizontalScrollBar()->value(), before + 100);
        }
        // a click on its own weapon leaves the open hand, one on another opens it, a small tremble does not matter
        QTest::mouseClick(node("Bone Blade"), Qt::LeftButton);
        QCOMPARE(area->viewport()->cursor().shape(), Qt::OpenHandCursor);
        QFrame* other = node("Bone Blade+");
        const QPoint start = other->mapToGlobal(other->rect().center());
        move(other, QEvent::MouseButtonPress, start);
        move(other, QEvent::MouseMove, start + QPoint(2, 0));
        move(other, QEvent::MouseButtonRelease, start + QPoint(2, 0));
        QCOMPARE(reference_choice(page), QString("Bone Blade+"));
    }

    // the first thing asked for from a card is the first of the history, and stands in the middle of the list
    void first_shift_click_starts_the_history() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.resize(1500, 1000);
        window.show();
        auto* place = new QLabel("place", child<QTabWidget>(window, "right_tabs")->currentWidget());
        show_gear(place, shown_thing(*reference()->game->find_item("Machalite Ore")));
        place->show();
        QTest::mouseClick(place, Qt::LeftButton, Qt::ShiftModifier);
        QCoreApplication::processEvents();
        const auto& page = *child<reference_page>(window, "reference_page");
        QCOMPARE(reference_choice(page), QString("Machalite Ore"));
        QVERIFY(!child<QToolButton>(page, "reference_back")->isEnabled());
        const auto* list = child<QTreeView>(page, "reference_list");
        const int middle = list->visualRect(list->currentIndex()).center().y();
        QVERIFY2(std::abs(middle - list->viewport()->height() / 2) < 40, qPrintable(QString::number(middle)));
    }

    void wheel_over_a_count_scrolls_the_add_list() {
        QTemporaryDir directory;
        owned_page owned;
        open_owned_page(owned, directory);
        owned.show();
        child<QPushButton>(*child<QTabWidget>(owned, "owned_kinds")->widget(0), "owned_add")->click();
        auto* dialog = child<QDialog>(owned, "owned_add_dialog");
        auto* names = child<QListWidget>(*dialog, "names");
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, names->visualItemRect(names->item(1)).center());
        auto* count = names->itemWidget(names->item(1))->findChild<QSpinBox*>();
        count->setValue(5);
        QVERIFY(names->verticalScrollBar()->maximum() > 0);
        QTest::wheelEvent(dialog->windowHandle(), count->mapTo(dialog, count->rect().center()), QPoint(0, -120));
        QCoreApplication::processEvents();
        QCOMPARE(count->value(), 5);
        QVERIFY(names->verticalScrollBar()->value() > 0);
        dialog->reject();
    }

    // no two nodes over each other, and a line is shared only by weapons that become the same ones
    // of every weapon in its family, of some among the ways on a card
    void tree_nodes_show_the_element() {
        const auto& weapons = reference()->game->get_weapons();
        const user_data::reference_catalog catalog(*reference()->game, reference_book_of_game());
        const auto next = [&](const int id) -> const std::vector<int>& { return catalog.upgrades_of(id); };
        weapon_tree_view family(reference()->game, reference()->icons);
        weapon_tree_view ways(reference()->game, reference()->icons);
        std::set<std::size_t> amounts;
        QStringList wrong;
        for (const data_structures::weapon& weapon : weapons.get_weapons()) {
            const int id = weapon.get_id();
            const std::size_t expected = reference()->game->weapon_stats_of(id).get_attributes().size();
            amounts.insert(expected);
            const user_data::weapon_tree_layout layout = user_data::layout_around(weapons.chains_to(id), next);
            family.show_family(layout, id);
            std::vector<const weapon_tree_view*> drawn = {&family};
            if (id % 20 == 0) {
                ways.show_tree(layout, id, {id}, {}, id);
                drawn.push_back(&ways);
            }
            for (const weapon_tree_view* view : drawn) {
                const auto* node = view->findChild<QFrame*>(QString("weapon_node_%1").arg(id));
                const QList<QLabel*> marks = node->findChildren<QLabel*>("node_attribute");
                if (static_cast<std::size_t>(marks.size()) != expected || std::ranges::any_of(marks, [](const QLabel* mark) { return mark->pixmap().isNull(); })) {
                    wrong.push_back(QString::fromStdString(weapon.get_name()));
                }
            }
        }
        QCOMPARE(wrong, QStringList());
        QCOMPARE(amounts, (std::set<std::size_t>{0, 1, 2}));
    }

    void every_family_is_drawn_clearly() {
        const auto& weapons = reference()->game->get_weapons();
        const user_data::reference_catalog catalog(*reference()->game, reference_book_of_game());
        const auto next = [&](const int id) -> const std::vector<int>& { return catalog.upgrades_of(id); };
        weapon_tree_view view(reference()->game, reference()->icons);
        struct run {
            bool level;
            double at;
            double first;
            double last;
            int from;
            std::set<int> targets;
        };
        QStringList bad;
        for (const data_structures::weapon& weapon : weapons.get_weapons()) {
            const user_data::weapon_tree_layout layout = user_data::layout_around(weapons.chains_to(weapon.get_id()), next);
            view.show_family(layout, weapon.get_id());
            bool good = true;
            std::vector<QRect> nodes;
            for (const user_data::weapon_tree_node& node : layout.get_nodes()) {
                nodes.push_back(view.findChild<QFrame*>(QString("weapon_node_%1").arg(node.get_weapon_id()))->geometry());
                good = good && view.rect().contains(nodes.back());
                good = good && std::ranges::none_of(nodes | std::views::take(nodes.size() - 1), [&](const QRect& other) { return other.intersects(nodes.back()); });
            }
            std::vector<run> runs;
            const auto paths = view.edge_paths();
            for (const auto& [edge, line] : paths) {
                std::set<int> targets;
                for (const auto& [other, unused] : paths) {
                    if (other.first == edge.first) {
                        targets.insert(other.second);
                    }
                }
                for (int index = 1; index < line.elementCount(); index++) {
                    const QPointF one = line.elementAt(index - 1);
                    const QPointF two = line.elementAt(index);
                    // a line does not go through a node
                    const QRectF box = QRectF(one, two).normalized().adjusted(-0.5, -0.5, 0.5, 0.5);
                    good = good && std::ranges::none_of(nodes, [&](const QRect& node) { return QRectF(node).adjusted(1, 1, -1, -1).intersects(box); });
                    // past the first turn a line belongs to its target alone
                    const std::set<int> ends = index <= 2 ? targets : std::set{edge.second};
                    if (one.y() == two.y() && one.x() != two.x()) {
                        // a step of a pixel looks crooked
                        good = good && std::abs(one.x() - two.x()) > 2;
                        runs.emplace_back(true, one.y(), std::min(one.x(), two.x()), std::max(one.x(), two.x()), edge.first, ends);
                    }
                    else if (one.y() != two.y()) {
                        runs.emplace_back(false, one.x(), std::min(one.y(), two.y()), std::max(one.y(), two.y()), edge.first, ends);
                    }
                }
            }
            for (const run& one : runs) {
                for (const run& other : runs) {
                    good = good && (one.from == other.from || one.targets == other.targets || one.level != other.level || one.at != other.at || one.last < other.first || other.last < one.first);
                }
            }
            if (!good) {
                bad << QString::fromStdString(weapon.get_name());
            }
        }
        QVERIFY2(bad.isEmpty(), qPrintable(QString::number(bad.size()) + ": " + bad.mid(0, 5).join(", ")));
    }

    // two weapons that become each other
    void panel_draws_an_upgrade_back() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto& weapons = reference()->game->get_weapons();
        for (const char* name : {"Azure Ogre Sword", "Ultimus Heaven&Earth"}) {
            page.open(shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, weapons.find(name)->get_id())));
            QVERIFY(panel->text_lines().contains("Azure Ogre Sword → Ultimus Heaven&Earth"));
            QVERIFY(panel->text_lines().contains("Ultimus Heaven&Earth → Azure Ogre Sword"));
            QVERIFY(panel->text_lines().contains("Ultimus Heaven&Earth → Dual Dragon Ultimus+"));
            const auto* tree = panel->findChild<weapon_tree_view*>();
            const QRectF ground = tree->rect();
            for (const auto& [edge, line] : tree->edge_paths()) {
                // a straight line has no width
                QVERIFY(ground.contains(line.boundingRect().adjusted(-0.5, 0, 0.5, 0)));
            }
            // one line with an arrow at each end
            QCOMPARE(static_cast<qsizetype>(tree->edge_paths().size()), panel->text_lines().filter(" → ").size() - 1);
        }
    }

    void panel_links_go_everywhere() {
        reference_page page;
        open_reference_page(page);
        const user_data::loaded_game& game = *reference()->game;
        const auto* panel = child<reference_panel>(page, "reference_panel");
        // the most used one
        QElapsedTimer timer;
        timer.start();
        page.open(shown_thing(*game.find_item("Machalite Ore")));
        page.grab();
        qInfo("the longest panel is drawn in %lld ms", timer.elapsed());
        QVERIFY(panel->text_lines().contains("Used for (261)"));
        panel->verticalScrollBar()->setValue(2000);
        QCOMPARE(panel->scroll(), 2000);
        const auto at_link = [&](const QString& name) {
            const link_table* table = table_of(*panel, table_kind::uses);
            for (int row = 0; row < table->model()->rowCount(); row++) {
                for (int column = 0; column < 2; column++) {
                    if (const QModelIndex index = table->model()->index(row, column); index.data().toString() == name) {
                        return std::pair(table->viewport(), table->visualRect(index).topLeft() + QPoint(30, 8));
                    }
                }
            }
            return std::pair(static_cast<QWidget*>(nullptr), QPoint());
        };
        QTest::mouseClick(at_link("Buster Blade").first, Qt::LeftButton, {}, at_link("Buster Blade").second);
        QCOMPARE(reference_choice(page), QString("Buster Blade"));
        QCOMPARE(panel->text_lines().value(0), QString("Buster Blade"));
        QCOMPARE(panel->scroll(), 0);
        QTest::mouseClick(reference_link_to(page, "Buster Sword+"), Qt::LeftButton);
        QCOMPARE(reference_choice(page), QString("Buster Sword+"));
        auto* back = child<QToolButton>(page, "reference_back");
        back->click();
        QCOMPARE(panel->text_lines().value(0), QString("Buster Blade"));
        back->click();
        QCOMPARE(panel->text_lines().value(0), QString("Machalite Ore"));
        QCOMPARE(panel->scroll(), 2000);
        // a press that leaves the link opens nothing
        const auto [table, place] = at_link("Buster Blade");
        QTest::mousePress(table, Qt::LeftButton, {}, place);
        QTest::mouseRelease(table, Qt::LeftButton, {}, QPoint(-20, -20));
        QTest::mouseClick(table, Qt::RightButton, {}, place);
        QCOMPARE(reference_choice(page), QString("Machalite Ore"));
    }

    // a click on a heading opens the group, the quests stay as the user left them
    void groups_of_quests_fold() {
        reference_page page;
        open_reference_page(page);
        click_reference_tab(page, 4);
        const auto* list = child<QTreeView>(page, "reference_list");
        const auto open = [&] {
            QStringList out;
            for (int row = 0; row < list->model()->rowCount(); row++) {
                if (const QModelIndex heading = list->model()->index(row, 0); list->isExpanded(heading)) {
                    out << heading.data(reference_list_model::group_role).toString();
                }
            }
            return out;
        };
        // all of them are seen first, the panel has the first quest
        QCOMPARE(open(), QStringList());
        const QString first = reference_choice(page);
        QVERIFY(!first.isEmpty());
        click_reference_row(page, reference_rows(page).filter("Nekoht").front());
        QCOMPARE(open(), QStringList("Nekoht"));
        QCOMPARE(reference_choice(page), first);
        // the keys do it too
        QTest::keyClick(list->viewport(), Qt::Key_Down);
        QVERIFY(reference_choice(page) != first);
        click_reference_tab(page, 0);
        click_reference_tab(page, 4);
        QVERIFY(open().contains("Nekoht"));
        // a quest opened from elsewhere is seen
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 3009));
        QVERIFY(open().contains("Guild G Rank"));
        QCOMPARE(reference_choice(page), QString("Hypno, Hypno!"));
        child<QComboBox>(page, "reference_rank")->setCurrentText("G rank");
        QVERIFY(open().contains("Guild G Rank"));
        // a search opens all it found and leaves the quests as they were
        child<QComboBox>(page, "reference_rank")->setCurrentText("All ranks");
        const QStringList before = open();
        child<QLineEdit>(page, "reference_find")->setText("hypno");
        QCOMPARE(open().size(), list->model()->rowCount());
        child<QLineEdit>(page, "reference_find")->clear();
        QCOMPARE(open(), before);
        click_reference_row(page, reference_rows(page).filter("Guild G Rank").front());
        QVERIFY(!open().contains("Guild G Rank"));
    }

    // the headings of the quests in their order with the givers below them
    void village_and_guild_quests_stay_apart() {
        reference_page page;
        open_reference_page(page);
        click_reference_tab(page, 4);
        const user_data::reference_book book = reference_book_of_game();
        const auto* list = child<QTreeView>(page, "reference_list");
        const auto headings = [&] {
            QStringList out;
            QString giver;
            for (const QModelIndex& index : reference_indexes(page)) {
                if (index.data(reference_list_model::heading_role).toBool()) {
                    out << index.data().toString().section(" (", 0, 0);
                    continue;
                }
                const auto subject = static_cast<const reference_list_model*>(list->model())->subject_at(index);
                const bool of_village = book.quest(subject->get_id()).get_sign().get_giver() == user_data::quest_giver::village;
                if (of_village != (out.back() == "Village")) {
                    out << "a quest of another giver";
                }
            }
            return out;
        };
        QCOMPARE(headings(), (QStringList{"Village", "Nekoht", "Guild Low Rank", "Guild High Rank", "Guild G Rank", "Event", "Challenge", "Treasure Hunt", "Training"}));
        QVERIFY(!child<QComboBox>(page, "reference_order")->isVisible());
        child<QComboBox>(page, "reference_rank")->setCurrentText("High rank");
        QCOMPARE(headings(), (QStringList{"Village", "Nekoht", "Guild High Rank", "Event"}));
        const auto note_of = [&](const QString& name) { return reference_indexes(page).value(reference_rows(page).indexOf(name)).data(reference_list_model::note_role).toString(); };
        QCOMPARE(note_of("High Altitude King"), QString());
        child<QComboBox>(page, "reference_rank")->setCurrentText("All ranks");
        QCOMPARE(note_of("The Carnivorous Leader"), QString("Hunting ★2"));
        QVERIFY(note_of("JUMP: Red Rumble Roundup").endsWith(" G2"));
        QCOMPARE(note_of("Mountain Herb Picking"), QString("Gathering ★1"));
        // a search has them under one heading, each with its giver
        child<QLineEdit>(page, "reference_find")->setText("carnivorous leader");
        QCOMPARE(reference_rows(page).front(), QString("Quests (1)"));
        QCOMPARE(note_of("The Carnivorous Leader"), QString("Village ★2"));
        click_reference_tab(page, 0);
        QVERIFY(child<QComboBox>(page, "reference_order")->isVisible());
    }

    void panel_tells_a_quest() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
        const QStringList lines = panel->text_lines();
        QCOMPARE(lines.value(0), QString("The Carnivorous Leader"));
        for (const QString line : {"Given by Village ★2", "Rank Low rank", "Goal Hunt the Giadrome", "Penalty 300z", "Hunting Quest", "Reward: 900z", "ContractFee: 150z", "Time Limit: 50 mins", "Location: SnwyMntains(Day)", "Main Monsters: Giadrome Giaprey", "Special Conditions: No", "Quest Level: ★★", "Fail Condition: Reward Zero Time Over", "Client: Pokke Village Chief", "Rewards", "Reward | Giadrome Claw | Always", "Screamer | ×2 | 28%", "Supply Box", "Map | ×1", "Poison Coating | ×15"}) {
            QVERIFY2(lines.contains(line), qPrintable(line + " in " + lines.join(" / ")));
        }
        QCOMPARE(lines.filter("Quest Details: It seems that I can trust you with a difficult job").size(), 1);
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 1220));
        QVERIFY(!panel->text_lines().filter(QRegularExpression("^Reward for 4 Hunted \\| ")).isEmpty() && !panel->text_lines().filter(QRegularExpression("^Extra Reward \\| ")).isEmpty());
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 22001));
        QVERIFY(!panel->text_lines().filter(QRegularExpression("^Reward Within 5 min \\| ")).isEmpty());
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 3230));
        QVERIFY(!panel->text_lines().filter(QRegularExpression("^Reward If Slain \\| ")).isEmpty() && panel->text_lines().contains("Special Conditions: HR 9 Or Above Only"));
        // 11 stars of the guild are three of G rank, those of the village stay stars
        const auto stars_of = [&](const user_data::quest_giver giver, const int stars) {
            for (const auto& [id, quest] : reference_book_of_game().get_quests()) {
                if (quest.get_sign().get_giver() == giver && quest.get_sign().get_stars() == stars) {
                    page.open(user_data::reference_subject(user_data::reference_kind::quest, id));
                    return panel->text_lines().filter("Quest Level: ").value(0).mid(13);
                }
            }
            return QString();
        };
        QCOMPARE(stars_of(user_data::quest_giver::guild, 11), QString("G★★★"));
        QCOMPARE(stars_of(user_data::quest_giver::guild, 8), QString("★★★★★★★★"));
        QCOMPARE(stars_of(user_data::quest_giver::nekoht, 9), QString("★★★★★★★★★"));
    }

    void card_of_a_quest_shows_the_pages_it_has_room_for() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        quest_details details(data, 10104, {287}, nullptr);
        auto* card = child<quest_card>(details, "quest_card");
        auto* back = child<QToolButton>(details, "card_back");
        auto* forward = child<QToolButton>(details, "card_next");
        const auto fits = [&](const int width) {
            details.fit(width);
            QVERIFY2(card->width() <= width, qPrintable(QString("%1 in %2").arg(card->width()).arg(width)));
        };
        fits(1400);
        QCOMPARE(card->get_shown(), 3);
        QVERIFY(back->isHidden() && forward->isHidden());
        fits(343);
        QCOMPARE(card->get_shown(), 1);
        QVERIFY(!back->isHidden() && !back->isEnabled() && forward->isEnabled());
        const QImage front = card->grab().toImage();
        forward->click();
        QCOMPARE(card->get_first(), 1);
        QVERIFY(front != card->grab().toImage() && back->isEnabled());
        QTest::mouseClick(card, Qt::LeftButton);
        QCOMPARE(card->get_first(), 2);
        QVERIFY(!forward->isEnabled());
        // a wider panel has room for the ones before it
        fits(800);
        QCOMPARE(card->get_shown(), 2);
        QCOMPARE(card->get_first(), 1);
        fits(343);
        forward->click();
        QTest::mouseClick(card, Qt::LeftButton);
        QCOMPARE(card->get_first(), 0);
        fits(200);
        QCOMPARE(card->get_shown(), 1);
        // the game writes CLEAR!! on it
        quest_details open(data, 10104, {321}, nullptr);
        open.fit(343);
        QVERIFY(front != child<quest_card>(open, "quest_card")->grab().toImage());
    }

    // no name or line of a quest is pressed until it cannot be read
    void every_card_has_room_for_its_texts() {
        const user_data::reference_book& book = reference_book_of_game();
        for (const auto& [id, quest] : book.get_quests()) {
            const quest_card card(book, id, true, nullptr);
            QVERIFY2(card.narrowest_text() > 0.8, qPrintable(QString("%1 keeps %2").arg(QString::fromStdString(quest.get_texts().get_name())).arg(card.narrowest_text())));
        }
    }

    // the title of every table of its materials
    static QStringList ranks_of_materials(const reference_panel& panel) {
        QStringList out;
        for (const link_table* const table : panel.widget()->findChildren<link_table*>("creature_gains")) {
            out << table->model()->index(0, 0).data().toString();
        }
        return out;
    }

    void panel_tells_a_monster() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto expect = [&](const std::vector<QString>& lines) {
            for (const QString& line : lines) {
                QVERIFY2(panel->text_lines().contains(line), qPrintable(line + " in " + panel->text_lines().join(" / ")));
            }
        };
        page.open(user_data::reference_subject(user_data::reference_kind::large_monster, 11));
        const auto number = [](const int value) { return QLocale().toString(value); };
        QCOMPARE(panel->text_lines().value(0), QString("Rathalos"));
        expect({"Weak to Ice 40, Water 30, Dragon 30, Fire 15, Thunder 15", "Part | Cut | Impact | Shot | Fire element | Water element | Thunder element | Ice element | Dragon element", "High rank | " + number(1920) + "–" + number(4320), "Materials", "High rank"});
        QVERIFY(!panel->text_lines().filter(QRegularExpression("^Head broken \\| ")).isEmpty() && !panel->text_lines().filter(QRegularExpression("Rathalos Plate \\| .*12%$")).isEmpty());
        const QStringList lines = panel->text_lines();
        QVERIFY(!lines.filter("Poison | ").isEmpty() && !lines.filter("Stun | ").isEmpty() && !lines.filter("Quests (").isEmpty());
        QVERIFY(!lines.filter("Head | ").isEmpty() && !lines.filter("Wings | ").isEmpty());
        // the rank leaves only its materials and quests
        child<QComboBox>(page, "reference_rank")->setCurrentText("G rank");
        QCOMPARE(ranks_of_materials(*panel), QStringList("G rank"));
        QVERIFY(panel->text_lines().filter("Village ★").isEmpty());
        child<QComboBox>(page, "reference_rank")->setCurrentText("All ranks");
        page.open(user_data::reference_subject(user_data::reference_kind::large_monster, 2));
        for (const char* way : {"Head broken 1", "Head broken 2", "Head broken 3"}) {
            QVERIFY(!panel->text_lines().filter(QRegularExpression(QString("^%1 \\| ").arg(way))).isEmpty());
        }
        // a small one has a body and only what is carved
        page.open(user_data::reference_subject(user_data::reference_kind::small_monster, 16));
        QVERIFY(!panel->text_lines().filter("Body | ").isEmpty() && !panel->text_lines().contains("Capture"));
        // a quest shows its monsters and a click on one opens it
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
        expect({"Monsters"});
        QVERIFY(!panel->text_lines().filter(QRegularExpression("^Giadrome \\| .* HP$")).isEmpty());
    }

    void panel_tells_what_breaks() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const user_data::reference_book book = reference_book_of_game();
        const auto rows_of = [&](const std::string& name) {
            for (const auto& [id, creature] : book.get_creatures()) {
                if (creature.get_name() == name) {
                    page.open(book.subject_of_creature(id));
                    drop_old_panels();
                    const auto* table = panel->widget()->findChild<link_table*>("creature_breaks");
                    return table != nullptr ? panel->text_lines().mid(panel->text_lines().indexOf("Breakable Parts") + 1, table->model()->rowCount() - 1) : QStringList();
                }
            }
            return QStringList("no such monster");
        };
        QCOMPARE(rows_of("Rathalos"), QStringList({"Head | 2 flinches", "Wings | 1 flinch", "Tail | 1 flinch | cut, falls off"}));
        QCOMPARE(rows_of("Rajang").back(), QString("Tail | 1 flinch | cut + ice element, falls off"));
        // the element has its icon
        const auto marks = [&] {
            const auto* table = panel->widget()->findChild<link_table*>("creature_breaks");
            QStringList out;
            for (int row = 0; row < table->model()->rowCount(); row++) {
                if (const table_cell* cell = table->get_rows().cell_at(table->model()->index(row, 2)); cell != nullptr && !cell->get_mark().isNull()) {
                    out << cell->get_text();
                }
            }
            return out;
        };
        QCOMPARE(marks(), QStringList({"cut + ice element, falls off"}));
        QVERIFY(!rows_of("Chameleos").isEmpty());
        QCOMPARE(marks().size(), 1);
        QVERIFY(!rows_of("Rathalos").isEmpty());
        QCOMPARE(marks(), QStringList());
        QCOMPARE(rows_of("Fatalis").front(), QString("Head | 1, 2, 3 flinches"));
        QCOMPARE(rows_of("Kushala Daora").front(), QString("Head | 2 flinches | below 60% health"));
        QCOMPARE(rows_of("Daimyo Hermitaur").back(), QString("Claws | 2 flinches | each of them"));
        QCOMPARE(rows_of("Kirin"), QStringList());
        QCOMPARE(rows_of("Velociprey"), QStringList());
    }

    // everything the hunter has to slay, in the list and above the quest
    void quests_show_their_targets() {
        reference_page page;
        open_reference_page(page);
        click_reference_tab(page, 4);
        const user_data::reference_book book = reference_book_of_game();
        const auto* model = child<QTreeView>(page, "reference_list")->model();
        std::map<int, int> shown;
        for (int group = 0; group < model->rowCount(); group++) {
            const QModelIndex heading = model->index(group, 0);
            QVERIFY(target_marks_in(heading.data(reference_list_model::targets_role)).empty());
            for (int row = 0; row < model->rowCount(heading); row++) {
                const QModelIndex index = model->index(row, 0, heading);
                const int id = qobject_cast<const reference_list_model*>(model)->subject_at(index)->get_id();
                const std::vector<user_data::quest_target>& targets = book.quest(id).get_targets();
                const std::vector<target_mark> marks = target_marks_in(index.data(reference_list_model::targets_role));
                QCOMPARE(marks.size(), targets.size());
                for (std::size_t number = 0; number < marks.size(); number++) {
                    QVERIFY(!marks[number].get_icon().isNull());
                    QCOMPARE(marks[number].get_count(), targets[number].get_count());
                }
                shown[static_cast<int>(targets.size())]++;
            }
        }
        QVERIFY(shown[0] > 50 && shown[1] > 300 && shown[2] > 20 && shown[4] > 0);
        const auto heads_of = [&](const int quest) {
            page.open(user_data::reference_subject(user_data::reference_kind::quest, quest));
            drop_old_panels();
            QStringList out;
            for (const QWidget* one : child<reference_panel>(page, "reference_panel")->widget()->findChildren<QWidget*>("quest_target")) {
                out << one->toolTip();
            }
            return out;
        };
        const auto quest_with = [&](const std::string& goal) { return std::ranges::find_if(book.get_quests(), [&](const auto& one) { return one.second.get_texts().get_goal().starts_with(goal); })->first; };
        QCOMPARE(heads_of(10104), QStringList({"Giadrome"}));
        QCOMPARE(heads_of(quest_with("Slay 15 Blangos")), QStringList({"Blango ×15"}));
        const auto many = std::ranges::max_element(book.get_quests(), {}, [](const auto& one) { return one.second.get_targets().size(); });
        QCOMPARE(static_cast<std::size_t>(heads_of(many->first).size()), many->second.get_targets().size());
        // the map stands for a quest without one
        QCOMPARE(heads_of(4001), QStringList());
    }

    void list_shows_the_weakness() {
        reference_page page;
        open_reference_page(page);
        click_reference_tab(page, 5);
        const auto* model = child<QTreeView>(page, "reference_list")->model();
        const auto marks_of = [&](const QString& name) { return reference_indexes(page).value(reference_rows(page).indexOf(name)).data(reference_list_model::weakness_role).toList().size(); };
        QCOMPARE(marks_of("Rathalos"), 1);
        QCOMPARE(marks_of("Tigrex"), 1);
        QCOMPARE(marks_of("Plesioth"), 2);
        QVERIFY(reference_rows(page).contains("Rajang (Child of Destruction)"));
        QVERIFY(!child<QComboBox>(page, "reference_order")->isVisibleTo(&page));
        click_reference_tab(page, 4);
        QVERIFY(model->index(0, 0, model->index(0, 0)).data(reference_list_model::weakness_role).toList().isEmpty());
    }

    void account_item_tells_its_points() {
        reference_page page;
        open_reference_page(page);
        page.open(shown_thing(*reference()->game->find_item("Khezu Whelp")));
        QVERIFY(child<reference_panel>(page, "reference_panel")->text_lines().contains("Pokke Points 400"));
    }

    void panel_tells_where_a_material_comes_from() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(shown_thing(*reference()->game->find_item("Rathalos Plate")));
        const QStringList lines = panel->text_lines();
        QVERIFY(lines.contains("Rarity 5") && lines.contains("Carry 99") && lines.contains("Sells for " + QLocale().toString(4850) + "z"));
        QVERIFY(lines.filter(QRegularExpression("^Pokke Points \\d")).isEmpty());
        QVERIFY(lines.contains("Quest rewards (4)") && lines.contains("Rathalos | High rank | Tail | ×1 | 12%"));
        // a click on a quest of the table opens it
        auto* table = panel->widget()->findChild<link_table*>();
        QVERIFY(table != nullptr);
        const QModelIndex quest = table->model()->index(2, 0);
        QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualRect(quest).topLeft() + QPoint(30, 8));
        QCOMPARE(child<QTabBar>(page, "reference_kinds")->currentIndex(), 4);
        QCOMPARE(reference_choice(page), lines.at(lines.indexOf("Quest rewards (4)") + 1).section(" | ", 0, 0));
        // the free room beside the name is no link
        page.open(shown_thing(*reference()->game->find_item("Rathalos Plate")));
        table = panel->widget()->findChild<link_table*>();
        QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualRect(table->model()->index(2, 3)).center());
        QCOMPARE(reference_choice(page), QString("Rathalos Plate"));
    }

    void rank_hides_rows_and_quests() {
        reference_page page;
        open_reference_page(page);
        auto* rank = child<QComboBox>(page, "reference_rank");
        QCOMPARE(rank->count(), 6);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(shown_thing(*reference()->game->find_item("Hvy Armor Sphere")));
        const auto count = [&] { return panel->text_lines().filter(QRegularExpression("^Obtained from \\((\\d+)\\)$")).value(0).section('(', 1).chopped(1).toInt(); };
        const int all = count();
        int parts = 0;
        for (int choice = 1; choice < rank->count(); choice++) {
            rank->setCurrentIndex(choice);
            parts += count();
            QCOMPARE(reference_choice(page), QString("Hvy Armor Sphere"));
        }
        QVERIFY(all > 100);
        // what the vendors have is the same in every rank
        const user_data::reference_book book = reference_book_of_game();
        const auto always = std::ranges::count_if(book.sources_of(*reference()->game->find_item("Hvy Armor Sphere")), [](const user_data::material_source& one) { return !one.get_rank(); });
        QVERIFY(always > 0);
        QCOMPARE(parts, all + (rank->count() - 2) * static_cast<int>(always));
        // a search keeps to the rank too
        child<QLineEdit>(page, "reference_find")->setText("carnivorous leader");
        QVERIFY(reference_rows(page).isEmpty());
        rank->setCurrentIndex(0);
        QCOMPARE(reference_rows(page).size(), 2);
    }

    void rank_without_rows_says_so() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto& items = reference()->game->get_item_names();
        const user_data::reference_book book = reference_book_of_game();
        const auto only_low = std::ranges::find_if(items, [&book](const auto& item) {
            const std::vector<user_data::material_source>& all = book.sources_of(item.first);
            return !all.empty() && std::ranges::all_of(all, [](const user_data::material_source& one) { return one.get_rank() == user_data::guide_rank::low; });
        });
        QVERIFY(only_low != items.end());
        page.open(shown_thing(only_low->first));
        child<QComboBox>(page, "reference_rank")->setCurrentText("G rank");
        QCOMPARE(panel->text_lines().value(0), QString::fromStdString(only_low->second));
        QVERIFY(panel->text_lines().contains("Nothing in this rank"));
        QCOMPARE(child<QComboBox>(page, "reference_rank")->currentText(), QString("G rank"));
    }

    void link_to_a_hidden_quest_shows_all_ranks() {
        reference_page page;
        open_reference_page(page);
        auto* rank = child<QComboBox>(page, "reference_rank");
        rank->setCurrentText("G rank");
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 3001));
        QCOMPARE(rank->currentText(), QString("G rank"));
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
        QCOMPARE(rank->currentText(), QString("All ranks"));
        QCOMPARE(reference_choice(page), QString("The Carnivorous Leader"));
        // the panel shows every rank again too
        page.open(shown_thing(*reference()->game->find_item("Rathalos Plate")));
        QVERIFY(child<reference_panel>(page, "reference_panel")->text_lines().contains("Rathalos | Low rank | Tail | ×1 | 3%"));
    }

    void material_without_a_source_says_so() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const user_data::reference_catalog catalog(*reference()->game, book);
        const auto lonely = std::ranges::find_if(catalog.entries(user_data::reference_kind::material), [&](const user_data::reference_entry& entry) {
            const int item = entry.get_subject().get_id();
            return book.sources_of(item).empty() && reference()->game->get_combinations().making(item).empty();
        });
        QVERIFY(lonely != catalog.entries(user_data::reference_kind::material).end());
        page.open(lonely->get_subject());
        QVERIFY(child<reference_panel>(page, "reference_panel")->text_lines().contains("No known source"));
    }

    // a hunter keeps nothing of a treasure hunt, but the panels of its zones show the item
    void material_of_a_treasure_hunt_says_so() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(shown_thing(*reference()->game->find_item("Rathian Chops")));
        QVERIFY2(panel->text_lines().contains("Only in treasure hunts and training"), qPrintable(panel->text_lines().join(" / ")));
        QVERIFY(!panel->text_lines().contains("No known source"));
    }

    // the first draw of the main reward always takes the first row
    void first_reward_is_always_given() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 1));
        QVERIFY2(panel->text_lines().contains("Reward | Giadrome Claw | Always") && panel->text_lines().contains("Giaprey Hide | 25%"), qPrintable(panel->text_lines().join(" / ")));
        QCOMPARE(panel->text_lines().filter(" | Always").size(), 1);
        page.open(shown_thing(*reference()->game->find_item("Giadrome Claw")));
        const QStringList sources = panel->text_lines().filter(QRegularExpression("^A True Foe - The Giadrome! \\| .* \\| ×1 \\| Always$"));
        QCOMPARE(sources.size(), 1);
        // only the main reward has a sure row
        for (const auto& [id, quest] : reference_book_of_game().get_quests()) {
            page.open(user_data::reference_subject(user_data::reference_kind::quest, id));
            const auto main = std::ranges::count(quest.get_rewards(), user_data::reward_kind::main, &user_data::quest_reward::get_kind);
            QVERIFY2(panel->text_lines().filter(" | Always").size() == main, qPrintable(panel->text_lines().value(0)));
            drop_old_panels();
        }
    }

    void village_quest_does_not_name_the_guild() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        for (const auto& [id, quest] : reference_book_of_game().get_quests()) {
            if (quest.get_sign().get_rank() == user_data::guide_rank::first) {
                page.open(user_data::reference_subject(user_data::reference_kind::quest, id));
                QVERIFY2(panel->text_lines().contains("Rank Low rank"), qPrintable(panel->text_lines().join(" / ")));
                drop_old_panels();
            }
        }
    }

    // also what the game does not have in the table of the carves
    void monster_tells_every_way_of_carving() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const std::map<std::string, QStringList> expected{
            {"Lao-Shan Lung", {"Body ×9 | ", "Back ×3 | ", "Dragon Herb | 25%"}},
            {"Fatalis", {"Body ×9 | Fatalis Shell | 50%"}},
            {"Yama Tsukami", {"Body ×5 | ", "Back ×99 | ", "Dropped | "}},
            {"Gypceros", {"Body ×3 | ", "Playing dead ×3 | "}},
            {"Congalala", {"Dropped 1 | ", "Dropped 2 | ", "Dropped 3 | "}},
        };
        const user_data::reference_book book = reference_book_of_game();
        for (const auto& [name, lines] : expected) {
            const auto creature = std::ranges::find_if(book.get_creatures(), [&](const auto& one) { return one.second.get_name() == name; });
            page.open(book.subject_of_creature(creature->first));
            for (const QString& line : lines) {
                QVERIFY2(std::ranges::any_of(panel->text_lines(), [&](const QString& told) { return told.startsWith(line) || told.endsWith("| " + line); }), qPrintable(line + " in " + panel->text_lines().join(" / ")));
            }
        }
        page.open(shown_thing(*reference()->game->find_item("Dragon Herb")));
        QVERIFY2(!panel->text_lines().filter(QRegularExpression("^Lao-Shan Lung \\| Low rank \\| Back ×3 \\| ×1 \\| 25%$")).isEmpty(), qPrintable(panel->text_lines().join(" / ")));
    }

    // the items with the most sources
    void long_tables_open_at_once() {
        reference_page page;
        open_reference_page(page);
        for (const std::string name : {"Hvy Armor Sphere", "Ration"}) {
            QElapsedTimer time;
            time.start();
            page.open(shown_thing(*reference()->game->find_item(name)));
            page.repaint();
            qInfo("%s: %lld ms", name.c_str(), time.elapsed());
            QVERIFY(time.elapsed() < 600);
        }
    }

    static void open_zone(reference_page& page, const std::string& name) {
        page.open(user_data::reference_subject(user_data::reference_kind::zone, zone_called(name)));
        settle();
    }

    void map_starts_with_gathering() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "Frst&Hills(Day)");
        const auto layer = [&page](const int which) { return child<QCheckBox>(page, QString("zone_layer_%1").arg(which).toUtf8().constData()); };
        QVERIFY(layer(0)->isChecked() && !layer(1)->isChecked() && !layer(2)->isChecked());
        // the points and the two places of the Veggie Elder
        QVERIFY(layer(3)->isChecked());
        QCOMPARE(child<zone_map>(page, "zone_map")->shown_marks(), 50U);
        layer(3)->click();
        QCOMPARE(child<zone_map>(page, "zone_map")->shown_marks(), 48U);
        layer(1)->click();
        const std::size_t both = child<zone_map>(page, "zone_map")->shown_marks();
        QVERIFY(both > 48);
        // the next zone keeps the choice
        open_zone(page, "Desert(Day)");
        QVERIFY(layer(0)->isChecked() && layer(1)->isChecked() && !layer(2)->isChecked());
        layer(0)->click();
        open_zone(page, "Frst&Hills(Day)");
        QCOMPARE(child<zone_map>(page, "zone_map")->shown_marks(), both - 48);
        // the rank leaves only its own
        child<QComboBox>(page, "reference_rank")->setCurrentText("Training");
        QVERIFY(child<zone_map>(page, "zone_map")->shown_marks() < both - 48);
    }

    void map_click_tells_the_point() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "Frst&Hills(Day)");
        const user_data::reference_book book = reference_book_of_game();
        const user_data::zone_page& zone = book.zone(zone_called("Frst&Hills(Day)"));
        auto* map = child<zone_map>(page, "zone_map");
        for (const user_data::gather_point& point : zone.get_points()) {
            const std::optional<QRectF> place = map->place_of(map_layer::gathering, point.get_id());
            QVERIFY(place);
            QTest::mouseClick(map, Qt::LeftButton, {}, place->center().toPoint());
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            const auto* items = child<link_table>(page, "point_items");
            QStringList told;
            for (int row = 1; row < items->model()->rowCount(); row++) {
                told << items->model()->index(row, 0).data().toString();
            }
            std::set<QString> expected;
            for (const auto& [rank, rows] : point.get_lists()) {
                int sum = 0;
                for (const user_data::chance_row& row : rows) {
                    expected.insert(QString::fromStdString(reference()->game->get_item_names().at(row.get_item_id())));
                    sum += row.get_chance();
                }
                if (sum < 100) {
                    expected.insert("Nothing");
                }
            }
            QCOMPARE(std::set<QString>(told.begin(), told.end()), expected);
        }
    }

    void whole_area_limits_the_table() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "SnwyMntains(Day)");
        auto* map = child<zone_map>(page, "zone_map");
        const user_data::reference_book book = reference_book_of_game();
        const user_data::zone_page& zone = book.zone(zone_called("SnwyMntains(Day)"));
        const user_data::gather_point& point = zone.get_points().front();
        const auto headings = [&page] {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            const auto* table = child<link_table>(page, "gathering");
            QStringList out;
            for (int row = 0; row < table->model()->rowCount(); row++) {
                if (table->get_rows().is_heading(row)) {
                    out << table->model()->index(row, 0).data().toString();
                }
            }
            return out;
        };
        // as they are numbered on the picture
        QCOMPARE(headings(), QStringList({"Area 1", "Area 2", "Area 3", "Area 4", "Area 5", "Area 6", "Area 7", "Area 8", "Secret"}));
        QVERIFY(child<QToolButton>(page, "all_areas")->isHidden());
        QTest::mouseClick(map, Qt::LeftButton, {}, map->place_of(map_layer::gathering, point.get_id())->center().toPoint());
        child<QToolButton>(page, "whole_area")->click();
        QCOMPARE(headings(), QStringList(QString("Area %1").arg(*zone.label_of(point.get_area()))));
        QCOMPARE(child<QLabel>(page, "gathering_heading")->text(), QString("Gathering: Area %1").arg(*zone.label_of(point.get_area())));
        settle();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        QVERIFY(panel->viewport()->rect().contains(child<QLabel>(page, "gathering_heading")->mapTo(panel->viewport(), QPoint())));
        QVERIFY(panel->viewport()->rect().contains(child<link_table>(page, "gathering")->mapTo(panel->viewport(), QPoint())));
        child<QToolButton>(page, "all_areas")->click();
        QCOMPARE(headings().size(), 9);
    }

    // the cells of a column between the headings, without the head of the table
    static QList<QStringList> sections_of(const link_table& table, const int column) {
        QList<QStringList> out{{}};
        for (int row = 0; row < table.model()->rowCount(); row++) {
            if (table.get_rows().is_heading(row)) {
                out.emplace_back();
            }
            else if (!table.get_rows().is_head(row)) {
                out.back() << table.model()->index(row, column).data().toString();
            }
        }
        return out;
    }

    static void click_head(const link_table& table, const QString& name, const Qt::KeyboardModifiers held = {}) {
        for (int row = 0; row < table.model()->rowCount(); row++) {
            for (int column = 0; column < table.model()->columnCount(); column++) {
                if (const QModelIndex index = table.model()->index(row, column); table.get_rows().is_head(row) && index.data().toString() == name) {
                    QTest::mouseClick(table.viewport(), Qt::LeftButton, held, table.visualRect(index).center());
                    return;
                }
            }
        }
        QFAIL(qPrintable("no column " + name));
    }

    // 30 and 5 of 5–30%, nothing for an empty cell
    static std::optional<std::pair<int, int>> most_of(const QString& text) {
        const QStringList numbers = text.chopped(1).split(u'–');
        return text.isEmpty() ? std::nullopt : std::optional(std::pair(numbers.back().toInt(), numbers.front().toInt()));
    }

    void tables_are_sorted_by_several_columns() {
        reference_page page;
        open_reference_page(page);
        page.resize(1400, 900);
        open_zone(page, "SnwyMntains(Day)");
        const auto* table = child<link_table>(page, "gathering");
        const QStringList before = cells_of(*table);
        const QList<QStringList> items = sections_of(*table, 0);
        const auto check = [&table](const std::vector<std::pair<int, bool>>& keys) {
            int pairs = 0;
            int equal = 0;
            std::vector<QList<QStringList>> columns;
            for (const auto& [column, descending] : keys) {
                columns.push_back(sections_of(*table, column));
            }
            for (qsizetype section = 0; section < columns[0].size(); section++) {
                for (qsizetype row = 1; row < columns[0][section].size(); row++) {
                    for (std::size_t key = 0; key < keys.size(); key++) {
                        const std::optional<std::pair<int, int>> one = most_of(columns[key][section][row - 1]);
                        const std::optional<std::pair<int, int>> next = most_of(columns[key][section][row]);
                        // without a chance last, whichever way it goes
                        QVERIFY(one || !next);
                        if (one != next) {
                            QVERIFY(!next || (keys[key].second ? *one > *next : *one < *next));
                            break;
                        }
                        equal += key == 0 ? 1 : 0;
                    }
                    pairs++;
                }
            }
            QVERIFY(pairs > 50 && equal > 5);
        };
        QCOMPARE(table->model()->index(0, 2).data().toString(), QString("Low"));
        QCOMPARE(table->model()->index(0, 3).data().toString(), QString("High"));
        click_head(*table, "High");
        check({{3, true}});
        click_head(*table, "Low", Qt::ControlModifier);
        check({{3, true}, {2, true}});
        click_head(*table, "High", Qt::ShiftModifier);
        check({{3, false}, {2, true}});
        // the areas and what is in them stay
        const QList<QStringList> sorted = sections_of(*table, 0);
        QCOMPARE(sorted.size(), items.size());
        for (qsizetype section = 0; section < items.size(); section++) {
            QCOMPARE(std::multiset<QString>(sorted[section].begin(), sorted[section].end()), std::multiset<QString>(items[section].begin(), items[section].end()));
        }
        // the links go with their rows
        for (int row = 0; row < table->model()->rowCount(); row++) {
            if (const table_cell* cell = table->get_rows().cell_at(table->model()->index(row, 0)); cell->get_subject()) {
                QCOMPARE(cell->get_text(), table->get_rows().look_at(*cell->get_subject()).get_name());
            }
        }
        // the same on the next zone and after the way back
        const QStringList kept = cells_of(*table);
        open_zone(page, "Desert(Day)");
        drop_old_panels();
        table = child<link_table>(page, "gathering");
        check({{3, false}, {2, true}});
        open_zone(page, "SnwyMntains(Day)");
        drop_old_panels();
        table = child<link_table>(page, "gathering");
        QCOMPARE(cells_of(*table), kept);
        // a column alone, the other way, and as it was
        click_head(*table, "Low");
        check({{2, true}});
        click_head(*table, "Low");
        check({{2, false}});
        click_head(*table, "Low");
        QCOMPARE(cells_of(*table), before);
    }

    // without the groups the rows are one list, a column after the name tells what the headings told
    void areas_leave_their_headings() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "SnwyMntains(Day)");
        drop_old_panels();
        const auto* table = child<link_table>(page, "gathering");
        const QStringList before = cells_of(*table);
        const int height = table->height();
        std::multiset<std::pair<QString, QString>> in_areas;
        QString heading;
        for (int row = 0; row < table->model()->rowCount(); row++) {
            const QString text = table->model()->index(row, 0).data().toString();
            if (table->get_rows().is_heading(row)) {
                heading = text;
            }
            else if (!table->get_rows().is_head(row)) {
                in_areas.emplace(text, heading);
            }
        }
        auto* box = child<QCheckBox>(page, "group_rows");
        QVERIFY(box->isChecked() && !box->isHidden());
        box->click();
        const int area = table->model()->columnCount() - 1;
        QCOMPARE(table->model()->index(0, area).data().toString(), QString("Area"));
        QCOMPARE(table->horizontalHeader()->visualIndex(area), 1);
        const QStringList names = sections_of(*table, 0).front();
        const QStringList areas = sections_of(*table, area).front();
        QCOMPARE(sections_of(*table, 0).size(), 1);
        std::multiset<std::pair<QString, QString>> told;
        for (qsizetype row = 0; row < names.size(); row++) {
            told.emplace(names.at(row), areas.at(row));
        }
        QVERIFY(told == in_areas);
        QCOMPARE(table->height(), table->visualRect(table->model()->index(table->model()->rowCount() - 1, 0)).bottom() + 1);
        // the whole zone by one chance
        click_head(*table, "High");
        const QStringList chances = sections_of(*table, 3).front();
        for (qsizetype row = 1; row < chances.size(); row++) {
            QVERIFY(most_of(chances.at(row - 1)) >= most_of(chances.at(row)));
        }
        click_head(*table, "Area");
        QCOMPARE(sections_of(*table, area).front().front(), QString("Area 1"));
        QCOMPARE(sections_of(*table, area).front().back(), QString("Secret"));
        // the other zones too
        open_zone(page, "Desert(Day)");
        drop_old_panels();
        QVERIFY(!child<QCheckBox>(page, "group_rows")->isChecked());
        QVERIFY(child<link_table>(page, "gathering")->get_rows().is_flat());
        open_zone(page, "SnwyMntains(Day)");
        drop_old_panels();
        table = child<link_table>(page, "gathering");
        click_head(*table, "Area");
        click_head(*table, "Area");
        child<QCheckBox>(page, "group_rows")->click();
        QCOMPARE(cells_of(*table), before);
        QCOMPARE(table->height(), height);
        QCOMPARE(table->columnSpan(1, 0), table->model()->columnCount());
        QCOMPARE(table->columnSpan(2, 0), 1);
    }

    // the sources of a material in one list, the prices do not mix with the chances
    void kinds_of_sources_leave_their_headings() {
        reference_page page;
        open_reference_page(page);
        page.open(shown_thing(*reference()->game->find_item("Armor Sphere")));
        drop_old_panels();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        child<QCheckBox>(page, "group_rows")->click();
        const link_table* table = table_of(*panel, table_kind::sources);
        QCOMPARE(sections_of(*table, 0).size(), 1);
        QCOMPARE(sections_of(*table, 5).front().front(), QString("Quest rewards"));
        QCOMPARE(sections_of(*table, 0).front().size(), cells_of(*table).size() / 6 - 1);
        // the column without a name belongs to the rank
        page.open(shown_thing(*reference()->game->find_item("Iron Ore")));
        drop_old_panels();
        table = table_of(*panel, table_kind::sources);
        QCOMPARE(table->head_over(table->model()->index(0, 2)).first, table->model()->index(0, 1));
        QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualRect(table->model()->index(0, 2)).center());
        QVERIFY(table->sorted_by(table->model()->index(0, 1)));
        // a stone with a price and chances
        page.open(shown_thing(*reference()->game->find_item("Armor Stone")));
        drop_old_panels();
        table = table_of(*panel, table_kind::vendor_sources);
        QVERIFY(table->get_rows().is_flat());
        click_head(*table, "Price, %");
        const QStringList last = sections_of(*table, 4).front();
        QVERIFY(last.front().endsWith(u'z'));
        click_head(*table, "Price, %");
        QVERIFY(sections_of(*table, 4).front().back().endsWith(u'z'));
        // one kind of sources has nothing to group
        page.open(shown_thing(*reference()->game->find_item("Book of Combos 1")));
        drop_old_panels();
        QVERIFY(!table_of(*panel, table_kind::sources)->get_rows().can_be_flat());
    }

    // the sources of a common material, first by the rank and then by the chance
    void sources_are_sorted_by_rank_and_chance() {
        reference_page page;
        open_reference_page(page);
        page.resize(1400, 900);
        page.open(shown_thing(*reference()->game->find_item("Armor Sphere")));
        const auto* table = child<reference_panel>(page, "reference_panel")->widget()->findChild<link_table*>();
        click_head(*table, "Rank");
        click_head(*table, "Chance", Qt::ControlModifier);
        const QStringList ranks = sections_of(*table, 1).at(1);
        const QStringList chances = sections_of(*table, 4).at(1);
        QVERIFY(ranks.size() > 150);
        int turns = 0;
        for (qsizetype row = 1; row < ranks.size(); row++) {
            // of the guild the signs rise with the rank
            QVERIFY2(!ranks[row - 1].startsWith("Guild G") || !ranks[row].startsWith("Guild ★"), qPrintable(ranks[row - 1] + " / " + ranks[row]));
            turns += most_of(chances[row]) > most_of(chances[row - 1]) ? 1 : 0;
        }
        // the chance falls within a rank and starts again with the next
        QVERIFY2(turns < 6, qPrintable(QString::number(turns)));
    }

    // a second quest of a condition stays under its item, all of the tables of a kind turn together
    void sorting_keeps_what_belongs_together() {
        reference_page page;
        open_reference_page(page);
        page.resize(1400, 900);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto blocks_of = [](const link_table& quests) {
            std::multiset<QStringList> out;
            QStringList block;
            for (int row = 1; row < quests.model()->rowCount(); row++) {
                const QString name = quests.model()->index(row, 0).data().toString();
                if (!name.isEmpty() && !block.isEmpty()) {
                    out.insert(std::exchange(block, {}));
                }
                block << name << quests.model()->index(row, 3).data().toString() << quests.model()->index(row, 5).data().toString();
            }
            out.insert(block);
            return out;
        };
        int several = 0;
        for (const auto& [id, creature] : reference_book_of_game().get_creatures()) {
            if (!creature.is_large() || creature.get_quests().empty()) {
                continue;
            }
            page.open(user_data::reference_subject(user_data::reference_kind::large_monster, id));
            const auto* quests = child<link_table>(page, "creature_quests");
            const std::multiset<QStringList> before = blocks_of(*quests);
            click_head(*quests, "Health");
            QVERIFY2(blocks_of(*quests) == before, creature.get_name().c_str());
            several += std::ranges::any_of(before, [](const QStringList& one) { return one.size() > 3; }) ? 1 : 0;
            // the health falls
            std::vector<int> healths;
            for (int row = 1; row < quests->model()->rowCount(); row++) {
                if (const QString health = quests->model()->index(row, 5).data().toString(); !health.isEmpty()) {
                    healths.push_back(QLocale().toInt(health.section(u' ', 0, 0)));
                }
            }
            QVERIFY2(std::ranges::is_sorted(healths, std::ranges::greater()), creature.get_name().c_str());
            // as it was for the next one
            click_head(*quests, "Health");
            click_head(*quests, "Health");
            drop_old_panels();
        }
        QVERIFY(several > 0);
        page.open(user_data::reference_subject(user_data::reference_kind::large_monster, 11));
        settle();
        drop_old_panels();
        const QList<link_table*> gains = panel->widget()->findChildren<link_table*>("creature_gains");
        QCOMPARE(ranks_of_materials(*panel).mid(0, 3), QStringList({"Low rank", "High rank", "G rank"}));
        // the same width for all of them, in the same places below each other
        for (const int width : {1400, 900, 552}) {
            page.resize(width, 900);
            settle();
            std::set<int> places;
            for (const link_table* const one : gains) {
                QCOMPARE(one->width(), gains.front()->width());
                QVERIFY(one->geometry().right() <= panel->viewport()->width());
                places.insert(one->x());
            }
            QCOMPARE_LE(places.size(), 3U);
            QVERIFY(width > 552 || places.size() == 1);
        }
    }

    // every table with percents has a head to sort it by, the sign of the order has its room
    void percents_can_be_sorted() {
        // without a head the likeliest is the first of its group, a group has its name on the left
        const auto falls = [](const link_table& table) {
            static const QRegularExpression share("^(?:[\\d.,]+–)?([\\d.,]+)%$");
            const bool has_names = table.objectName() == "creature_gains" || table.objectName() == "quest_rewards";
            double before = 100;
            for (int row = 0; row < table.model()->rowCount(); row++) {
                if (has_names && !table.model()->index(row, 0).data().toString().isEmpty()) {
                    before = 100;
                }
                for (int column = 1; column < table.model()->columnCount(); column++) {
                    if (const QRegularExpressionMatch found = share.match(table.model()->index(row, column).data().toString()); found.hasMatch()) {
                        const double now = QLocale().toDouble(found.captured(1));
                        if (now > before) {
                            return false;
                        }
                        before = now;
                    }
                }
            }
            return true;
        };
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        int seen = 0;
        const auto check = [&] {
            for (const link_table* const table : panel->widget()->findChildren<link_table*>()) {
                int rows = 0;
                bool has_head = false;
                for (int row = 0; row < table->model()->rowCount(); row++) {
                    has_head = has_head || table->get_rows().is_head(row);
                    for (int column = 1; column < table->model()->columnCount(); column++) {
                        rows += table->model()->index(row, column).data().toString().endsWith("%") ? 1 : 0;
                    }
                }
                QVERIFY2(rows < 2 || has_head || falls(*table), qPrintable(panel->text_lines().value(0)));
                seen += rows > 1 ? 1 : 0;
            }
            drop_old_panels();
        };
        for (const char* name : {"Armor Sphere", "Iron Ore", "Small Ruststone", "Honey", "Nitroshroom"}) {
            page.open(shown_thing(*reference()->game->find_item(name)));
            check();
        }
        for (const user_data::vendor one : {user_data::vendor::trenya, user_data::vendor::farm, user_data::vendor::traveller}) {
            open_vendor(page, one);
            check();
        }
        open_zone(page, "Frst&Hills(Day)");
        check();
        page.open(user_data::reference_subject(user_data::reference_kind::large_monster, 11));
        settle();
        check();
        QVERIFY2(seen > 15, qPrintable(QString::number(seen)));
    }

    // a head that only sorts goes when there is nothing to sort
    void head_stands_where_it_sorts() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(shown_thing(*reference()->game->find_item("Book of Combos 1")));
        const link_table* boxes = table_of(*panel, table_kind::sources);
        QVERIFY(boxes->get_rows().is_head(0) && boxes->get_rows().is_heading(1));
        // five of the boxes, none with a chance
        QCOMPARE(cells_of(*boxes).first(5), QStringList({"From", "Rank", "", "Qty", ""}));
        const link_table* shop = table_of(*panel, table_kind::vendor_sources);
        QVERIFY(shop->get_rows().is_heading(0));
        QCOMPARE(shop->columnSpan(0, 0), 5);
        QCOMPARE(shop->columnSpan(1, 0), 1);
        QCOMPARE(shop->model()->rowCount(), 2);
        // the uses by their amount
        page.open(shown_thing(*reference()->game->find_item("Machalite Ore")));
        drop_old_panels();
        const link_table* uses = table_of(*panel, table_kind::uses);
        click_head(*uses, "Qty");
        std::vector<int> amounts;
        for (int row = 1; row < uses->model()->rowCount(); row++) {
            amounts.push_back(uses->model()->index(row, uses->model()->columnCount() - 1).data().toString().mid(1).toInt());
        }
        QCOMPARE(amounts.size(), std::size_t{261});
        QVERIFY(std::ranges::is_sorted(amounts, std::ranges::greater()) && amounts.front() > amounts.back());
    }

    void map_click_opens_the_monster() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "Frst&Hills(Day)");
        child<QCheckBox>(page, "zone_layer_0")->click();
        child<QCheckBox>(page, "zone_layer_1")->click();
        const auto* map = child<zone_map>(page, "zone_map");
        const std::optional<QRectF> place = map->place_of(map_layer::large_monsters, 11);
        QVERIFY(place);
        QTest::mouseClick(child<zone_map>(page, "zone_map"), Qt::LeftButton, {}, place->center().toPoint());
        QCOMPARE(child<reference_panel>(page, "reference_panel")->text_lines().value(0), QString("Rathalos"));
        // and back over the link of the monster
        const QStringList lines = child<reference_panel>(page, "reference_panel")->text_lines();
        QVERIFY(lines.contains("Found In") && !lines.filter(QRegularExpression("^Frst&Hills\\(Day\\) \\| Low, High, Treasure \\| Area 4 \\| Does not sleep$")).isEmpty());
    }

    void zone_without_points() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "Arena");
        QCOMPARE(child<zone_map>(page, "zone_map")->shown_marks(), 0U);
        QVERIFY(!child<QCheckBox>(page, "zone_layer_0")->isEnabled() && child<QCheckBox>(page, "zone_layer_1")->isEnabled());
        QVERIFY(page.findChild<link_table*>("gathering") == nullptr);
        QVERIFY(!child<reference_panel>(page, "reference_panel")->text_lines().contains("Gathering"));
    }

    // both floors of the tower beside each other
    void tower_has_its_points() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        for (const auto& [name, areas] : {std::pair("Tower 2", 7), {"Tower 3", 10}}) {
            open_zone(page, name);
            const user_data::zone_page& zone = book.zone(zone_called(name));
            QCOMPARE(child<zone_map>(page, "zone_map")->shown_marks(), zone.get_points().size());
            QCOMPARE(zone.get_picture().get_width(), 2 * zone.get_picture().get_height());
            const auto* table = child<link_table>(page, "gathering");
            QStringList headings;
            for (int row = 0; row < table->model()->rowCount(); row++) {
                if (table->get_rows().is_heading(row)) {
                    headings << table->model()->index(row, 0).data().toString();
                }
            }
            QVERIFY2(headings.contains("Area 1") && headings.contains(QString("Area %1").arg(areas)), qPrintable(headings.join(" / ")));
        }
    }

    void quest_tells_what_differs() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        int others = 0;
        for (const auto& [id, quest] : reference_book_of_game().get_quests()) {
            if (quest.get_changes().empty()) {
                continue;
            }
            others++;
            page.open(user_data::reference_subject(user_data::reference_kind::quest, id));
            QVERIFY(panel->text_lines().contains("Different Here") && panel->text_lines().contains("Zone"));
            page.open(user_data::reference_subject(user_data::reference_kind::zone, quest.get_zone_id()));
            const QStringList lines = panel->text_lines();
            const qsizetype heading = lines.indexOf("Different In");
            QVERIFY(heading > 0 && !lines.mid(heading, 5).filter(QString::fromStdString(quest.get_texts().get_name())).isEmpty());
        }
        QCOMPARE(others, 14);
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
        QVERIFY(!panel->text_lines().contains("Different Here") && panel->text_lines().contains("SnwyMntains(Day)"));
    }

    void material_tells_where_it_is_gathered() {
        reference_page page;
        open_reference_page(page);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(shown_thing(*reference()->game->find_item("Machalite Ore")));
        const QStringList lines = panel->text_lines();
        QVERIFY(!lines.filter(QRegularExpression("^Mining \\(\\d+\\)$")).isEmpty());
        QVERIFY2(!lines.filter(QRegularExpression("^Volcano\\(Day\\) \\| High rank \\| .*Areas? .* \\| ×1 \\| \\d+(–\\d+)?%$")).isEmpty(), qPrintable(lines.join(" / ")));
        QVERIFY(lines.filter("Treasure Hunt | ").isEmpty());
    }

    static void open_vendor(reference_page& page, const user_data::vendor seller) {
        page.open(user_data::reference_subject(user_data::reference_kind::vendor, static_cast<int>(seller)));
        settle();
    }

    // the monsters on the picture of the zone with their areas, for an item only those that give it in the rank they stand there, a treasure hunt and the training only where they count
    static std::set<std::pair<int, int>> monsters_on(const user_data::reference_book& book, const user_data::zone_page& zone, const std::optional<int> item, const user_data::rank_filter filter, const bool with_lent = true) {
        const QRectF frame(0, 0, zone.get_picture().get_width(), zone.get_picture().get_height());
        std::set<std::pair<int, int>> out;
        for (const user_data::zone_creature& one : zone.get_creatures()) {
            const bool gives = !item || std::ranges::any_of(book.creature(one.get_creature_id()).get_gains(), [&](const user_data::creature_gain& gain) {
                return gain.get_rank() == one.get_rank() && std::ranges::contains(gain.get_rows(), *item, &user_data::chance_row::get_item_id);
            });
            const bool lent = one.get_rank() == user_data::guide_rank::treasure || one.get_rank() == user_data::guide_rank::training;
            if (gives && (with_lent || !lent) && user_data::shows(filter, one.get_rank()) && frame.contains(QPointF(one.get_spot().get_x(), one.get_spot().get_y()))) {
                out.emplace(one.get_creature_id(), one.get_area());
            }
        }
        return out;
    }

    static QStringList cells_of(const link_table& table) {
        QStringList out;
        for (int row = 0; row < table.model()->rowCount(); row++) {
            for (int column = 0; column < table.model()->columnCount(); column++) {
                out << table.model()->index(row, column).data().toString();
            }
        }
        return out;
    }

    // every card of a way: the monster and the words under it
    static QList<QStringList> route_cards_of(const QWidget& page) {
        QList<QStringList> out;
        for (const QWidget* const card : page.findChildren<QWidget*>("route_card")) {
            QStringList& words = out.emplace_back(QStringList{card->findChild<reference_link*>()->get_name()});
            for (const QLabel* const label : card->findChildren<QLabel*>()) {
                if (!label->text().isEmpty()) {
                    words << label->text();
                }
            }
        }
        return out;
    }

    void panel_tells_every_vendor() {
        reference_page page;
        open_reference_page(page);
        click_reference_tab(page, 8);
        QCOMPARE(reference_rows(page), QStringList({"Village Shop", "Guild Shop", "Peddling Granny", "Pokke Points", "Trenya", "Pokke Farm", "Kitchen", "Felynes for Hire", "Villagers' Gifts"}));
        // the game has no pictures of them
        QVERIFY(!child<QTreeView>(page, "reference_list")->model()->index(0, 0).data(Qt::DecorationRole).isValid());
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto number = [](const int value) { return QLocale().toString(value); };
        const std::vector<std::pair<user_data::vendor, QStringList>> expected{
            {user_data::vendor::village_shop, {"Village Shop", "Potion | " + number(66) + "z"}},
            {user_data::vendor::guild_shop, {"Guild Shop"}},
            {user_data::vendor::traveller, {"Peddling Granny"}},
            {user_data::vendor::points, {"Suiko Jewel | " + number(500) + " pts", "Armor Sphere | " + number(800) + " pts | after The Carnivorous Leader | Village ★2"}},
            {user_data::vendor::trenya, {"Brings up to 7 items", "Mountains", "Great Forest"}},
            {user_data::vendor::farm, {"After Absolute Zero (Guild G3)", "Mine", "Bugs", "Fishing Net", "Field", "Field, Yellow Seed", "Cave", "after Absolute Power | Village ★5", "Dark Piece | 60–100%", "Dark Stone | 0–40%", "Tru Armor Sphere | " + QLocale().toString(5.2, 'f', 1) + "–" + QLocale().toString(7.6, 'f', 1) + "%"}},
            {user_data::vendor::kitchen, {"5 Felynes", "Price " + number(400) + "z", "Fruit + Milk | Health +50, Dragon res +5", "Goldenfish Brew | Drink | Lv 9"}},
            {user_data::vendor::hire, {"5 Felynes at most", "1–3 level", number(500) + "z per level, free before the key quests of Guild ★5", "Skills (49)", "Mega Lucky Cat | One more item in the main reward of a quest. The game has no description of its own."}},
            {user_data::vendor::gifts, {"Armor Sphere | ×5 | after The Carnivorous Leader | Village ★2", "or Secret Request: Hypnocatrice | Nekoht ★7", "and Secret Request: Hypnocatrice | Nekoht ★7", "Tru Armor Sphere | ×20 | after all Guild G1–G3", "Hvy Armor Sphere | ×10 | after all Guild ★3–★8", "Alchemy Guide | ×1 | after all 18 combinations", "Hero of JumboBio | ×1 | after slaying Lunastra", "Wyverian Harp | ×1 | after " + number(10000) + " pts spent", "Pokke Village Chief", "Wyverian Artisan", "Peddling Granny", "Trenya", "Nekoht", "Felyne Kitchen", "Felyne Comrade", "Guild Manager", "VeggieElderTcket | ×2 | every " + number(20000) + "z of rewards"}},
        };
        for (const auto& [seller, lines] : expected) {
            open_vendor(page, seller);
            for (const QString& line : lines) {
                QVERIFY2(panel->text_lines().contains(line), qPrintable(line + " in " + panel->text_lines().join(" / ")));
            }
        }
        // the four offers and the one of the downloaded extras
        open_vendor(page, user_data::vendor::traveller);
        const QStringList offers = panel->text_lines();
        QVERIFY2(offers.contains("One offer after every quest") && offers.contains("Offer | 1 | 2 | 3 | 4 | DLC"), qPrintable(offers.join(" / ")));
        QVERIFY(offers.contains("Chance | 25% | 25% | 25% | 25%") && offers.contains("Chance with DLC | 20% | 20% | 20% | 20% | 20%"));
        const user_data::reference_book book = reference_book_of_game();
        const auto price_of = [&](const std::string& name) { return book.facts_of(*reference()->game->find_item(name)).get_price(); };
        const int farcaster = price_of("Farcaster");
        QVERIFY2(offers.contains(QString("Farcaster | %1z | %1z | %2z | %2z | %1z").arg(number(farcaster), number(farcaster / 2))), qPrintable(offers.join(" / ")));
        QVERIFY(offers.contains(QString("Shock Trap | %1z").arg(number(price_of("Shock Trap")))));
        // the last stock waits for more quests than a line has room for
        open_vendor(page, user_data::vendor::guild_shop);
        QVERIFY(!panel->text_lines().filter(" | after 7 quests").isEmpty());
        const auto* table = panel->widget()->findChild<link_table*>();
        const qsizetype many = cells_of(*table).indexOf("after 7 quests");
        const QString tip = table->model()->index(static_cast<int>(many / 4), 2).data(Qt::ToolTipRole).toString();
        QVERIFY2(tip.split('\n').size() == 7 && tip.contains("The Floating Dragon (Guild G3)"), qPrintable(tip));
    }

    // where the rank changes nothing there is no choice of it
    void rank_is_chosen_where_it_counts() {
        reference_page page;
        open_reference_page(page);
        const auto* ranks = child<QComboBox>(page, "reference_rank");
        using user_data::reference_kind;
        const std::set<reference_kind> without{reference_kind::decoration, reference_kind::armor, reference_kind::weapon, reference_kind::vendor};
        for (const reference_kind kind : user_data::REFERENCE_KINDS) {
            click_reference_tab(page, static_cast<int>(kind));
            QCOMPARE(ranks->isVisibleTo(&page), !without.contains(kind));
        }
        // what a search finds may have ranks
        child<QLineEdit>(page, "reference_find")->setText("a");
        QVERIFY(ranks->isVisibleTo(&page));
    }

    static const link_table* table_of(const reference_panel& panel, const table_kind kind) {
        const QList<link_table*> tables = panel.widget()->findChildren<link_table*>();
        const auto found = std::ranges::find_if(tables, [kind](const link_table* one) { return one->get_kind() == kind; });
        return found != tables.end() ? *found : nullptr;
    }

    void shop_condition_is_a_link() {
        reference_page page;
        open_reference_page(page);
        open_vendor(page, user_data::vendor::points);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto* table = panel->widget()->findChild<link_table*>();
        const qsizetype cell = cells_of(*table).indexOf("after The Carnivorous Leader");
        QVERIFY(cell > 0);
        QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualRect(table->model()->index(static_cast<int>(cell / 4), 2)).topLeft() + QPoint(30, 8));
        QCOMPARE(reference_choice(page), QString("The Carnivorous Leader"));
        QCOMPARE(child<QTabBar>(page, "reference_kinds")->currentIndex(), 4);
        // from the item back to the shop, whose name stands without an icon
        page.open(shown_thing(*reference()->game->find_item("Pokke Ticket")));
        const QStringList lines = panel->text_lines();
        QVERIFY2(lines.contains("Pokke Points (1)") && !lines.filter(QRegularExpression("^Pokke Points \\| .*pts$")).isEmpty(), qPrintable(lines.join(" / ")));
        table = table_of(*panel, table_kind::vendor_sources);
        const int row = static_cast<int>(cells_of(*table).indexOf("Pokke Points") / 5);
        QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, table->visualRect(table->model()->index(row, 0)).topLeft() + QPoint(3, 12));
        QCOMPARE(panel->text_lines().value(0), QString("Pokke Points"));
    }

    void farm_starts_at_the_end() {
        reference_page page;
        open_reference_page(page);
        open_vendor(page, user_data::vendor::farm);
        auto* stage = child<QComboBox>(page, "farm_stage");
        QCOMPARE(stage->count(), 6);
        QCOMPARE(stage->currentIndex(), 5);
        QCOMPARE(stage->itemText(0), QString("From the start"));
        QCOMPARE(stage->itemText(1), QString("After A State of Crisis! (Village ★6) or The Approaching Gaoren (Guild ★5)"));
        const auto rows_of = [&page](const char* name) {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            return child<link_table>(page, name)->model()->rowCount() - 1;
        };
        QCOMPARE(rows_of("farm_0"), 34);
        stage->setCurrentIndex(0);
        QCOMPARE(rows_of("farm_0"), 19);
        QCOMPARE(rows_of("farm_1"), 20);
        QCOMPARE(rows_of("farm_2"), 19);
        settle();
        QVERIFY(child<link_table>(page, "farm_0")->isVisible());
        // the choice stays for the next time, the sources keep to the last list
        open_vendor(page, user_data::vendor::kitchen);
        open_vendor(page, user_data::vendor::farm);
        QCOMPARE(child<QComboBox>(page, "farm_stage")->currentIndex(), 0);
        page.open(shown_thing(*reference()->game->find_item("Purecrystal")));
        QVERIFY(child<reference_panel>(page, "reference_panel")->text_lines().contains("Pokke Farm | Mine | ×1 | 0–2%"));
    }

    // every place and price at once, without a choice
    void trenya_shows_all_he_brings() {
        reference_page page;
        open_reference_page(page);
        open_vendor(page, user_data::vendor::trenya);
        const user_data::reference_book book = reference_book_of_game();
        const user_data::vendor_book& vendors = book.get_vendors();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        QVERIFY(panel->widget()->findChildren<QComboBox*>().isEmpty());
        const auto* table = child<link_table>(page, "trenya_items");
        using row = std::tuple<QString, QString, QString, QStringList, QStringList>; // place, item, amounts, chances, tips
        const auto read = [&] {
            std::set<row> out;
            const int places = table->model()->columnCount() - 1;
            QString place;
            for (int line = 1; line < table->model()->rowCount(); line++) {
                const auto at = [&](const int column, const int role = Qt::DisplayRole) { return table->model()->index(line, column).data(role).toString(); };
                if (table->get_rows().is_heading(line)) {
                    place = at(0);
                    continue;
                }
                QStringList chances;
                QStringList tips;
                for (int column = 2; column < 7; column++) {
                    chances << at(column);
                    tips << at(column, Qt::ToolTipRole);
                }
                out.emplace(table->get_rows().is_flat() ? at(places) : place, at(0), at(1), chances, tips);
            }
            return out;
        };
        std::set<row> expected;
        const std::vector<int> costs = vendors.trenya_costs();
        for (int place = 0; place < 7; place++) {
            const QString name = QString::fromStdString(vendors.get_trenya_places().at(static_cast<std::size_t>(place)));
            std::map<int, std::pair<QStringList, QStringList>> of_items;
            std::map<int, std::pair<int, int>> amounts;
            for (std::size_t cost = 0; cost < costs.size(); cost++) {
                std::map<int, std::pair<double, QString>> brought;
                for (const user_data::trenya_row& one : vendors.brought_from(place, costs.at(cost))) {
                    auto& [chance, tip] = brought.try_emplace(one.get_item_id(), 0, name + ", " + vendor_words::points(costs.at(cost))).first->second;
                    chance += one.get_chance();
                    auto& [least, most] = amounts.try_emplace(one.get_item_id(), one.get_amount(), one.get_amount()).first->second;
                    least = std::min(least, one.get_amount());
                    most = std::max(most, one.get_amount());
                    tip += "\n" + amount_text(one.get_amount()) + " " + vendor_words::chance(one.get_chance(), one.get_chance());
                }
                for (const auto& [item, told] : brought) {
                    auto& [chances, tips] = of_items.try_emplace(item, QStringList(5), QStringList(5)).first->second;
                    chances[static_cast<qsizetype>(cost)] = vendor_words::chance(told.first, told.first);
                    tips[static_cast<qsizetype>(cost)] = told.second;
                }
            }
            for (const auto& [item, told] : of_items) {
                const auto [least, most] = amounts.at(item);
                expected.emplace(name, item_name(item), least == most ? QString("×%1").arg(least) : QString("×%1–%2").arg(least).arg(most), told.first, told.second);
            }
        }
        QCOMPARE(expected.size(), std::size_t{460});
        QVERIFY(read() == expected);
        // all of the places in one list, the same rows
        child<QCheckBox>(page, "group_rows")->click();
        QVERIFY(table->get_rows().is_flat());
        QVERIFY(read() == expected);
        // the line under the head has no gap where the column of the places went
        const QImage drawn = table->viewport()->grab().toImage();
        const int under = static_cast<int>((table->visualRect(table->model()->index(0, 0)).bottom() + 0.5) * drawn.devicePixelRatio());
        const int last = static_cast<int>((table->visualRect(table->model()->index(0, 6)).right() - table->get_gap()) * drawn.devicePixelRatio());
        for (int x = 0; x < last; x++) {
            QCOMPARE(drawn.pixelColor(x, under), drawn.pixelColor(0, under));
        }
        click_head(*table, QLocale().toString(1500));
        double before = 100;
        for (int line = 1; line < table->model()->rowCount(); line++) {
            const QString chance = table->model()->index(line, 6).data().toString();
            const double now = chance.isEmpty() ? -1 : QLocale().toDouble(chance.chopped(1));
            QVERIFY(now <= before);
            before = now;
        }
    }

    // a number without its digits tells nothing, the names take its room
    void amounts_of_trenya_are_whole_or_gone() {
        reference_page page;
        open_reference_page(page);
        open_vendor(page, user_data::vendor::trenya);
        const auto* table = child<link_table>(page, "trenya_items");
        const auto amounts_at = [&](const int width) {
            page.resize(width, 700);
            settle();
            return table->columnWidth(1);
        };
        const int whole = amounts_at(1200);
        QVERIFY(whole > 0);
        std::set<bool> seen;
        for (int width = 552; width <= 1200; width += 24) {
            const int now = amounts_at(width);
            // closer together is still whole
            QVERIFY2(now == 0 || now >= table->fontMetrics().horizontalAdvance(u"×10–20"_s), qPrintable(QString("%1: %2").arg(width).arg(now)));
            seen.insert(now > 0);
        }
        QCOMPARE(seen.size(), std::size_t{2});
        QCOMPARE(amounts_at(552), 0);
        QVERIFY2(table->columnWidth(0) >= 85, qPrintable(QString::number(table->columnWidth(0))));
        // its arrow goes with it, from the head on top of the panel as well
        const auto heads = [&] {
            auto* bar = child<reference_panel>(page, "reference_panel")->verticalScrollBar();
            auto* pinned = table->findChild<QWidget*>("pinned_head");
            bar->setValue(0);
            const QRect shown(QPoint(), pinned->size());
            const QImage own = table->viewport()->grab(shown).toImage();
            bar->setValue(900);
            return std::pair(own, pinned->grab().toImage());
        };
        heads();
        const auto before = heads();
        amounts_at(1200);
        click_head(*table, "Qty");
        QVERIFY(table->sorted_by(table->model()->index(0, 1)).has_value());
        QCOMPARE(amounts_at(552), 0);
        const auto after = heads();
        QCOMPARE(after.first, before.first);
        QCOMPARE(after.second, before.second);
    }

    // but a note is cut as far as needed
    void notes_give_way_bit_by_bit() {
        reference_page page;
        open_reference_page(page);
        page.open(reference_book_of_game().subject_of_creature(1));
        std::set<int> seen;
        for (int width = 552; width <= 1200; width += 8) {
            page.resize(width, 700);
            settle();
            seen.insert(child<link_table>(page, "creature_quests")->columnWidth(1));
        }
        // closer together takes a little of it, this is less than half
        QVERIFY(std::ranges::any_of(seen, [&](const int width) { return width > 0 && width < *seen.rbegin() / 2; }));
    }

    // the names of the columns stay in sight and sort from there
    void head_stays_on_top_of_a_long_table() {
        reference_page page;
        open_reference_page(page);
        page.resize(1200, 700);
        open_vendor(page, user_data::vendor::trenya);
        drop_old_panels();
        settle();
        auto* panel = child<reference_panel>(page, "reference_panel");
        const auto* table = child<link_table>(page, "trenya_items");
        auto* head = table->findChild<QWidget*>("pinned_head");
        QVERIFY(head != nullptr && !head->isVisible());
        // from the first line of it that is gone
        panel->verticalScrollBar()->setValue(table->viewport()->mapTo(panel->widget(), QPoint()).y());
        QVERIFY(!head->isVisible());
        panel->verticalScrollBar()->setValue(panel->verticalScrollBar()->value() + 1);
        QVERIFY(head->isVisible());
        for (const int down : {900, 3000, 901}) {
            panel->verticalScrollBar()->setValue(down);
            QVERIFY(head->isVisible());
            QCOMPARE(head->mapTo(panel->viewport(), QPoint()).y(), 0);
            QVERIFY(head->height() >= table->rowHeight(0));
            QCOMPARE(head->width(), table->viewport()->width());
        }
        // it looks as the head and the heading do in their own places, a line under them cuts the rows
        const QImage pinned = head->grab().toImage().convertToFormat(QImage::Format_RGB32);
        panel->verticalScrollBar()->setValue(0);
        const int top = table->rowHeight(0);
        const int line = table->verticalHeader()->defaultSectionSize();
        const auto own = [&](const int row, const int height) {
            const QRect place = table->visualRect(table->model()->index(row, 0));
            return panel->viewport()->grab(QRect(table->viewport()->mapTo(panel->viewport(), QPoint(0, place.bottom() + 1 - height)), QSize(head->width(), height))).toImage().convertToFormat(QImage::Format_RGB32);
        };
        QCOMPARE(pinned.height(), top + line);
        QCOMPARE(pinned.copy(0, 0, pinned.width(), top), own(0, top));
        QCOMPARE(pinned.copy(0, top, pinned.width(), line - 1), own(1, line).copy(0, 0, pinned.width(), line - 1));
        QVERIFY(pinned.pixelColor(0, top + line - 1) != pinned.pixelColor(0, top + line - 2));
        panel->verticalScrollBar()->setValue(901);
        const QStringList before = cells_of(*table);
        const QRect column = table->visualRect(table->model()->index(0, 6));
        // the place under it is no head
        QTest::mouseClick(head, Qt::LeftButton, {}, QPoint(column.center().x(), head->height() - 2));
        QCOMPARE(cells_of(*table), before);
        QTest::mouseClick(head, Qt::LeftButton, {}, QPoint(column.center().x(), table->rowHeight(0) / 2));
        QVERIFY(table->sorted_by(table->model()->index(0, 6)).has_value());
        QVERIFY(cells_of(*table) != before);
        QCOMPARE(panel->verticalScrollBar()->value(), 901);
        panel->verticalScrollBar()->setValue(0);
        QVERIFY(!head->isVisible());
        // nor below the last rows
        panel->verticalScrollBar()->setValue(900);
        QVERIFY(head->isVisible());
        page.resize(1200, 760);
        settle();
        QCOMPARE(head->mapTo(panel->viewport(), QPoint()).y(), 0);
    }

    // the place, the area or the kind of the rows under it, in every long table with groups
    void head_on_top_tells_the_group() {
        reference_page page;
        open_reference_page(page);
        page.resize(1200, 700);
        auto* panel = child<reference_panel>(page, "reference_panel");
        const auto material = [](const char* name) { return shown_thing(*reference()->game->find_item(name)); };
        open_vendor(page, user_data::vendor::trenya);
        // all that it told on the way down
        const auto told_by = [&](const link_table& table) {
            const auto* head = dynamic_cast<const pinned_head*>(table.findChild<QWidget*>("pinned_head"));
            const int line = table.verticalHeader()->defaultSectionSize();
            std::set<QString> told;
            for (int down = 0; down <= panel->verticalScrollBar()->maximum() && !QTest::currentTestFailed(); down += 5) {
                panel->verticalScrollBar()->setValue(down);
                if (!head->isVisible()) {
                    continue;
                }
                // the row right under it, a heading there has not come to the head yet
                const int under = table.rowAt(head->geometry().bottom() + 1);
                int group = under;
                while (group >= 0 && !table.get_rows().is_heading(group)) {
                    group--;
                }
                // over the head it is the title
                if (under != group) {
                    [&] { QCOMPARE(head->told_group(), group < 1 ? QString() : table.model()->index(group, 0).data().toString()); }();
                }
                else {
                    // it is not covered
                    [&] { QVERIFY(table.visualRect(table.model()->index(group, 0)).bottom() - line >= head->geometry().bottom()); }();
                }
                told.insert(head->told_group());
                // the next heading pushes it away, the head itself stays whole
                [&] { QVERIFY(head->height() >= table.rowHeight(0) && head->height() <= table.rowHeight(0) + line); }();
            }
            return told;
        };
        QCOMPARE(told_by(*child<link_table>(page, "trenya_items")).size(), std::size_t{8});
        if (QTest::currentTestFailed()) {
            return;
        }
        // one list has nothing to tell, the rows do
        child<QCheckBox>(page, "group_rows")->click();
        QCOMPARE(told_by(*child<link_table>(page, "trenya_items")), std::set<QString>{QString()});
        page.open(user_data::reference_subject(user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")));
        drop_old_panels();
        settle();
        QVERIFY(told_by(*child<link_table>(page, "gathering")).size() > 5);
        page.open(material("Armor Sphere"));
        drop_old_panels();
        settle();
        std::set<QString> kinds;
        for (const link_table* table : panel->findChildren<link_table*>()) {
            if (table->get_kind() == table_kind::sources || table->get_kind() == table_kind::vendor_sources) {
                kinds.merge(told_by(*table));
            }
        }
        QVERIFY2(std::ranges::any_of(kinds, [](const QString& kind) { return kind.startsWith("Quest rewards"); }), qPrintable(QStringList(kinds.begin(), kinds.end()).join(u'|')));
    }

    // over a choice without focus as over the rest of the panel
    void wheel_over_a_choice_scrolls_the_panel() {
        reference_page page;
        open_reference_page(page);
        open_vendor(page, user_data::vendor::farm);
        auto* stage = child<QComboBox>(page, "farm_stage");
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto turn = [&] {
            QTest::wheelEvent(page.windowHandle(), stage->mapTo(&page, stage->rect().center()), QPoint(0, -120));
            QCoreApplication::processEvents();
        };
        stage->setCurrentIndex(2);
        settle();
        QVERIFY(!stage->hasFocus());
        turn();
        QCOMPARE(stage->currentIndex(), 2);
        QVERIFY(panel->verticalScrollBar()->value() > 0);
        panel->verticalScrollBar()->setValue(0);
        page.activateWindow();
        stage->setFocus();
        QVERIFY(stage->hasFocus());
        turn();
        QCOMPARE(stage->currentIndex(), 3);
    }

    // a long name of a stage gives way to the panel, its list has it whole
    void long_stage_fits_a_narrow_panel() {
        reference_page page;
        open_reference_page(page);
        page.resize(552, 700);
        open_vendor(page, user_data::vendor::farm);
        auto* stage = child<QComboBox>(page, "farm_stage");
        stage->setCurrentIndex(1);
        settle();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        QVERIFY(stage->mapTo(panel->viewport(), stage->rect().topRight()).x() <= panel->viewport()->width());
        stage->showPopup();
        QVERIFY(stage->view()->width() >= stage->view()->fontMetrics().horizontalAdvance(stage->itemText(1)));
        stage->hidePopup();
    }

    // the name of the quest gives way, not the item; the tip has it whole
    void condition_gives_way_in_a_narrow_panel() {
        reference_page page;
        open_reference_page(page);
        page.resize(552, 700);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto check = [&](const QString& words, const QString& place, const int column) {
            settle();
            const QList<link_table*> tables = panel->widget()->findChildren<link_table*>();
            const auto found = std::ranges::find_if(tables, [&](const link_table* one) { return cells_of(*one).contains(words); });
            QVERIFY(found != tables.end());
            const link_table& table = **found;
            const QModelIndex cell = table.model()->index(static_cast<int>(cells_of(table).indexOf(words)) / table.model()->columnCount(), column);
            QCOMPARE(cell.data().toString(), words);
            const QString name = cell.siblingAtColumn(0).data().toString();
            QVERIFY(table.columnWidth(0) >= table.fontMetrics().horizontalAdvance(name));
            // another table of the panel may be wider
            QVERIFY(table.minimumSizeHint().width() <= panel->viewport()->width());
            // the place is gone
            QVERIFY(table.columnWidth(column + 1) < table.fontMetrics().horizontalAdvance(place));
            QCOMPARE(cell.data(Qt::ToolTipRole).toString(), QString("%1 (%2)").arg(words, place));
            QCOMPARE(cell.siblingAtColumn(0).data(Qt::ToolTipRole).toString(), QString());
        };
        open_vendor(page, user_data::vendor::village_shop);
        check("after The Approaching Gaoren", "Guild ★5", 2);
        page.open(shown_thing(*reference()->game->find_item("Armor Stone")));
        check("after Hypno, Hypno!", "Guild G1", 1);
        page.resize(1400, 700);
        open_vendor(page, user_data::vendor::village_shop);
        const auto* table = panel->widget()->findChild<link_table*>();
        QCOMPARE(table->model()->index(1, 2).data(Qt::ToolTipRole).toString(), QString());
    }

    void areas_give_way_before_the_zone() {
        reference_page page;
        open_reference_page(page);
        page.resize(552, 700);
        page.open(shown_thing(*reference()->game->find_item("Ice Crystal")));
        settle();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto* table = panel->widget()->findChild<link_table*>();
        const auto row = cells_of(*table).indexOf("Area 4, Secret") / table->model()->columnCount();
        const QModelIndex rank = table->model()->index(static_cast<int>(row), 1);
        QCOMPARE(rank.data().toString(), QString("High rank"));
        QCOMPARE(rank.data(Qt::ToolTipRole).toString(), QString("High rank (Area 4, Secret)"));
        QVERIFY(table->columnWidth(0) > link_table::LEAST_NAME + 20);
        page.resize(1400, 700);
        settle();
        QCOMPARE(rank.data(Qt::ToolTipRole).toString(), QString());
        QCOMPARE(table->get_gap(), link_table::COLUMN_GAP);
    }

    void zone_tells_the_veggie_elder() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "Frst&Hills(Day)");
        const auto* trades = child<link_table>(page, "veggie_trades");
        QCOMPARE(trades->model()->rowCount(), 2 + 109);
        QCOMPARE(cells_of(*trades).mid(4, 4), QStringList({"You give", "", "You get, 80%", "or, 20%"}));
        QCOMPARE(cells_of(*trades).at(9), QString("→"));
        QCOMPARE(child<link_table>(page, "veggie_gifts")->model()->rowCount(), 1 + 17);
        open_zone(page, "Arena");
        QVERIFY(page.findChild<link_table*>("veggie_trades") == nullptr);
        // the way back from the item
        const user_data::reference_book book = reference_book_of_game();
        const user_data::veggie_trade& trade = book.get_vendors().get_veggie_trades().at(zone_called("Frst&Hills(Day)")).front();
        page.open(shown_thing(trade.get_first_id()));
        const QStringList lines = child<reference_panel>(page, "reference_panel")->text_lines();
        QVERIFY2(!lines.filter(QRegularExpression("^Veggie Elder trades \\(\\d+\\)$")).isEmpty() && !lines.filter(QRegularExpression("^Frst&Hills\\(Day\\) \\| for .* \\| Area 7 \\| ×1 \\| [\\d–]+%$")).isEmpty(), qPrintable(lines.join(" / ")));
    }

    // the link of a zone from an item leads to the points that give it, with the chances the points have
    void zone_shows_where_the_item_is() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const int id = zone_called("Frst&Hills(Day)");
        const user_data::zone_page& zone = book.zone(id);
        const int item = zone.get_points().front().get_lists().begin()->second.front().get_item_id();
        const user_data::reference_subject wanted(user_data::reference_kind::material, item);
        page.open(wanted);
        Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, id});
        settle();
        std::size_t giving = 0;
        for (const user_data::gather_point& point : zone.get_points()) {
            giving += std::ranges::any_of(point.get_lists() | std::views::keys, [&](const user_data::guide_rank rank) { return point.chance_of(item, rank) > 0; }) ? 1 : 0;
        }
        const auto* map = child<zone_map>(page, "zone_map");
        const auto* places = child<link_table>(page, "sought_places");
        QVERIFY(giving > 0 && giving < zone.get_points().size());
        QVERIFY(map->sought_places().size() >= giving);
        std::size_t rows = 0;
        for (int row = 1; row < places->model()->rowCount(); row++) {
            const QString number = places->model()->index(row, 0).data().toString();
            if (number.contains("or")) {
                continue;
            }
            rows++;
            QCOMPARE(number.toULong(), rows);
            // the number stands on the point the row tells of
            const QRectF at = map->sought_places().at(rows - 1);
            const auto point = std::ranges::find_if(zone.get_points(), [&](const user_data::gather_point& one) { return map->place_of(map_layer::gathering, one.get_id()) == at; });
            QVERIFY(point != zone.get_points().end());
            QCOMPARE(places->model()->index(row, 1).data().toString(), zone_words::area_name(zone, point->get_area()) + ", " + zone_words::way_name(point->get_way()));
            for (int column = 2; column < places->model()->columnCount(); column++) {
                int chance = 0;
                for (const auto& [rank, rows_of_rank] : point->get_lists()) {
                    if (rank_words::short_name(rank) == places->model()->index(0, column).data().toString()) {
                        chance = point->chance_of(item, rank);
                    }
                }
                QCOMPARE(places->model()->index(row, column).data().toString(), chance > 0 ? QString("%1%").arg(chance) : QString());
            }
        }
        QCOMPARE(rows, giving);
        // the whole zone is a step of its own, back leads to the item in the zone and then to the item
        child<QToolButton>(page, "whole_zone")->click();
        drop_old_panels();
        QVERIFY(page.findChild<link_table*>("sought_places") == nullptr && child<zone_map>(page, "zone_map")->sought_places().empty());
        child<QToolButton>(page, "reference_back")->click();
        drop_old_panels();
        QVERIFY(page.findChild<link_table*>("sought_places") != nullptr && !child<zone_map>(page, "zone_map")->sought_places().empty());
        child<QToolButton>(page, "reference_back")->click();
        drop_old_panels();
        QVERIFY(page.findChild<zone_map*>("zone_map") == nullptr);
        // from the list it is the whole zone
        open_zone(page, "Frst&Hills(Day)");
        QVERIFY(page.findChild<link_table*>("sought_places") == nullptr);
    }

    // every link of a zone in the sources leads to something on the map, the layer that was off is shown for it
    void every_source_in_a_zone_is_on_its_map() {
        reference_page page;
        open_reference_page(page);
        open_zone(page, "Frst&Hills(Day)");
        child<QCheckBox>(page, "zone_layer_0")->click();
        child<QCheckBox>(page, "zone_layer_3")->click();
        const user_data::reference_book book = reference_book_of_game();
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        std::set<std::pair<int, int>> links;
        for (const auto& [item, source] : all_sources(book)) {
            if (source.get_from().get_kind() == user_data::reference_kind::zone) {
                links.emplace(source.get_from().get_id(), item);
            }
        }
        QVERIFY(links.size() > 1000);
        for (const auto& [zone, item] : links) {
            const std::optional<user_data::reference_subject> subject = data->get_catalog().of_item(item);
            QVERIFY(subject);
            const zone_details details(data, zone, user_data::rank_filter::all, zone_view{.layers = {}}, {*subject}, nullptr);
            const auto* map = details.findChild<zone_map*>("zone_map");
            const user_data::zone_page& page_of_zone = book.zone(zone);
            // only what gives it is sought of the layers that are shown
            const std::set<std::pair<int, int>> givers = monsters_on(book, page_of_zone, item, user_data::rank_filter::all);
            auto others = std::ranges::count_if(page_of_zone.get_points(), [&](const user_data::gather_point& point) {
                return map->place_of(map_layer::gathering, point.get_id()) && std::ranges::none_of(point.get_lists() | std::views::keys, [&](const user_data::guide_rank rank) { return point.chance_of(item, rank) > 0; });
            });
            others += std::ranges::count_if(monsters_on(book, page_of_zone, std::nullopt, user_data::rank_filter::all), [&](const std::pair<int, int>& one) {
                return !givers.contains(one) && map->place_of(book.creature(one.first).is_large() ? map_layer::large_monsters : map_layer::small_monsters, one.first);
            });
            QVERIFY2(!map->sought_places().empty() && map->sought_places().size() == map->shown_marks() - static_cast<std::size_t>(others), qPrintable(item_name(item) + ' ' + QString::number(zone)));
            QVERIFY(details.findChild<link_table*>("sought_places")->model()->rowCount() > 0);
        }
        // the choice of the layers is left as it was
        open_zone(page, "Desert(Day)");
        QVERIFY(!child<QCheckBox>(page, "zone_layer_0")->isChecked() && !child<QCheckBox>(page, "zone_layer_3")->isChecked());
    }

    void zone_shows_where_the_monster_is() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        page.open(book.subject_of_creature(11));
        Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")});
        settle();
        const auto* map = child<zone_map>(page, "zone_map");
        QVERIFY(!map->sought_places().empty() && child<QCheckBox>(page, "zone_layer_1")->isChecked());
        const auto* places = child<link_table>(page, "sought_places");
        // the ranks above them
        QCOMPARE(static_cast<std::size_t>(places->model()->rowCount()), map->sought_places().size() + 1);
        QCOMPARE(places->model()->index(0, 2).data().toString(), QString("Low"));
        QVERIFY(places->model()->index(1, 1).data().toString().startsWith("Area "));
        QCOMPARE(places->model()->index(1, 2).data().toString(), QString("✓"));
    }

    void zone_shows_the_way_of_the_monster() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const int id = zone_called("SnwyMntains(Day)");
        const user_data::reference_subject khezu = data->get_book().subject_of_creature(15);
        const user_data::reference_subject ore(user_data::reference_kind::material, *reference()->game->find_item("Iron Ore"));
        const auto routes = data->get_book().routes_of(15, id, user_data::rank_filter::all);
        const zone_details details(data, id, user_data::rank_filter::all, {}, {ore, khezu}, nullptr);
        const std::vector<map_route>& drawn = details.findChild<zone_map*>("zone_map")->get_routes();
        QCOMPARE(drawn.size(), routes.size());
        QVERIFY(drawn.front().nest.has_value() && drawn.front().arrows.size() == routes.front().get_route()->get_ways().size() && drawn.front().arrows.front().weight == 1);
        const QList<QStringList> cards = route_cards_of(details);
        QCOMPARE(static_cast<std::size_t>(cards.size()), routes.size());
        QCOMPARE(cards.front().front(), QString("Khezu"));
        // the colour on the map and that it sleeps
        int pictures = 0;
        for (const QLabel* const label : details.findChild<QWidget*>("route_card")->findChildren<QLabel*>()) {
            pictures += label->pixmap().deviceIndependentSize() == QSizeF(16, 16) ? 1 : 0;
        }
        QCOMPARE(pictures, 2);
        QCOMPARE(cards.front().mid(3), (QStringList{"Sleeps in", "Area 3"}));
        QVERIFY(details.text_lines().join(u'\n').contains(zone_words::route(data->get_book().zone(id), *routes.front().get_route())));
        const zone_details without(data, id, user_data::rank_filter::all, {}, {ore}, nullptr);
        QVERIFY(without.findChild<zone_map*>("zone_map")->get_routes().empty() && without.findChild<QWidget*>("route_cards") == nullptr);
    }

    void quest_shows_the_ways_of_its_monsters() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        int with = 0;
        for (const auto& [id, quest] : book.get_quests()) {
            const auto routes = std::ranges::fold_left(quest.get_creatures() | std::views::transform([](const user_data::quest_creature& one) { return one.get_routes().size(); }), std::size_t{0}, std::plus());
            const quest_details details(data, id, {}, nullptr);
            const auto* map = details.findChild<zone_map*>("quest_map");
            // Shen Gaoren comes from outside of the picture
            QVERIFY(map != nullptr && map->shown_marks() + routes > 0);
            if (routes > 0) {
                with++;
                QCOMPARE(map->get_routes().size(), routes);
                QCOMPARE(static_cast<std::size_t>(details.findChildren<route_chain_view*>().size()), routes);
            }
        }
        QVERIFY(with > 200);
    }

    // on the map and in the graph every arrow tells its chance, except the only way out of an area
    void arrows_tell_their_chances() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        std::set<int> seen;
        int with_choice = 0;
        QStringList covered;
        for (const user_data::quest_page& quest : book.get_quests() | std::views::values) {
            for (const user_data::quest_creature& one : quest.get_creatures()) {
                for (const int number : one.get_routes() | std::views::transform(&user_data::quest_route::get_id)) {
                    const user_data::creature_route* route = book.route(number);
                    if (route == nullptr || !seen.insert(number).second) {
                        continue;
                    }
                    const user_data::zone_page& zone = book.zone(quest.get_zone_id());
                    const std::vector alone{route_drawing::on_map(*route, 0, {}, 0)};
                    const map_route& drawn = alone.front();
                    std::multiset<QString> wanted;
                    for (std::size_t way = 0; way < drawn.arrows.size(); way++) {
                        QCOMPARE(drawn.arrows[way].chance, route->get_ways()[way].get_chance());
                        if (const QString text = route_arrow::chance_text(drawn.arrows[way].chance); !text.isEmpty()) {
                            wanted.insert(text);
                        }
                    }
                    const auto texts = [](const std::vector<arrow_label>& labels) { return labels | std::views::transform(&arrow_label::text) | std::ranges::to<std::multiset>(); };
                    // each has its own place, those without one appear nearer
                    const std::vector<arrow_label> near = route_drawing::labels(route_drawing::lay(alone, {}, {}, zone_map::MOST_ZOOM), {}, {}, qApp->font());
                    QVERIFY2(texts(near) == wanted, qPrintable(QString::number(number)));
                    const std::vector<arrow_label> far = route_drawing::labels(route_drawing::lay(alone, {}, {}, 1), {}, {}, qApp->font());
                    for (std::size_t label = 1; label < far.size(); label++) {
                        QVERIFY(std::ranges::none_of(far | std::views::take(label), [&](const arrow_label& other) { return other.place.intersects(far[label].place); }));
                    }
                    route_chain_view chain(zone, *route, Qt::red);
                    chain.resize(chain.sizeHint());
                    std::multiset<QString> of_stops;
                    for (const double chance : route->get_chain() | std::views::transform(&user_data::route_stop::get_turns) | std::views::join | std::views::transform(&user_data::route_turn::get_chance)) {
                        if (const QString text = route_arrow::chance_text(chance); !text.isEmpty()) {
                            of_stops.insert(text);
                        }
                    }
                    const std::vector<arrow_label> labels = chain.labels();
                    QVERIFY(texts(labels) == of_stops);
                    const std::vector<QRectF> stops = chain.stop_places();
                    QVERIFY(std::ranges::all_of(stops, [&](const QRectF& place) { return QRectF(chain.rect()).contains(place); }));
                    for (std::size_t label = 0; label < labels.size(); label++) {
                        QVERIFY(QRectF(chain.rect()).contains(labels[label].place));
                        if (std::ranges::any_of(stops, [&](const QRectF& place) { return place.adjusted(3, 3, -3, -3).intersects(labels[label].place); })) {
                            covered << QString::number(number);
                        }
                        for (std::size_t other = 0; other < label; other++) {
                            const QRectF both = labels[label].place.intersected(labels[other].place);
                            if (both.width() * both.height() > 0.25 * labels[label].place.width() * labels[label].place.height()) {
                                covered << QString::number(number);
                            }
                        }
                    }
                    with_choice += wanted.empty() ? 0 : 1;
                }
            }
        }
        QVERIFY(with_choice > 50);
        QVERIFY2(covered.isEmpty(), qPrintable(covered.join(' ')));
        // Velocidrome goes round
        const auto velocidrome = std::ranges::find_if(book.get_creatures(), [](const auto& one) { return one.second.get_name() == "Velocidrome"; });
        const creature_details round(data, velocidrome->first, user_data::rank_filter::all, nullptr, {.zone = zone_called("Jungle(Day)")});
        QVERIFY(round.findChild<zone_map*>("place_map") != nullptr && round.findChild<zone_map*>("place_map")->route_labels().empty());
    }

    void chance_is_never_all_or_nothing_where_there_is_a_choice() {
        QCOMPARE(route_arrow::chance_text(1), QString());
        QCOMPARE(route_arrow::chance_text(0.6875), QString("69%"));
        QCOMPARE(route_arrow::chance_text(0.001), QString("1%"));
        QCOMPARE(route_arrow::chance_text(0.998), QString("99%"));
    }

    // 2234 has Yian Kut-Ku, Velocidrome and Rathalos
    void routes_appear_when_the_monster_is_simulated() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = game_data_waiting_for(directory, settings, {"Khezu", "Velocidrome"});
        const fight_gate gate;
        main_window window(files, settings, nullptr, quick_import(), gate.fights());
        window.show();
        auto* page = child<reference_page>(window, "reference_page");
        child<QTabWidget>(window, "right_tabs")->setCurrentWidget(page);
        const user_data::reference_book book = reference_book_of_game();
        page->open(user_data::reference_subject(user_data::reference_kind::quest, 2234));
        settle();
        QCOMPARE(child<zone_map>(*page, "quest_map")->get_routes().size(), std::size_t{2});
        for (const QStringList& card : route_cards_of(*page)) {
            QCOMPARE(card.contains("Not simulated yet"), card.front() == "Velocidrome");
        }
        const QColor colour = child<zone_map>(*page, "quest_map")->get_routes().back().colour;
        auto* panel = child<reference_panel>(*page, "reference_panel");
        panel->verticalScrollBar()->setValue(200);
        gate.let_go();
        QTRY_VERIFY_WITH_TIMEOUT(child<zone_map>(*page, "quest_map")->get_routes().size() == 3, 300000);
        // the others keep their colours
        QCOMPARE(child<zone_map>(*page, "quest_map")->get_routes().back().colour, colour);
        QVERIFY(std::ranges::none_of(route_cards_of(*page), [](const QStringList& card) { return card.contains("Not simulated yet"); }));
        QCOMPARE(panel->scroll(), 200);
    }

    void pages_without_fights_say_so() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("game.sqlite3"));
        test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), file);
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, user_data::reference_book::load(file));
        const creature_details monster(data, 15, user_data::rank_filter::all, nullptr);
        const QStringList cells = cells_of(*monster.findChild<link_table*>("creature_zones"));
        // where it sleeps is known without a fight
        QCOMPARE(cells.at(cells.indexOf("SnwyMntains(Day)") + 3), QString("Area 3"));
        const zone_details zone(data, zone_called("SnwyMntains(Day)"), user_data::rank_filter::all, {}, {data->get_book().subject_of_creature(15)}, nullptr);
        QVERIFY(zone.findChild<zone_map*>("zone_map")->get_routes().empty() && zone.findChildren<QCheckBox*>("route_switch").empty());
        QVERIFY(route_cards_of(zone).front().contains("Not simulated yet"));
        const quest_details quest(data, 2234, {}, nullptr);
        QVERIFY(quest.findChild<zone_map*>("quest_map")->get_routes().empty());
        QCOMPARE(std::ranges::count_if(route_cards_of(quest), [](const QStringList& card) { return card.contains("Not simulated yet"); }), 3);
    }

    // nothing may hide where an arrow goes
    void heads_of_arrows_are_free() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        std::size_t heads_seen = 0;
        std::size_t told = 0;
        std::size_t wanted = 0;
        int over_signs = 0;
        QStringList covered;
        for (const int zone : book.get_zones() | std::views::keys) {
            for (const auto& [id, creature] : book.get_creatures()) {
                if (!creature.is_large() || book.routes_of(id, zone, user_data::rank_filter::all).empty()) {
                    continue;
                }
                zone_details details(data, zone, user_data::rank_filter::all, {}, {book.subject_of_creature(id)}, nullptr);
                const auto* map = details.findChild<zone_map*>("zone_map");
                const std::vector<QPolygonF> heads = map->arrow_heads();
                std::vector<QRectF> signs = map->nest_places();
                signs.append_range(map->start_places() | std::views::join);
                const std::vector<arrow_label> labels = map->route_labels();
                heads_seen += heads.size();
                told += map->route_labels().size();
                for (const map_route& route : map->get_routes()) {
                    wanted += static_cast<std::size_t>(std::ranges::count_if(route.arrows, [](const map_route::arrow& one) { return !route_arrow::chance_text(one.chance).isEmpty(); }));
                }
                for (std::size_t head = 0; head < heads.size(); head++) {
                    const auto covers = [&](const QPolygonF& other) { return other.intersects(heads[head]); };
                    over_signs += std::ranges::any_of(signs, [&](const QRectF& other) { return covers(QPolygonF(other)); }) ? 1 : 0;
                    if (std::ranges::any_of(labels, [&](const arrow_label& other) { return covers(QPolygonF(other.place)); }) || std::ranges::any_of(heads | std::views::take(head), covers)) {
                        covered << QString::fromStdString(creature.get_name() + " " + book.zone(zone).get_name());
                    }
                }
            }
        }
        QVERIFY(heads_seen > 1000);
        // the rest appears nearer
        QVERIFY2(told > 0.94 * static_cast<double>(wanted), qPrintable(QString::number(told) + " of " + QString::number(wanted)));
        // the heads are drawn over the icons, areas 5 and 6 of the Forest and Hills leave no room beside them
        QVERIFY2(over_signs <= 6, qPrintable(QString::number(over_signs)));
        QVERIFY2(covered.isEmpty(), qPrintable(QString::number(covered.size()) + " of " + QString::number(heads_seen) + ": " + covered.join(", ")));
    }

    // 2234 has three large monsters, two of them sleep in the same area
    void routes_can_be_hidden() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const quest_details details(data, 2234, {}, nullptr);
        auto* map = details.findChild<zone_map*>("quest_map");
        const auto boxes = details.findChildren<QCheckBox*>("route_switch");
        QCOMPARE(boxes.size(), 3);
        QCOMPARE(map->nest_places().size(), std::size_t{2});
        const QImage all = map->grab().toImage();
        for (QCheckBox* const box : boxes) {
            QVERIFY(box->isChecked() && !box->icon().isNull());
            box->click();
        }
        QVERIFY(map->nest_places().empty());
        QVERIFY(map->grab().toImage() != all);
        for (QCheckBox* const box : boxes) {
            box->click();
        }
        QCOMPARE(map->grab().toImage(), all);
        // the zone has them for what is looked for
        const user_data::reference_subject khezu = data->get_book().subject_of_creature(15);
        const zone_details zone(data, zone_called("SnwyMntains(Day)"), user_data::rank_filter::all, {}, {khezu}, nullptr);
        QVERIFY(!zone.findChildren<QCheckBox*>("route_switch").empty());
        const zone_details without(data, zone_called("SnwyMntains(Day)"), user_data::rank_filter::all, {}, {}, nullptr);
        QVERIFY(without.findChildren<QCheckBox*>("route_switch").empty());
    }

    void map_of_a_quest_zooms_and_moves() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        quest_details details(data, 2234, {}, nullptr);
        details.resize(900, 1500);
        details.fit(900);
        details.show();
        auto* map = details.findChild<zone_map*>("quest_map");
        // as large as in the zone, at most one size, what is nearer is pulled around in it
        const zone_details zone(data, data->get_book().quest(2234).get_zone_id(), user_data::rank_filter::all, {}, {}, nullptr);
        auto* in_zone = zone.findChild<zone_map*>("zone_map");
        const_cast<zone_details&>(zone).fit(900);
        const double zoom = map->get_zoom();
        QCOMPARE(map->size(), in_zone->size());
        for (int step = 1; step <= 4; step++) {
            details.findChild<QToolButton*>("zoom_in")->click();
            zone.findChild<QToolButton*>("zoom_in")->click();
            QCOMPARE(map->get_zoom(), zoom + step);
            QCOMPARE(map->size(), in_zone->size());
            QVERIFY(map->width() <= zone_map::MOST_ROOM && map->height() <= zone_map::MOST_ROOM);
        }
        QCOMPARE(std::max(map->width(), map->height()), zone_map::MOST_ROOM);
        const QRectF before = map->nest_places().front();
        const QPoint middle = map->rect().center();
        QTest::mousePress(map, Qt::LeftButton, {}, middle);
        QTest::mouseMove(map, middle + QPoint(30, 20));
        QTest::mouseRelease(map, Qt::LeftButton, {}, middle + QPoint(30, 20));
        QCOMPARE(map->nest_places().front(), before.translated(30, 20));
        for (int step = 0; step < zone_map::MOST_ZOOM; step++) {
            details.findChild<QToolButton*>("zoom_in")->click();
        }
        QVERIFY(!details.findChild<QToolButton*>("zoom_in")->isEnabled() && details.findChild<QToolButton*>("zoom_out")->isEnabled());
    }

    // a quest of small monsters has them and what can be gathered on its map
    void quest_without_large_monsters_has_a_map() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        int without = 0;
        for (const auto& [id, quest] : book.get_quests()) {
            const bool large = std::ranges::any_of(quest.get_creatures(), [&](const user_data::quest_creature& one) { return book.creature(one.get_creature_id()).is_large(); });
            const quest_details details(data, id, {}, nullptr);
            const auto* map = details.findChild<zone_map*>("quest_map");
            const auto* small = details.findChild<QCheckBox*>("zone_layer_2");
            QCOMPARE(small->isChecked(), !large);
            for (const user_data::quest_creature& one : quest.get_creatures()) {
                if (large && !book.creature(one.get_creature_id()).is_large()) {
                    QVERIFY(!map->place_of(map_layer::small_monsters, one.get_creature_id()));
                }
            }
            without += large ? 0 : 1;
        }
        QVERIFY(without > 20);
    }

    void material_shows_its_places_on_the_map() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const int ore = *reference()->game->find_item("Iron Ore");
        item_details details(data, ore, user_data::rank_filter::high, nullptr);
        auto* zones = details.findChild<QComboBox*>("map_zone");
        QVERIFY(zones->count() > 5);
        const user_data::reference_subject subject(user_data::reference_kind::material, ore);
        for (int row = 0; row < zones->count(); row++) {
            zones->setCurrentIndex(row);
            const int zone = zones->currentData().toInt();
            QCOMPARE(zones->currentText().toStdString(), data->get_book().zone(zone).get_name());
            const auto* map = details.findChild<zone_map*>("place_map");
            const zone_details whole(data, zone, user_data::rank_filter::high, {}, {subject}, nullptr);
            QVERIFY(!map->sought_places().empty());
            QCOMPARE(map->sought_places().size(), whole.findChild<zone_map*>("zone_map")->sought_places().size());
            QCOMPARE(map->shown_marks(), map->sought_places().size());
            QCOMPARE(cells_of(*details.findChild<link_table*>("sought_places")), cells_of(*whole.findChild<link_table*>("sought_places")));
        }
        // nobody gathers it
        const item_details paid(data, *reference()->game->find_item("Blackbelt Ticket"), user_data::rank_filter::all, nullptr);
        QVERIFY(paid.findChild<QComboBox*>("map_zone") == nullptr && paid.findChild<zone_map*>("place_map") == nullptr);
        // a hunter keeps nothing of a treasure hunt, the list above the map does not have it either
        item_details horn(data, *reference()->game->find_item("Kelbi Horn"), user_data::rank_filter::all, nullptr);
        auto* horn_zones = horn.findChild<QComboBox*>("map_zone");
        const auto told = [&] { return cells_of(*horn.findChild<link_table*>("sought_places")); };
        // the zones that have only the Veggie Elder come last
        QVERIFY2(!told().filter("Kelbi").isEmpty(), qPrintable(told().join(" / ")));
        horn_zones->setCurrentIndex(horn_zones->findData(zone_called("Frst&Hills(Day)")));
        QCOMPARE(told(), QStringList({"1 or 2", "Area 7, Veggie Elder"}));
        QVERIFY(horn_zones->currentIndex() >= horn_zones->count() - 2);
        // what is only lent has nothing else
        const int only_lent = *std::ranges::find_if(reference()->game->get_item_names() | std::views::keys, [&](const int item) { return data->get_book().is_only_lent(item) && reference()->game->get_combinations().making(item).empty() && std::ranges::any_of(data->get_book().get_zones() | std::views::values, [&](const user_data::zone_page& zone) { return std::ranges::contains(zone.shares_in(user_data::guide_rank::treasure), item, &user_data::gather_share::get_item_id); }); });
        const item_details lent(data, only_lent, user_data::rank_filter::all, nullptr);
        QVERIFY(lent.findChild<zone_map*>("place_map") != nullptr && !lent.findChild<zone_map*>("place_map")->sought_places().empty());
    }

    // every monster a quest wants, not only the first; a narrow table cuts the name and not the icons
    void links_to_quests_have_every_target() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        int several = 0;
        for (const auto& [id, quest] : data->get_book().get_quests()) {
            std::set<int> targets;
            for (const user_data::quest_target& one : quest.get_targets()) {
                targets.insert(one.get_creature_id());
            }
            link_table table(data, 2, nullptr);
            table.add_row({table_cell::link(QString::fromStdString(quest.get_texts().get_name()), {user_data::reference_kind::quest, id}), table_cell::quiet("Village")});
            table.finish();
            const QModelIndex index = table.model()->index(0, 0);
            for (const int width : {600, 150}) {
                table.resize(width, 40);
                table.show();
                // all of them stand before the name
                const std::vector<QRect> icons = table.icon_places(index);
                QCOMPARE(icons.size(), std::max(targets.size(), std::size_t{1}));
                for (std::size_t number = 0; number < icons.size(); number++) {
                    QCOMPARE(icons[number].left(), table.visualRect(index).left() + static_cast<int>(number) * (link_table::ICON_SIZE + link_table::ICON_GAP));
                    QVERIFY2(table.visualRect(index).contains(icons[number]), quest.get_texts().get_name().c_str());
                }
            }
            several += targets.size() > 1 ? 1 : 0;
        }
        QVERIFY(several > 50);
    }

    // who gives it stands on the map beside the points and the Veggie Elder, on the page of the zone as well
    void material_shows_the_monsters_that_give_it() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        for (const auto& [name, filter] : {std::pair("Kelbi Horn", user_data::rank_filter::all), std::pair("Kelbi Horn", user_data::rank_filter::high), std::pair("Rathalos Scale", user_data::rank_filter::low), std::pair("Rathalos Scale", user_data::rank_filter::g)}) {
            const int item = *reference()->game->find_item(name);
            item_details details(data, item, filter, nullptr);
            const auto* zones = details.findChild<QComboBox*>("map_zone");
            int with_monsters = 0;
            for (const auto& [id, zone] : book.get_zones()) {
                const std::set<std::pair<int, int>> wanted = monsters_on(book, zone, item, filter, false);
                const int row = zones != nullptr ? zones->findData(id) : -1;
                QVERIFY2(wanted.empty() || row >= 0, zone.get_name().c_str());
                if (row < 0) {
                    continue;
                }
                const_cast<QComboBox*>(zones)->setCurrentIndex(row);
                const zone_details whole(data, id, filter, {}, {{user_data::reference_kind::material, item}}, nullptr);
                for (const link_table* table : {details.findChild<link_table*>("sought_places"), whole.findChild<link_table*>("sought_places")}) {
                    const QStringList cells = cells_of(*table);
                    for (const auto& [creature, area] : wanted) {
                        const QString told = zone_words::area_name(zone, area) + ", " + QString::fromStdString(book.creature(creature).get_name());
                        QVERIFY2(std::ranges::any_of(cells, [&](const QString& cell) { return cell.contains(told); }), qPrintable(told));
                    }
                }
                QVERIFY(details.findChild<zone_map*>("place_map")->shown_marks() >= wanted.size() && details.findChild<zone_map*>("place_map")->shown_marks() > 0);
                with_monsters += wanted.empty() ? 0 : 1;
            }
            QCOMPARE(with_monsters > 0, std::ranges::any_of(book.sources_of(item), [&](const user_data::material_source& source) { return source.get_rank() && user_data::shows(filter, source.get_rank()) && source.get_way() == user_data::source_way::carve; }));
        }
    }

    void large_monster_shows_its_way_on_the_map() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        for (const auto& [id, creature] : book.get_creatures()) {
            creature_details details(data, id, user_data::rank_filter::all, nullptr);
            auto* zones = details.findChild<QComboBox*>("map_zone");
            if (!creature.is_large()) {
                continue;
            }
            for (int row = 0; row < zones->count(); row++) {
                zones->setCurrentIndex(row);
                const auto* map = details.findChild<zone_map*>("place_map");
                QCOMPARE(map->get_routes().size(), book.routes_of(id, zones->currentData().toInt(), user_data::rank_filter::all).size());
                QVERIFY(map->shown_marks() + map->get_routes().size() > 0);
            }
        }
    }

    // a small one has no way, its map has every place where a quest puts it
    void small_monster_shows_its_places_on_the_map() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        int shown = 0;
        for (const auto& [id, creature] : book.get_creatures()) {
            if (creature.is_large()) {
                continue;
            }
            creature_details details(data, id, user_data::rank_filter::all, nullptr);
            auto* zones = details.findChild<QComboBox*>("map_zone");
            for (const auto& [zone, page] : book.get_zones()) {
                std::set<int> areas;
                for (const user_data::zone_creature& one : page.get_creatures()) {
                    if (one.get_creature_id() == id && zone_places::is_on_picture(page, one)) {
                        areas.insert(one.get_area());
                    }
                }
                const int row = zones != nullptr ? zones->findData(zone) : -1;
                QCOMPARE(row >= 0, !areas.empty());
                if (areas.empty()) {
                    continue;
                }
                zones->setCurrentIndex(row);
                QCOMPARE(details.findChild<zone_map*>("place_map")->sought_places().size(), areas.size());
                const QStringList told = cells_of(*details.findChild<link_table*>("sought_places"));
                for (const int area : areas) {
                    QVERIFY2(told.contains(zone_words::area_name(page, area)), creature.get_name().c_str());
                }
                shown++;
            }
        }
        QVERIFY(shown > 100);
    }

    // a quest of one rank may put it elsewhere than one of another
    void places_of_a_monster_tell_the_ranks() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        int some = 0;
        for (const auto& [zone, page] : book.get_zones()) {
            std::map<int, std::map<int, std::set<QString>>> ranks; // by monster and area
            for (const user_data::zone_creature& one : page.get_creatures()) {
                ranks[one.get_creature_id()][one.get_area()].insert(rank_words::short_name(user_data::usual_rank(one.get_rank())));
            }
            for (const auto& [creature, areas] : ranks) {
                const zone_details details(data, zone, user_data::rank_filter::all, {}, {book.subject_of_creature(creature)}, nullptr);
                const auto* table = details.findChild<link_table*>("sought_places");
                if (table == nullptr) {
                    continue; // outside of the picture
                }
                const auto* cells = table->model();
                for (int row = 1; row < cells->rowCount(); row++) {
                    std::set<QString> told;
                    for (int column = 2; column < cells->columnCount(); column++) {
                        if (!cells->index(row, column).data().toString().isEmpty()) {
                            told.insert(cells->index(0, column).data().toString());
                        }
                    }
                    const auto area = std::ranges::find_if(areas, [&](const auto& one) { return zone_words::area_name(page, one.first) == cells->index(row, 1).data().toString(); });
                    QVERIFY(area != areas.end());
                    QVERIFY2(told == area->second, page.get_name().c_str());
                    some += told.size() + 2 < static_cast<std::size_t>(cells->columnCount()) ? 1 : 0;
                }
            }
        }
        QVERIFY(some > 20);
        // the same over all of its areas on its own page
        const int tigrex_id = std::ranges::find_if(book.get_creatures(), [](const auto& one) { return one.second.get_name() == "Tigrex"; })->first;
        const creature_details tigrex(data, tigrex_id, user_data::rank_filter::all, nullptr);
        const auto* zones = tigrex.findChild<link_table*>("creature_zones");
        std::map<QString, std::set<QString>> in_zones;
        QString name;
        for (int row = 1; row < zones->model()->rowCount(); row++) {
            const QString first = zones->model()->index(row, 0).data().toString();
            name = first.isEmpty() ? name : first; // another way through the same zone
            in_zones[name].insert_range(zones->model()->index(row, 1).data().toString().split(", "));
        }
        for (const auto& [zone_name, told] : in_zones) {
            std::set<QString> expected;
            for (const user_data::zone_creature& one : book.zone(zone_called(zone_name.toUtf8().constData())).get_creatures()) {
                if (one.get_creature_id() == tigrex_id) {
                    expected.insert(rank_words::short_name(user_data::usual_rank(one.get_rank())));
                }
            }
            QVERIFY2(told == expected, qPrintable(zone_name));
        }
    }

    // Azure Rathalos has two ways there, one begins in area 5 and the other in area 4
    void ways_of_one_monster_are_told_apart() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        constexpr int azure_rathalos = 49;
        const int forest = zone_called("Frst&Hills(Day)");
        const auto names_in = [](const QWidget& page) { return page.findChildren<QCheckBox*>("route_switch") | std::views::transform(&QCheckBox::text) | std::ranges::to<QStringList>(); };
        const zone_details azure(data, forest, user_data::rank_filter::all, {}, {book.subject_of_creature(azure_rathalos)}, nullptr);
        QCOMPARE(names_in(azure), (QStringList{"Azure Rathalos from Area 5", "Azure Rathalos from Area 4"}));
        // two that begin in the same area and come in the same ranks: everywhere they go
        const zone_details hypnocatrice(data, zone_called("GrtForest(Nght)"), user_data::rank_filter::all, {}, {data->get_book().subject_of_creature(82)}, nullptr);
        QCOMPARE(names_in(hypnocatrice), (QStringList{"Hypnocatrice from Area 4 (Areas 1, 2, 4, 5, 6)", "Hypnocatrice from Area 5", "Hypnocatrice from Area 4 (Areas 1, 2, 3, 4, 5, 6, 7)"}));
        // the only one needs no more than its name
        const zone_details khezu(data, zone_called("SnwyMntains(Day)"), user_data::rank_filter::g, {}, {book.subject_of_creature(15)}, nullptr);
        QCOMPARE(names_in(khezu), QStringList("Khezu"));
        for (const int id : book.get_zones() | std::views::keys) {
            for (const auto& [creature, page] : book.get_creatures()) {
                if (page.is_large() && book.routes_of(creature, id, user_data::rank_filter::all).size() > 1) {
                    QStringList names = names_in(zone_details(data, id, user_data::rank_filter::all, {}, {book.subject_of_creature(creature)}, nullptr));
                    QVERIFY2(names.removeDuplicates() == 0, qPrintable(names.join(", ")));
                }
            }
        }
        for (const int id : book.get_quests() | std::views::keys) {
            QStringList names = names_in(quest_details(data, id, {}, nullptr));
            QVERIFY2(names.removeDuplicates() == 0, qPrintable(QString::number(id) + names.join(", ")));
        }
        // its own page has a row for each
        const creature_details page(data, azure_rathalos, user_data::rank_filter::all, nullptr);
        const QStringList cells = cells_of(*page.findChild<link_table*>("creature_zones"));
        const auto place = cells.indexOf("Frst&Hills(Day)");
        QCOMPARE(cells.mid(place, 8), (QStringList{"Frst&Hills(Day)", "Low, High, G", "Area 5", "Area 5", "", "High", "Area 4", "Does not sleep"}));
    }

    // the colour in front of the area is that of the route on the map
    void tables_of_a_monster_name_its_routes() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const user_data::reference_book& book = data->get_book();
        const auto picture = [](const QIcon& icon) { return icon.pixmap(16).toImage(); };
        const auto mark = [](const link_table& table, const QModelIndex& at) { return table.get_rows().cell_at(at)->get_mark(); };
        std::size_t named = 0;
        for (const auto& [id, creature] : book.get_creatures()) {
            if (!creature.is_large()) {
                continue;
            }
            const creature_details page(data, id, user_data::rank_filter::all, nullptr);
            const auto* zones = page.findChild<link_table*>("creature_zones");
            const auto* quests = page.findChild<link_table*>("creature_quests");
            if (zones == nullptr) {
                continue;
            }
            // what a row says about the route of each colour, by the name of the zone
            std::map<QString, std::vector<std::pair<QImage, QString>>> in_zones;
            QString zone;
            for (int row = 1; row < zones->model()->rowCount(); row++) {
                const auto cell = [&](const int column) { return zones->model()->index(row, column); };
                zone = cell(0).data().toString().isEmpty() ? zone : cell(0).data().toString();
                if (const QIcon icon = mark(*zones, cell(2)); !icon.isNull()) {
                    in_zones[zone].emplace_back(picture(icon), cell(2).data().toString());
                }
            }
            for (const auto& [name, rows] : in_zones) {
                const std::vector<user_data::zone_route> routes = book.routes_of(id, zone_called(name.toUtf8().constData()), user_data::rank_filter::all);
                QCOMPARE(rows.size(), routes.size());
                for (std::size_t number = 0; number < rows.size(); number++) {
                    QCOMPARE(rows[number].first, picture(route_drawing::sign(number, 1)));
                }
            }
            QString of_quest;
            QString in_zone;
            for (int row = 1; row < quests->model()->rowCount(); row++) {
                const auto cell = [&](const int column) { return quests->model()->index(row, column); };
                of_quest = cell(0).data().toString().isEmpty() ? of_quest : cell(0).data().toString();
                in_zone = cell(2).data().toString().isEmpty() ? in_zone : cell(2).data().toString();
                QVERIFY2(zone_called(in_zone.toUtf8().constData()) > 0, qPrintable(of_quest));
                if (const QIcon icon = mark(*quests, cell(3)); !icon.isNull()) {
                    const auto same = std::ranges::find(in_zones.at(in_zone), picture(icon), &std::pair<QImage, QString>::first);
                    QVERIFY(same != in_zones.at(in_zone).end());
                    const QStringList all = same->second.section(' ', 1).split(", ");
                    const QStringList here = cell(3).data().toString().section(' ', 1).split(", ");
                    QVERIFY2(std::ranges::all_of(here, [&](const QString& area) { return all.contains(area); }), qPrintable(of_quest + ": " + here.join(' ') + " / " + all.join(' ')));
                    named++;
                }
            }
        }
        QVERIFY(named > 400);
    }

    // the map and the chain tell the same: Rathalos goes from area 5 into 4 in three of four rounds
    void chain_shows_where_a_monster_chooses() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        constexpr int rathalos = 11;
        const int forest = zone_called("Frst&Hills(Day)");
        zone_details details(data, forest, user_data::rank_filter::all, {}, {data->get_book().subject_of_creature(rathalos)}, nullptr);
        details.resize(900, 1500);
        details.fit(900);
        details.show();
        settle();
        const auto label_of = [&](const int area) { return data->get_book().zone(forest).label_of(area).value_or(-1); };
        const std::vector<user_data::zone_route> routes = data->get_book().routes_of(rathalos, forest, user_data::rank_filter::all);
        const auto from_five = std::ranges::find_if(routes, [&](const user_data::zone_route& one) { return label_of(*one.get_areas().begin()) == 5; });
        const auto* chain = details.findChildren<route_chain_view*>("route_chain").at(from_five - routes.begin());
        const std::vector<user_data::route_stop>& stops = from_five->get_route()->get_chain();
        const auto five = std::ranges::find(stops, 5, [&](const user_data::route_stop& one) { return label_of(one.get_area()); });
        const std::vector<QRectF> places = chain->stop_places();
        const auto told_at = [&](const std::size_t stop) { return chain->sheet_at(places.at(stop).center().toPoint()); };
        const auto told = told_at(static_cast<std::size_t>(five - stops.begin()));
        QVERIFY(told);
        QCOMPARE(told->first, shown_sheet({sheet_line(std::nullopt, "Area 5")}, {sheet_part("Goes to", {sheet_line(std::nullopt, "Area 4", "75%"), sheet_line(std::nullopt, "Area 6", "25%")})}));
        for (std::size_t stop = 0; stop < stops.size(); stop++) {
            QCOMPARE(!told_at(stop), stops[stop].get_turns().size() < 2);
        }
        QVERIFY(chain->sizeHint().width() <= details.findChild<zone_map*>("zone_map")->width());
        QCOMPARE(chain->size(), chain->sizeHint());
    }

    // in the narrowest window, lying or standing
    void every_chain_fits_a_narrow_page() {
        const user_data::reference_book book = reference_book_of_game();
        constexpr int room = 300;
        QStringList wide;
        for (const auto& [id, zone] : book.get_zones()) {
            for (const int creature : book.get_creatures() | std::views::keys) {
                for (const user_data::zone_route& one : book.routes_of(creature, id, user_data::rank_filter::all)) {
                    route_chain_view chain(zone, *one.get_route(), Qt::red);
                    const QSize wanted = chain.sizeHint();
                    chain.fit(room);
                    if (chain.sizeHint().width() > room) {
                        wide << QString("%1 in %2: %3").arg(creature).arg(id).arg(chain.sizeHint().width());
                    }
                    // and back in a wide one
                    chain.fit(2000);
                    QCOMPARE(chain.sizeHint(), wanted);
                }
            }
        }
        QVERIFY2(wide.isEmpty(), qPrintable(wide.join(", ")));
    }

    // few arrows go through each other, and every stop has its own place
    void chains_are_easy_to_follow() {
        const user_data::reference_book book = reference_book_of_game();
        std::size_t chains = 0;
        for (const auto& [id, zone] : book.get_zones()) {
            for (const int creature : book.get_creatures() | std::views::keys) {
                for (const user_data::zone_route& one : book.routes_of(creature, id, user_data::rank_filter::all)) {
                    const std::vector<user_data::route_stop>& chain = one.get_route()->get_chain();
                    const std::vector<QPointF> places = chain_places::places_of(chain);
                    QCOMPARE(places.size(), chain.size());
                    QVERIFY2(chain_places::crossings(chain, places) < 2, qPrintable(QString("%1 in %2").arg(creature).arg(id)));
                    for (std::size_t first = 0; first < places.size(); first++) {
                        QVERIFY(places[first].x() >= 0 && places[first].y() >= 0);
                        for (std::size_t second = 0; second < first; second++) {
                            const QPointF way = places[first] - places[second];
                            QVERIFY2(std::hypot(way.x(), way.y()) > 0.85, qPrintable(QString("%1 in %2").arg(creature).arg(id)));
                        }
                    }
                    chains++;
                }
            }
        }
        QVERIFY(chains > 150);
    }

    // where a way begins has its colour, and nothing is drawn over it
    void starts_are_seen() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        constexpr int azure_rathalos = 49;
        zone_details details(data, zone_called("Frst&Hills(Day)"), user_data::rank_filter::all, {}, {data->get_book().subject_of_creature(azure_rathalos)}, nullptr);
        details.resize(900, 1500);
        details.fit(900);
        auto* map = details.findChild<zone_map*>("zone_map");
        const auto starts = map->start_places();
        QCOMPARE(starts.size(), std::size_t{2});
        const std::vector<arrow_label> labels = map->route_labels();
        const std::vector<QRectF> nests = map->nest_places();
        for (std::size_t number = 0; number < starts.size(); number++) {
            QCOMPARE(starts[number].size(), std::size_t{1});
            const QRectF place = starts[number].front();
            const QColor colour = map->get_routes()[number].colour;
            const QImage seen = map->grab().toImage();
            // the left edge, the number is in the corner on the right
            const QColor frame = seen.pixelColor(QPoint(qRound(place.left()) + 1, qRound(place.center().y())));
            // its edge is smoothed
            QVERIFY(std::abs(frame.red() - colour.red()) < 16 && std::abs(frame.green() - colour.green()) < 16 && std::abs(frame.blue() - colour.blue()) < 16);
            QVERIFY(std::ranges::none_of(nests, [&](const QRectF& one) { return one.intersects(place); }));
            QVERIFY(std::ranges::none_of(labels, [&](const arrow_label& one) { return one.place.intersects(place); }));
        }
        details.findChildren<QCheckBox*>("route_switch").front()->click();
        QVERIFY(map->start_places().front().empty() && !map->start_places().back().empty());
    }

    // the zone and the zoom go from page to page
    void maps_of_the_reference_look_alike() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        reference_panel panel;
        panel.resize(900, 900);
        panel.set_data(data);
        panel.show();
        panel.show_subject(data->get_book().subject_of_creature(15), user_data::rank_filter::all);
        auto* zones = child<QComboBox>(panel, "map_zone");
        zones->setCurrentIndex(zones->count() - 1);
        const QString chosen = zones->currentText();
        child<QToolButton>(panel, "zoom_in")->click();
        const double zoom = child<zone_map>(panel, "place_map")->get_zoom();
        panel.show_subject({user_data::reference_kind::quest, 2234}, user_data::rank_filter::all);
        QCOMPARE(child<zone_map>(panel, "quest_map")->get_zoom(), zoom);
        panel.show_subject(data->get_book().subject_of_creature(15), user_data::rank_filter::all);
        QCOMPARE(child<QComboBox>(panel, "map_zone")->currentText(), chosen);
        QCOMPARE(child<zone_map>(panel, "place_map")->get_zoom(), zoom);
    }

    // the sign that a monster sleeps there covers no monster and no other sign
    void every_nest_is_seen() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        int seen = 0;
        for (const int id : data->get_book().get_quests() | std::views::keys) {
            const quest_details details(data, id, {}, nullptr);
            const auto* map = details.findChild<zone_map*>("quest_map");
            if (map == nullptr) {
                continue;
            }
            const std::vector<QRectF> nests = map->nest_places();
            for (std::size_t first = 0; first < nests.size(); first++) {
                for (const user_data::quest_creature& one : data->get_book().quest(id).get_creatures()) {
                    const std::optional<QRectF> mark = map->place_of(map_layer::large_monsters, one.get_creature_id());
                    QVERIFY2(!mark || !mark->intersects(nests[first]), qPrintable(QString::number(id)));
                }
                for (std::size_t second = first + 1; second < nests.size(); second++) {
                    QVERIFY2(!nests[first].intersects(nests[second]), qPrintable(QString::number(id)));
                }
                seen++;
            }
        }
        QVERIFY(seen > 100);
    }

    void monster_tells_its_way_through_every_zone() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        const creature_details khezu(data, 15, user_data::rank_filter::all, nullptr);
        const QStringList cells = cells_of(*khezu.findChild<link_table*>("creature_zones"));
        const auto place = cells.indexOf("SnwyMntains(Day)");
        QCOMPARE(cells.at(place + 3), QString("Area 3"));
        QCOMPARE(cells.count("SnwyMntains(Day)"), 1);
        const creature_details small(data, 16, user_data::rank_filter::all, nullptr);
        QCOMPARE(small.findChild<link_table*>("creature_zones")->model()->columnCount(), 3);
    }

    void map_tells_the_veggie_elder() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const int id = zone_called("Frst&Hills(Day)");
        const user_data::veggie_trade& trade = book.get_vendors().get_veggie_trades().at(id).front();
        page.open(shown_thing(trade.get_first_id()));
        Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, id});
        settle();
        const auto* map = child<zone_map>(page, "zone_map");
        const std::optional<QRectF> place = map->place_of(map_layer::veggie_elder, 0);
        QVERIFY(place && map->place_of(map_layer::veggie_elder, 1));
        const auto told = map->sheet_at(place->center().toPoint());
        QVERIFY(told);
        QCOMPARE(told->first.get_heads().front().get_words(), QString("Veggie Elder"));
        QCOMPARE(told->first.get_parts().front().get_lines().front().get_words(), QString("Area 7"));
        const auto* places = child<link_table>(page, "sought_places");
        QCOMPARE(places->model()->index(places->model()->rowCount() - 1, 1).data().toString(), QString("Area 7, Veggie Elder"));
        QVERIFY(cells_of(*child<link_table>(page, "sought_trades")).contains(item_name(trade.get_given_id())));
    }

    // what the field of a zone offers is on its map
    void zone_finds_what_is_on_its_map() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        std::size_t offered = 0;
        for (const int zone : data->get_book().get_zones() | std::views::keys) {
            const zone_details details(data, zone, user_data::rank_filter::all, {}, {}, nullptr);
            const auto* names = details.findChild<QLineEdit*>("zone_find")->completer()->model();
            for (int row = 0; row < names->rowCount(); row++) {
                const QModelIndex index = names->index(row, 0);
                const user_data::reference_subject wanted(static_cast<user_data::reference_kind>(index.data(Qt::UserRole + 1).toInt()), index.data(Qt::UserRole + 2).toInt());
                const zone_details found(data, zone, user_data::rank_filter::all, {}, {wanted}, nullptr);
                QVERIFY2(!found.findChild<zone_map*>("zone_map")->sought_places().empty(), qPrintable(index.data().toString()));
                offered++;
            }
        }
        QVERIFY(offered > 1000);
    }

    void zone_marks_what_was_typed() {
        reference_page page;
        open_reference_page(page);
        page.show();
        open_zone(page, "SnwyMntains(Day)");
        auto* find = child<QLineEdit>(page, "zone_find");
        QTest::keyClicks(find, "zzz");
        QVERIFY(!child<QLabel>(page, "zone_find_nothing")->isHidden());
        find->clear();
        QVERIFY(child<QLabel>(page, "zone_find_nothing")->isHidden());
        // a part of the name is enough
        QTest::keyClicks(find, "chalite");
        QTest::keyClick(find, Qt::Key_Return);
        settle();
        drop_old_panels();
        QCOMPARE(child<zone_map>(page, "zone_map")->sought_places().size(), std::size_t{7});
        QVERIFY(child<reference_panel>(page, "reference_panel")->text_lines().contains("Machalite Ore"));
        // the whole name goes before the longer ones, Hard Tigrex Claw is first in the list
        find = child<QLineEdit>(page, "zone_find");
        QTest::keyClicks(find, "tigrex");
        QCOMPARE(find->completer()->currentCompletion(), QString("Hard Tigrex Claw"));
        QTest::keyClick(find, Qt::Key_Return);
        settle();
        drop_old_panels();
        QVERIFY(child<reference_panel>(page, "reference_panel")->text_lines().contains("Tigrex") && !child<zone_map>(page, "zone_map")->sought_places().empty());
        child<QToolButton>(page, "reference_back")->click();
        drop_old_panels();
        QCOMPARE(child<zone_map>(page, "zone_map")->sought_places().size(), std::size_t{7});
    }

    // the press writes the name into the field, the row has to be there still when the button is let go
    void a_click_in_the_list_marks_at_once() {
        reference_page page;
        open_reference_page(page);
        page.show();
        page.activateWindow();
        open_zone(page, "SnwyMntains(Day)");
        auto* find = child<QLineEdit>(page, "zone_find");
        find->setFocus();
        QTest::keyClicks(find, "tigrex");
        QAbstractItemView* list = find->completer()->popup();
        QTRY_VERIFY(list->isVisible());
        const QModelIndexList rows = list->model()->match(list->model()->index(0, 0), Qt::DisplayRole, "Tigrex", 1, Qt::MatchExactly);
        QVERIFY(!rows.isEmpty() && rows.front().row() > 0);
        const QPoint at = list->visualRect(rows.front()).center();
        QTest::mousePress(list->viewport(), Qt::LeftButton, {}, at);
        QTest::mouseRelease(list->viewport(), Qt::LeftButton, {}, at);
        settle();
        drop_old_panels();
        QVERIFY(child<reference_panel>(page, "reference_panel")->text_lines().contains("Tigrex"));
        QVERIFY(!child<zone_map>(page, "zone_map")->sought_places().empty());
    }

    // the sign after a name in the lists of a zone
    static void click_sign(const link_table& table, const QString& name) {
        const QAbstractItemModel& rows = *table.model();
        for (int row = 0; row < rows.rowCount(); row++) {
            for (int column = 0; column < rows.columnCount(); column++) {
                if (const QModelIndex index = rows.index(row, column); index.data().toString() == name && !table.sign_place(index).isEmpty()) {
                    QTest::mouseClick(table.viewport(), Qt::LeftButton, {}, table.sign_place(index).center());
                    settle();
                    drop_old_panels();
                    return;
                }
            }
        }
        QFAIL(qPrintable("no sign after " + name));
    }

    // a click there looks for the thing, more of them at once, another click stops
    void lists_of_a_zone_lead_to_its_map() {
        reference_page page;
        open_reference_page(page);
        page.resize(1185, 1000);
        page.show();
        open_zone(page, "SnwyMntains(Day)");
        const auto places = [&] { return child<zone_map>(page, "zone_map")->sought_places().size(); };
        const auto chips = [&] { return page.findChildren<QToolButton*>("sought_remove"); };
        click_sign(*child<link_table>(page, "gathering"), "Machalite Ore");
        QCOMPARE(places(), std::size_t{7});
        QCOMPARE(chips().size(), 1);
        click_sign(*child<link_table>(page, "zone_large"), "Tigrex");
        QCOMPARE(chips().size(), 2);
        const std::size_t both = places();
        QVERIFY(both > 7);
        // every place is in the part of its thing under its number on the map
        const QStringList told = cells_of(*child<link_table>(page, "sought_places"));
        QVERIFY(told.indexOf("Machalite Ore") >= 0 && told.indexOf("Tigrex") > told.indexOf("Machalite Ore"));
        for (std::size_t number = 1; number <= both; number++) {
            // the elder is in one of two
            QVERIFY2(!told.filter(QRegularExpression(QString("^(\\d+ or )?%1( or \\d+)?$").arg(number))).isEmpty(), qPrintable(told.join(" / ")));
        }
        // the sign tells what it does, the name still opens the thing
        const auto* large = child<link_table>(page, "zone_large");
        const QModelIndex tigrex = large->model()->match(large->model()->index(0, 0), Qt::DisplayRole, "Tigrex", 1, Qt::MatchExactly).front();
        move_with_alt(*large->viewport(), large->sign_place(tigrex).center(), Qt::NoModifier);
        QCOMPARE(tigrex.data(Qt::ToolTipRole).toString(), QString("Remove from Find"));
        // again, or its cross
        click_sign(*large, "Tigrex");
        QCOMPARE(places(), std::size_t{7});
        chips().front()->click();
        settle();
        drop_old_panels();
        QCOMPARE(places(), std::size_t{0});
        QVERIFY(chips().isEmpty() && page.findChild<QToolButton*>("whole_zone") == nullptr);
        // every change is a step
        child<QToolButton>(page, "reference_back")->click();
        drop_old_panels();
        QCOMPARE(places(), std::size_t{7});
    }

    // only what has a place on the map has a sign, a narrow panel keeps it
    void signs_are_after_what_the_map_has() {
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        for (const int zone : data->get_book().get_zones() | std::views::keys) {
            zone_details details(data, zone, user_data::rank_filter::all, {}, {}, nullptr);
            details.resize(340, 3000);
            details.fit(340);
            details.layout()->activate();
            QVERIFY2(details.minimumSizeHint().width() <= 370, qPrintable(QString("%1: %2").arg(zone).arg(details.minimumSizeHint().width())));
            const auto* names = details.findChild<QLineEdit*>("zone_find")->completer()->model();
            std::set<QString> known;
            for (int row = 0; row < names->rowCount(); row++) {
                known.insert(names->index(row, 0).data().toString());
            }
            std::set<QString> signed_names;
            for (const auto* table : details.findChildren<link_table*>()) {
                for (int row = 0; row < table->model()->rowCount(); row++) {
                    for (int column = 0; column < table->model()->columnCount(); column++) {
                        const QModelIndex index = table->model()->index(row, column);
                        const QRect sign = table->sign_place(index);
                        if (!sign.isEmpty()) {
                            signed_names.insert(index.data().toString());
                            QVERIFY2(table->visualRect(index).contains(sign), qPrintable(index.data().toString()));
                        }
                    }
                }
            }
            // the tables of the page have no row for what the monsters give
            std::ranges::for_each(signed_names, [&](const QString& name) { QVERIFY2(known.contains(name), qPrintable(name)); });
            for (const QString& name : known) {
                const std::optional<int> item = signed_names.contains(name) ? std::nullopt : reference()->game->find_item(name.toStdString());
                QVERIFY2(signed_names.contains(name) || (item && !monsters_on(data->get_book(), data->get_book().zone(zone), item, user_data::rank_filter::all).empty()), qPrintable(name));
            }
        }
    }

    void next_name_can_be_typed_at_once() {
        reference_page page;
        open_reference_page(page);
        page.show();
        page.activateWindow();
        open_zone(page, "SnwyMntains(Day)");
        child<QLineEdit>(page, "zone_find")->setFocus();
        for (const char* name : {"machalite ore", "tigrex"}) {
            auto* find = child<QLineEdit>(page, "zone_find");
            // the field of the window that has the keys, the list of names takes them from it in the tests
            QCOMPARE(page.focusWidget(), find);
            QTest::keyClicks(find, name);
            QTest::keyClick(find, Qt::Key_Return);
            settle();
            drop_old_panels();
        }
        QCOMPARE(page.findChildren<QToolButton*>("sought_remove").size(), 2);
    }

    // the map and the chain have them in the same corner, over nothing that is drawn there
    void zoom_is_on_the_widget_itself() {
        int seen = 0;
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        for (const int id : data->get_book().get_zones() | std::views::keys) {
            zone_details details(data, id, user_data::rank_filter::all, {}, {}, nullptr);
            details.resize(1100, 1500);
            details.fit(1100);
            details.show();
            auto* map = details.findChild<zone_map*>("zone_map");
            const QRect buttons = map->buttons_place();
            QCOMPARE(buttons.right(), map->width() - zoomed_widget::BUTTON_GAP - 1);
            for (const char* name : {"zoom_in", "zoom_out"}) {
                const auto* button = map->findChild<QToolButton*>(name);
                QVERIFY(button != nullptr && buttons.contains(button->geometry()));
            }
            for (const auto& point : data->get_book().zone(id).get_points()) {
                const std::optional<QRectF> place = map->place_of(map_layer::gathering, point.get_id());
                QVERIFY2(!place || !place->intersects(buttons), data->get_book().zone(id).get_name().c_str());
                seen += place ? 1 : 0;
            }
        }
        QVERIFY(seen > 200);
    }

    void chain_zooms_and_moves() {
        int pulled = 0;
        const auto data = std::make_shared<const reference_data>(reference()->game, reference()->icons, reference_book_of_game());
        quest_details details(data, 2234, {}, nullptr);
        details.resize(900, 1500);
        details.fit(900);
        details.show();
        settle();
        const auto chains = details.findChildren<route_chain_view*>("route_chain");
        QCOMPARE(chains.size(), 3);
        for (route_chain_view* const chain : chains) {
            const std::vector<QRectF> small = chain->stop_places();
            QVERIFY(!chain->is_pulled() && std::ranges::none_of(small, [&](const QRectF& one) { return one.intersects(chain->buttons_place()); }));
            QVERIFY(std::ranges::none_of(chain->labels(), [&](const arrow_label& one) { return one.place.intersects(chain->buttons_place()); }));
            auto* nearer = chain->findChild<QToolButton*>("zoom_in");
            auto* farther = chain->findChild<QToolButton*>("zoom_out");
            QVERIFY(nearer != nullptr && nearer->isEnabled() && farther != nullptr && !farther->isEnabled());
            while (nearer->isEnabled()) {
                nearer->click();
            }
            settle();
            QVERIFY(farther->isEnabled());
            QVERIFY(chain->width() <= zoomed_widget::MOST_ROOM && chain->height() <= zoomed_widget::MOST_ROOM);
            QCOMPARE(chain->stop_places().front().width(), small.front().width() * chain->get_zoom());
            const QRectF before = chain->stop_places().front();
            const QPoint middle = chain->rect().center();
            // both ways, one of them has an edge
            QPointF moved;
            for (const QPoint& way : {QPoint(40, 30), QPoint(-40, -30)}) {
                QTest::mousePress(chain, Qt::LeftButton, {}, middle);
                QTest::mouseMove(chain, middle + way);
                QTest::mouseRelease(chain, Qt::LeftButton, {}, middle + way);
                moved = chain->stop_places().front().topLeft() - before.topLeft();
                if (!moved.isNull()) {
                    break;
                }
            }
            QCOMPARE(!moved.isNull(), chain->is_pulled());
            pulled += chain->is_pulled() ? 1 : 0;
            while (farther->isEnabled()) {
                farther->click();
            }
            settle();
            QCOMPARE(chain->stop_places(), small);
        }
        QVERIFY(pulled > 0);
        // the wheel scrolls the page unless Ctrl is held
        route_chain_view* const chain = chains.front();
        const auto turn = [chain](const Qt::KeyboardModifiers keys) {
            QWheelEvent wheel(QPointF(20, 20), chain->mapToGlobal(QPointF(20, 20)), {}, {0, 120}, Qt::NoButton, keys, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(chain, &wheel);
        };
        turn({});
        QCOMPARE(chain->get_zoom(), 1.0);
        turn(Qt::ControlModifier);
        QVERIFY(chain->get_zoom() > 1);
        // what is under the mouse stays there, unless the chain is smaller than its frame or at its edge
        const QPointF mouse = QRectF(chain->rect()).center();
        chain->step_zoom(false, mouse);
        while (chain->can_step(true)) {
            chain->step_zoom(true, mouse);
        }
        const auto under_mouse = [&] {
            const QRectF first = chain->stop_places().front();
            return (mouse - first.topLeft()) / first.width();
        };
        const QPointF kept = under_mouse();
        const double near = chain->get_zoom();
        chain->step_zoom(false, mouse);
        QVERIFY(chain->get_zoom() < near && chain->is_pulled());
        const QPointF away = (under_mouse() - kept) * chain->stop_places().front().width();
        QVERIFY2(std::hypot(away.x(), away.y()) <= 2, qPrintable(QString("%1 %2").arg(away.x()).arg(away.y())));
        // a narrower window keeps the middle
        chain->fit(300);
        const QPointF middle = (QRectF(chain->rect()).center() - chain->stop_places().front().topLeft()) / chain->stop_places().front().width();
        QVERIFY(chain->width() == 300 && std::hypot(middle.x() - kept.x(), middle.y() - kept.y()) < 0.1);
    }

    // the page makes room for them when the window changes
    void chains_are_whole_at_every_width() {
        const user_data::reference_book book = reference_book_of_game();
        QStringList cut;
        for (const user_data::reference_subject& subject : {book.subject_of_creature(49), book.subject_of_creature(11), user_data::reference_subject(user_data::reference_kind::quest, 2234)}) {
            reference_page page;
            open_reference_page(page);
            page.resize(1100, 900);
            page.open(subject);
            settle();
            drop_old_panels();
            for (const int width : {1100, 552, 700, 1850, 552, 1100}) {
                page.resize(width, 900);
                settle();
                for (const route_chain_view* const chain : page.findChildren<route_chain_view*>("route_chain")) {
                    for (const QWidget* over = chain->parentWidget(); over != nullptr && qobject_cast<const QAbstractScrollArea*>(over->parentWidget()->parentWidget()) == nullptr; over = over->parentWidget()) {
                        if (!over->rect().contains(QRect(chain->mapTo(over, QPoint()), chain->size()))) {
                            cut << QString("%1 at %2: %3 high, %4 has %5").arg(subject.get_id()).arg(width).arg(chain->height()).arg(over->objectName()).arg(over->height());
                        }
                    }
                }
            }
        }
        QVERIFY2(cut.isEmpty(), qPrintable(u'\n' + cut.join(u'\n')));
    }

    // the mouse stays where it is, and so does everything on the page but the picture under it
    void chain_zooms_in_its_place() {
        const user_data::reference_book book = reference_book_of_game();
        QStringList moved;
        for (const user_data::reference_subject& subject : {book.subject_of_creature(11), book.subject_of_creature(49), user_data::reference_subject(user_data::reference_kind::quest, 2234)}) {
            for (const int width : {552, 1100, 1850}) {
                reference_page page;
                open_reference_page(page);
                page.resize(width, 900);
                page.open(subject);
                settle();
                drop_old_panels();
                const auto chains = page.findChildren<route_chain_view*>("route_chain");
                QVERIFY(!chains.empty());
                const auto places = [&] { return chains | std::views::transform([](const route_chain_view* one) { return QRect(one->mapToGlobal(QPoint()), one->size()); }) | std::ranges::to<std::vector>(); };
                const std::vector<QRect> before = places();
                for (route_chain_view* const chain : chains) {
                    auto* nearer = chain->findChild<QToolButton*>("zoom_in");
                    const QPoint mouse = nearer->mapToGlobal(nearer->rect().center());
                    while (nearer->isEnabled()) {
                        nearer->click();
                        settle();
                        if (places() != before || !nearer->rect().contains(nearer->mapFromGlobal(mouse))) {
                            const QPoint way = nearer->mapToGlobal(nearer->rect().center()) - mouse;
                            moved << QString("%1 %2 at %3, zoom %4: button by %5,%6, chain %7x%8 to %9x%10").arg(static_cast<int>(subject.get_kind())).arg(subject.get_id()).arg(width).arg(chain->get_zoom()).arg(way.x()).arg(way.y()).arg(before[static_cast<std::size_t>(chains.indexOf(chain))].width()).arg(before[static_cast<std::size_t>(chains.indexOf(chain))].height()).arg(chain->width()).arg(chain->height());
                        }
                    }
                    while (chain->can_step(false)) {
                        chain->step_zoom(false, {});
                    }
                    settle();
                }
            }
        }
        QVERIFY2(moved.isEmpty(), qPrintable(u'\n' + moved.join(u'\n')));
    }

    // the mouse holds the corner, the rest of the page makes room in the same round of events
    void maps_and_chains_are_stretched() {
        const user_data::reference_book book = reference_book_of_game();
        const auto drag = [](QWidget* grip, const QPoint& way) {
            const QPoint from = grip->rect().center();
            QTest::mousePress(grip, Qt::LeftButton, {}, from);
            const QPoint start = grip->mapToGlobal(from);
            for (const int part : {1, 2, 3}) {
                QTest::mouseMove(grip, grip->mapFromGlobal(start + way * part / 3));
            }
            QTest::mouseRelease(grip, Qt::LeftButton, {}, grip->mapFromGlobal(start + way));
        };
        reference_page page;
        open_reference_page(page);
        page.resize(1850, 900);
        page.open(book.subject_of_creature(11));
        settle();
        drop_old_panels();
        auto* map = child<zone_map>(page, "place_map");
        QCOMPARE(map->size(), QSize(zoomed_widget::MOST_ROOM, zoomed_widget::MOST_ROOM));
        // the zoom leaves the frame as it is
        while (map->can_step(false)) {
            map->step_zoom(false, {});
            QCOMPARE(map->size(), QSize(zoomed_widget::MOST_ROOM, zoomed_widget::MOST_ROOM));
        }
        const auto whole = [&page] {
            return std::ranges::all_of(page.findChildren<zoomed_widget*>(), [](const zoomed_widget* one) {
                for (const QWidget* over = one->parentWidget(); qobject_cast<const QAbstractScrollArea*>(over->parentWidget()->parentWidget()) == nullptr; over = over->parentWidget()) {
                    if (!over->rect().contains(QRect(one->mapTo(over, QPoint()), one->size()))) {
                        return false;
                    }
                }
                return true;
            });
        };
        const auto chains = page.findChildren<route_chain_view*>("route_chain");
        QVERIFY(chains.size() >= 2);
        for (zoomed_widget* const one : std::vector<zoomed_widget*>{map, chains[0], chains[1]}) {
            const QSize before = one->size();
            const QPoint place = one->mapTo(one->window(), QPoint());
            auto* grip = child<QWidget>(*one, "frame_grip");
            drag(grip, {60, 90});
            QCOMPARE(one->size(), before + QSize(60, 90));
            QCOMPARE(grip->geometry().bottomRight(), one->rect().bottomRight());
            QVERIFY(whole());
            settle();
            QCOMPARE(one->mapTo(one->window(), QPoint()), place);
        }
        // smaller at the end of the page, where the page scrolls back in the same round
        auto* panel = child<reference_panel>(page, "reference_panel");
        panel->verticalScrollBar()->setValue(panel->verticalScrollBar()->maximum());
        const int long_page = panel->widget()->height();
        drag(child<QWidget>(*chains[1], "frame_grip"), {-40, -60});
        const int scrolled = panel->verticalScrollBar()->value();
        const QPoint at_once = chains[1]->mapTo(chains[1]->window(), QPoint());
        QCOMPARE(panel->widget()->height(), long_page - 60);
        settle();
        QCOMPARE(panel->verticalScrollBar()->value(), scrolled);
        QCOMPARE(chains[1]->mapTo(chains[1]->window(), QPoint()), at_once);
        // the whole chain grows with it
        QVERIFY(!chains[0]->is_pulled() && chains[0]->get_zoom() == 1);
        const QSize of_map = map->size();
        const QSize of_chain = chains[1]->size();
        // neither out of the page nor to nothing
        drag(child<QWidget>(*chains[0], "frame_grip"), {5000, 9000});
        QVERIFY(chains[0]->height() == zoomed_widget::MOST_HEIGHT && whole());
        QVERIFY(chains[0]->mapTo(chains[0]->window(), QPoint(chains[0]->width(), 0)).x() <= page.width());
        drag(child<QWidget>(*chains[0], "frame_grip"), {-5000, -9000});
        QCOMPARE(chains[0]->size(), zoomed_widget::LEAST_FRAME);
        QVERIFY(!chains[0]->is_pulled());
        // other pages and the same one again have them as they were left
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 2234));
        settle();
        drop_old_panels();
        QCOMPARE(child<zone_map>(page, "quest_map")->size(), of_map);
        page.open(book.subject_of_creature(11));
        settle();
        drop_old_panels();
        QCOMPARE(child<zone_map>(page, "place_map")->size(), of_map);
        const auto again = page.findChildren<route_chain_view*>("route_chain");
        QCOMPARE(again[0]->size(), zoomed_widget::LEAST_FRAME);
        QCOMPARE(again[1]->size(), of_chain);
        // as at first
        QTest::mouseDClick(child<QWidget>(*again[0], "frame_grip"), Qt::LeftButton);
        QCOMPARE(again[0]->width(), 480);
        QTest::mouseDClick(child<QWidget>(*child<zone_map>(page, "place_map"), "frame_grip"), Qt::LeftButton);
        QCOMPARE(child<zone_map>(page, "place_map")->size(), QSize(zoomed_widget::MOST_ROOM, zoomed_widget::MOST_ROOM));
    }

    void map_can_be_brought_nearer() {
        reference_page page;
        open_reference_page(page);
        page.resize(1850, 1000);
        open_zone(page, "Frst&Hills(Day)");
        QCOMPARE(child<zone_map>(page, "zone_map")->get_zoom(), 4.0);
        for (int step = 0; step < 2; step++) {
            child<QToolButton>(page, "zoom_in")->click();
        }
        auto* map = child<zone_map>(page, "zone_map");
        const user_data::reference_book book = reference_book_of_game();
        const user_data::zone_page& zone = book.zone(zone_called("Frst&Hills(Day)"));
        QCOMPARE(map->get_zoom(), 6.0);
        QCOMPARE(map->width(), std::min(6 * zone.get_picture().get_width(), zone_map::MOST_ROOM));
        // a click still finds a point that is in sight
        const auto in_sight = std::ranges::find_if(zone.get_points(), [&](const user_data::gather_point& one) {
            const auto place = map->place_of(map_layer::gathering, one.get_id());
            return place && QRectF(map->rect()).contains(*place);
        });
        QVERIFY(in_sight != zone.get_points().end());
        const user_data::gather_point& point = *in_sight;
        QTest::mouseClick(map, Qt::LeftButton, {}, map->place_of(map_layer::gathering, point.get_id())->center().toPoint());
        QVERIFY(child<QWidget>(page, "point_told") != nullptr);
        // the next zone is as near
        open_zone(page, "Desert(Day)");
        drop_old_panels();
        QCOMPARE(child<zone_map>(page, "zone_map")->get_zoom(), 6.0);
        for (int step = 0; step < 9; step++) {
            child<QToolButton>(page, "zoom_out")->click();
        }
        QCOMPARE(child<zone_map>(page, "zone_map")->get_zoom(), 1.0);
        QVERIFY(!child<QToolButton>(page, "zoom_out")->isEnabled() && child<QToolButton>(page, "zoom_in")->isEnabled());
    }

    void a_map_larger_than_its_room_is_dragged() {
        reference_page page;
        open_reference_page(page);
        page.resize(552, 700);
        page.open(user_data::reference_subject(user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")));
        settle();
        auto* map = child<zone_map>(page, "zone_map");
        const int room = map->width();
        // the point under the mouse stays there
        const QPointF kept = map->place_of(map_layer::veggie_elder, 0)->center();
        const auto turn = [&](const Qt::KeyboardModifiers keys) {
            QWheelEvent event(kept, map->mapToGlobal(kept), {}, {0, 120}, Qt::NoButton, keys, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(map, &event);
        };
        const double before = map->get_zoom();
        turn(Qt::NoModifier);
        QCOMPARE(map->get_zoom(), before);
        for (int step = 0; step < 4; step++) {
            turn(Qt::ControlModifier);
        }
        QVERIFY(map->get_zoom() > before && map->width() <= room);
        const QPointF moved = map->place_of(map_layer::veggie_elder, 0)->center() - kept;
        QVERIFY2(std::hypot(moved.x(), moved.y()) <= 4, qPrintable(QString("%1 %2").arg(moved.x()).arg(moved.y())));
        const QPointF start = map->place_of(map_layer::veggie_elder, 0)->center();
        QSignalSpy clicked(map, &zone_map::point_clicked);
        const QPoint from = map->rect().center();
        QTest::mousePress(map, Qt::LeftButton, {}, from);
        QTest::mouseMove(map, from + QPoint(-30, 20));
        QTest::mouseMove(map, from + QPoint(-60, -40));
        QTest::mouseRelease(map, Qt::LeftButton, {}, from + QPoint(-60, -40));
        QCOMPARE(map->place_of(map_layer::veggie_elder, 0)->center() - start, QPointF(-60, -40));
        QCOMPARE(clicked.count(), 0);
        // a narrower window keeps the middle
        const QPointF middle = map->place_of(map_layer::veggie_elder, 0)->center() - QRectF(map->rect()).center();
        const int before_narrow = map->width();
        map->fit(before_narrow - 100);
        const QPointF after = map->place_of(map_layer::veggie_elder, 0)->center() - QRectF(map->rect()).center();
        QVERIFY(map->width() == before_narrow - 100 && std::hypot(after.x() - middle.x(), after.y() - middle.y()) <= 2);
        // what is looked for is in sight
        page.open(shown_thing(*reference()->game->find_item("Honey")));
        Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")});
        settle();
        drop_old_panels();
        const auto* shown = child<zone_map>(page, "zone_map");
        QVERIFY(std::ranges::any_of(shown->sought_places(), [&](const QRectF& one) { return QRectF(shown->rect()).contains(one); }));
    }

    void quests_the_hunter_cleared_are_marked() {
        reference_page page;
        open_reference_page(page);
        auto* list = child<QTreeView>(page, "reference_list");
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto marked = [&](const int quest) {
            page.open(user_data::reference_subject(user_data::reference_kind::quest, quest));
            return list->currentIndex().data(reference_list_model::cleared_role).toBool();
        };
        // nothing is known without a save
        QVERIFY(!marked(10104));
        QVERIFY(panel->text_lines().filter("Cleared").isEmpty());
        page.set_cleared({287, 321});
        QVERIFY(panel->text_lines().contains("Cleared Yes"));
        QVERIFY(marked(10104) && marked(10302) && !marked(10501));
        QVERIFY(panel->text_lines().contains("Cleared No"));
        // the game does not note the events
        QVERIFY(!marked(60001));
        QVERIFY(panel->text_lines().filter("Cleared").isEmpty());
        // the mark takes a place of its own
        page.open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
        const QImage with = list->grab(list->visualRect(list->currentIndex())).toImage();
        page.set_cleared({321});
        QVERIFY(with != list->grab(list->visualRect(list->currentIndex())).toImage());
        QVERIFY(panel->text_lines().contains("Cleared No"));
        page.set_cleared({});
        QVERIFY(panel->text_lines().filter("Cleared").isEmpty());
    }

    void read_save_marks_the_cleared_quests() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const auto hunter = [](std::optional<user_data::hunter_progress> progress) {
            return user_data::owned_list({}, {}, {}, {}, 0, search_logic::hunter_sex::male, std::move(progress));
        };
        user_data::owned_records::open(files.get_user_data())
            .replace_owned(user_data::save_source("/saves/MHP2NDG.BIN", 0, "New", "2026-12-31T10:00:00Z"), hunter(user_data::hunter_progress({}, 0, {287})));
        main_window window(files, settings);
        auto* page = child<reference_page>(window, "reference_page");
        page->open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
        QVERIFY(child<reference_panel>(*page, "reference_panel")->text_lines().contains("Cleared Yes"));
    }

    void monster_tells_its_type() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        page.open(book.subject_of_creature(11));
        QCOMPARE(panel->text_lines().value(1), QString("Flying Wyvern"));
        // and what a break needs in full
        const auto fire = std::ranges::find_if(book.get_creatures(), [](const auto& one) { return std::ranges::any_of(one.second.get_breaks(), [](const user_data::creature_break& broken) { return creature_words::needed_element(broken).has_value(); }); });
        QVERIFY(fire != book.get_creatures().end());
        page.open(book.subject_of_creature(fire->first));
        QVERIFY(!panel->text_lines().filter(QRegularExpression("\\| .*(fire|water|thunder|ice|dragon) element")).isEmpty());
    }

    // he is where the game puts him, what crowds him moves aside
    void veggie_elder_stands_in_his_place() {
        reference_page page;
        open_reference_page(page);
        page.resize(1400, 900);
        const user_data::reference_book book = reference_book_of_game();
        for (const auto& [id, places] : book.get_vendors().get_veggie_spots()) {
            page.open(user_data::reference_subject(user_data::reference_kind::zone, id));
            settle();
            const auto* map = child<zone_map>(page, "zone_map");
            const double zoom = map->width() / static_cast<double>(book.zone(id).get_picture().get_width());
            for (int number = 0; number < 2; number++) {
                const user_data::picture_spot& spot = places.at(static_cast<std::size_t>(number)).get_spot();
                const QPointF away = map->place_of(map_layer::veggie_elder, number)->center() - QPointF(spot.get_x(), spot.get_y()) * zoom;
                // the two are near each other, the second one makes room for the first
                QVERIFY2(std::hypot(away.x(), away.y()) <= (number == 0 ? 2 : 20), book.zone(id).get_name().c_str());
            }
        }
    }

    // the game has no drawing of the secret area, its frame holds the points of it and no other place
    void secret_area_is_framed() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        int framed = 0;
        for (const auto& [id, zone] : book.get_zones()) {
            page.open(user_data::reference_subject(user_data::reference_kind::zone, id));
            const QRectF frame = child<zone_map>(page, "zone_map")->get_secret();
            for (const user_data::gather_point& point : zone.get_points()) {
                if (!zone.label_of(point.get_area())) {
                    QVERIFY2(frame.contains(QPointF(point.get_spot().get_x(), point.get_spot().get_y())), zone.get_name().c_str());
                }
            }
            framed += frame.isEmpty() ? 0 : 1;
            drop_old_panels();
        }
        QCOMPARE(framed, 13);
    }

    void every_felyne_picture_is_of_an_item() {
        const auto& game = *reference()->game;
        const user_data::reference_book book = reference_book_of_game();
        for (const user_data::felyne_skill_row& skill : book.get_vendors().get_skills()) {
            QVERIFY2(game.find_item(felyne_looks::item_of(skill.get_name())), skill.get_name().c_str());
        }
        using enum user_data::food_kind;
        for (const user_data::food_kind food : {meat, vegetable, fish, bran, fruit, milk, drink}) {
            QVERIFY(game.find_item(felyne_looks::item_of(food)));
        }
        using user_data::meal_effect;
        for (const meal_effect effect : {meal_effect::attack, meal_effect::defence, meal_effect::health, meal_effect::stamina}) {
            QVERIFY(game.find_item(felyne_looks::item_of(effect)));
        }
    }

    // the same both ways round, and as wide as the panel at most
    void meals_are_in_a_chart() {
        reference_page page;
        open_reference_page(page);
        open_vendor(page, user_data::vendor::kitchen);
        window_tips tips(&page);
        tips.set_game(reference()->game, reference()->icons);
        for (const int width : {552, 1400}) {
            page.resize(width, 1000);
            settle();
            auto* chart = child<meal_chart>(page, "kitchen_meals");
            QVERIFY(chart->geometry().right() < child<reference_panel>(page, "reference_panel")->viewport()->width());
            std::map<QString, QStringList> found;
            for (int y = 0; y < chart->height(); y += 6) {
                for (int x = 0; x < chart->width(); x += 6) {
                    if (const auto sheet = chart->sheet_at({x, y})) {
                        QVERIFY(sheet->second.contains(x, y));
                        QStringList heads;
                        for (const sheet_line& one : sheet->first.get_heads()) {
                            QVERIFY(one.get_icon().has_value());
                            heads << one.get_words();
                        }
                        if (const QString name = heads.join(" + "); !found.contains(name)) {
                            found.emplace(name, tip_at(*chart, {x, y}));
                            QVERIFY(shown_tip()->can_pin());
                        }
                    }
                }
            }
            const QStringList& meal = found.at("Fruit + Milk");
            QCOMPARE(meal.first(3), QStringList({"Fruit + Milk", "Health +50", "Dragon res +5"}));
            QCOMPARE(found.at("Milk + Fruit").first(3), QStringList({"Milk + Fruit", "Health +50", "Dragon res +5"}));
            // what to cook it from, by the level of the first cook
            QVERIFY2(meal.indexOf("Fruit") > 2 && meal.indexOf("Milk") > meal.indexOf("Fruit") + 1 && meal.last().contains(QRegularExpression(" \\| Lv \\d$")), qPrintable(meal.join('\n')));
            QVERIFY2(found.at("Drink").contains("Goldenfish Brew | Lv 9"), qPrintable(found.at("Drink").join('\n')));
            QVERIFY2(found.at("Fruit").contains("Milk | Health +50, Dragon res +5"), qPrintable(found.at("Fruit").join('\n')));
        }
        // the cards of the ingredients and of the skills have them too
        const auto card_tips = [&](const char* name) {
            std::map<QString, QStringList> out;
            for (QWidget* card : child<card_grid>(page, name)->findChildren<info_card*>()) {
                const QStringList told = tip_over(*card);
                out.emplace(told.value(0), told);
            }
            return out;
        };
        QVERIFY(card_tips("kitchen_ingredients").at("Fruit").contains("Milk | Health +50, Dragon res +5"));
        open_vendor(page, user_data::vendor::hire);
        const auto skills = card_tips("felyne_skills");
        QVERIFY(skills.at("Felyne Gunpowder").last().contains("Barrel-Bombs"));
        // the only one the game does not explain
        QCOMPARE(skills.at("Mega Lucky Cat").last(), QString("One more item in the main reward of a quest. The game has no description of its own."));
        open_vendor(page, user_data::vendor::kitchen);
        // fewer cooks do less
        child<QComboBox>(page, "kitchen_cooks")->setCurrentIndex(0);
        drop_old_panels();
        QVERIFY(child<reference_panel>(page, "reference_panel")->findChildren<meal_chart*>().size() == 1);
    }

    // the panel of every item that comes from somewhere has a link to each of its sources and no other
    void every_source_is_on_its_item() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const user_data::reference_catalog catalog(*reference()->game, book);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        std::map<int, std::multiset<user_data::reference_subject>> expected;
        for (const auto& [item, source] : all_sources(book)) {
            expected[item].insert(source.get_from());
        }
        int decorations = 0;
        for (const auto& [item, from] : expected) {
            const std::optional<user_data::reference_subject> subject = catalog.of_item(item);
            if (!subject) {
                continue;
            }
            decorations += subject->get_kind() == user_data::reference_kind::decoration;
            page.open(*subject);
            std::multiset<user_data::reference_subject> told;
            for (const link_table* table : panel->widget()->findChildren<link_table*>()) {
                if (table->get_kind() != table_kind::sources && table->get_kind() != table_kind::vendor_sources) {
                    continue;
                }
                for (int row = 0; row < table->model()->rowCount(); row++) {
                    if (const table_cell* cell = table->get_rows().cell_at(table->model()->index(row, 0)); cell->get_subject()) {
                        told.insert(*cell->get_subject());
                    }
                }
            }
            QVERIFY2(told == from, qPrintable(QString("%1: %2 of %3").arg(item_name(item)).arg(told.size()).arg(from.size())));
            drop_old_panels();
        }
        QVERIFY(expected.size() > 800);
        QVERIFY(decorations > 40);
    }

    // both ways: what the quest gives is what the items say of it
    void every_quest_gives_what_the_items_say() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        std::map<int, given_rows> expected;
        for (const auto& [item, source] : all_sources(book)) {
            if (source.get_from().get_kind() == user_data::reference_kind::quest) {
                const int quest = source.get_from().get_id();
                const bool sure = source.get_way() == user_data::source_way::reward && book.quest(quest).get_rewards().at(static_cast<std::size_t>(source.get_detail())).is_sure({item, source.get_amount(), *source.get_chance()});
                expected[quest].emplace(item_name(item), amount_text(source.get_amount()), sure ? QString("Always") : source.get_chance() ? QString("%1%").arg(*source.get_chance()) : QString());
            }
        }
        for (const int quest : book.get_quests() | std::views::keys) {
            page.open(user_data::reference_subject(user_data::reference_kind::quest, quest));
            QVERIFY2(given_on(*panel) == expected[quest], qPrintable(panel->text_lines().value(0)));
            drop_old_panels();
        }
        QCOMPARE(book.get_quests().size(), std::size_t{502});
    }

    void every_monster_gives_what_the_items_say() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const std::vector<std::pair<int, user_data::material_source>> sources = all_sources(book);
        int count = 0;
        for (const user_data::rank_filter filter : {user_data::rank_filter::low, user_data::rank_filter::high, user_data::rank_filter::g}) {
            child<QComboBox>(page, "reference_rank")->setCurrentIndex(static_cast<int>(filter));
            std::map<int, given_rows> expected;
            for (const auto& [item, source] : sources) {
                if (source.get_way() >= user_data::source_way::carve && source.get_way() <= user_data::source_way::broken_part && user_data::shows(filter, source.get_rank())) {
                    expected[source.get_from().get_id()].emplace(item_name(item), amount_text(source.get_amount()), QString("%1%").arg(source.get_chance().value()));
                    count++;
                }
            }
            for (const int creature : book.get_creatures() | std::views::keys) {
                page.open(book.subject_of_creature(creature));
                QVERIFY2(given_on(*panel) == expected[creature], qPrintable(panel->text_lines().value(0) + ' ' + QString::number(static_cast<int>(filter))));
                drop_old_panels();
            }
        }
        // as many as the sources have in all
        QCOMPARE(count, 3084);
    }

    // the columns of the ranks hold what the items say, the elder has his own tables
    void every_zone_gives_what_the_items_say() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        using user_data::guide_rank;
        using user_data::source_way;
        using row = std::tuple<QString, QString, QString>; // item, way, rank
        std::map<int, std::set<row>> gathered;
        std::map<int, std::set<QString>> traded;
        std::map<int, std::set<QString>> gifts;
        const std::map<source_way, QString> ways{{source_way::gather, "Gather"}, {source_way::mine, "Mine"}, {source_way::bugs, "Bugs"}};
        for (const auto& [item, source] : all_sources(book)) {
            const int zone = source.get_from().get_id();
            if (ways.contains(source.get_way())) {
                gathered[zone].emplace(item_name(item), ways.at(source.get_way()), rank_words::short_name(*source.get_rank()));
            }
            else if (source.get_way() == source_way::veggie_trade) {
                traded[zone].insert(item_name(item));
            }
            else if (source.get_way() == source_way::veggie_gift) {
                gifts[zone].insert(item_name(item));
            }
        }
        const QString first = rank_words::short_name(guide_rank::first);
        const QString low = rank_words::short_name(guide_rank::low);
        const QStringList kept{first, low, rank_words::short_name(guide_rank::high), rank_words::short_name(guide_rank::g)};
        for (const int zone : book.get_zones() | std::views::keys) {
            page.open(user_data::reference_subject(user_data::reference_kind::zone, zone));
            const QByteArray name = panel->text_lines().value(0).toUtf8();
            std::set<row> told;
            if (const auto* table = panel->widget()->findChild<link_table*>("gathering")) {
                for (int line = 1; line < table->model()->rowCount(); line++) {
                    for (int column = 2; column < table->model()->columnCount(); column++) {
                        const QString rank = table->model()->index(0, column).data().toString();
                        if (kept.contains(rank) && !table->get_rows().is_heading(line) && !table->model()->index(line, column).data().toString().isEmpty()) {
                            told.emplace(table->model()->index(line, 0).data().toString(), table->model()->index(line, 1).data().toString(), rank);
                        }
                    }
                }
            }
            QVERIFY2(std::ranges::includes(told, gathered[zone]), name);
            for (const auto& [item, way, rank] : told) {
                // the items leave out the first quests where they give the same
                QVERIFY2(gathered[zone].contains({item, way, rank}) || (rank == first && gathered[zone].contains({item, way, low})), name + ' ' + item.toUtf8());
            }
            const auto column_of = [&](const char* table_name, const std::vector<int>& columns, const int from) {
                std::set<QString> out;
                if (const auto* table = panel->widget()->findChild<link_table*>(table_name)) {
                    for (int line = from; line < table->model()->rowCount(); line++) {
                        for (const int column : columns) {
                            out.insert(table->model()->index(line, column).data().toString());
                        }
                    }
                }
                return out;
            };
            QVERIFY2(column_of("veggie_trades", {2, 3}, 2) == traded[zone], name);
            QVERIFY2(column_of("veggie_gifts", {0}, 1) == gifts[zone], name);
            drop_old_panels();
        }
        QVERIFY(gathered.size() > 20);
        QCOMPARE(traded.size() - static_cast<std::size_t>(std::ranges::count_if(traded, [](const auto& one) { return one.second.empty(); })), std::size_t{12});
    }

    void every_vendor_gives_what_the_items_say() {
        reference_page page;
        open_reference_page(page);
        const user_data::reference_book book = reference_book_of_game();
        const auto* panel = child<reference_panel>(page, "reference_panel");
        using user_data::vendor;
        std::map<vendor, std::multiset<std::pair<QString, QString>>> expected; // item and amount
        for (const auto& [item, source] : all_sources(book)) {
            if (source.get_from().get_kind() == user_data::reference_kind::vendor) {
                expected[static_cast<vendor>(source.get_from().get_id())].emplace(item_name(item), amount_text(source.get_amount()));
            }
        }
        QCOMPARE(expected.size(), std::size_t{7}); // the kitchen and the Felynes give no items
        for (const vendor seller : {vendor::village_shop, vendor::guild_shop, vendor::traveller, vendor::points, vendor::gifts}) {
            open_vendor(page, seller);
            const auto* table = panel->widget()->findChild<link_table*>();
            std::multiset<std::pair<QString, QString>> told;
            // the offers have their numbers and chances above the items
            for (int line = seller == vendor::traveller ? 3 : 0; line < table->model()->rowCount(); line++) {
                // a second condition has a line without an item
                if (const QString item = table->model()->index(line, 0).data().toString(); !item.isEmpty() && !table->get_rows().is_heading(line) && !table->get_rows().is_head(line)) {
                    told.emplace(item, seller == vendor::gifts ? table->model()->index(line, 1).data().toString() : QString());
                }
            }
            QVERIFY2(told == expected[seller], qPrintable(panel->text_lines().value(0)));
        }
        open_vendor(page, vendor::farm);
        std::multiset<std::pair<QString, QString>> farm;
        for (const auto& [item, amount, chance] : given_on(*panel)) {
            farm.emplace(item, amount);
        }
        QVERIFY(farm == expected[vendor::farm]);
        open_vendor(page, vendor::trenya);
        std::multiset<std::pair<QString, QString>> brought;
        const auto* table = child<link_table>(page, "trenya_items");
        // the amounts of an item at every place, whatever the price
        std::set<std::tuple<int, QString, QString>> here;
        int place = 0;
        for (int line = 1; line < table->model()->rowCount(); line++) {
            place += table->get_rows().is_heading(line) ? 1 : 0;
            for (int column = 2; column < 7; column++) {
                const QStringList tip = table->model()->index(line, column).data(Qt::ToolTipRole).toString().split(u'\n');
                for (const QString& part : tip.mid(1)) {
                    here.emplace(place, table->model()->index(line, 0).data().toString(), part.section(u' ', 0, 0));
                }
            }
        }
        for (const auto& [where, item, amount] : here) {
            brought.emplace(item, amount);
        }
        QVERIFY(brought == expected[vendor::trenya]);
    }

    // a material, its monster, a quest of it, the zone of that and a material from there; back through all of them where they stood
    void history_crosses_the_kinds() {
        reference_page page;
        open_reference_page(page);
        page.resize(900, 500);
        const auto* panel = child<reference_panel>(page, "reference_panel");
        const auto* back = child<QToolButton>(page, "reference_back");
        const auto* kinds = child<QTabBar>(page, "reference_kinds");
        const user_data::reference_book book = reference_book_of_game();
        const auto& [quest_id, quest] = *std::ranges::find_if(book.get_quests(), [](const auto& one) { return one.second.get_texts().get_name() == "The Carnivorous Leader"; });
        const int monster = quest.get_creatures().front().get_creature_id();
        const int item = book.creature(monster).get_gains().front().get_rows().front().get_item_id();
        const int found = book.zone(quest.get_zone_id()).shares_in(user_data::guide_rank::low).front().get_item_id();
        page.open(shown_thing(item));
        settle();
        // clicks the first link to it in the tables
        const auto follow = [&](const user_data::reference_subject& to) {
            for (link_table* table : panel->widget()->findChildren<link_table*>()) {
                for (int row = 0; row < table->model()->rowCount(); row++) {
                    for (int column = 0; column < table->model()->columnCount(); column++) {
                        const QModelIndex index = table->model()->index(row, column);
                        const table_cell* cell = table->get_rows().cell_at(index);
                        if (cell != nullptr && cell->get_subject() == to) {
                            const QPoint place = table->visualRect(index).topLeft() + QPoint(30, 8);
                            panel->verticalScrollBar()->setValue(table->viewport()->mapTo(panel->widget(), place).y() - 100);
                            const int stood = panel->verticalScrollBar()->value();
                            QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, place);
                            settle();
                            return stood;
                        }
                    }
                }
            }
            return -1;
        };
        using user_data::reference_kind;
        const std::vector<user_data::reference_subject> way{book.subject_of_creature(monster), {reference_kind::quest, quest_id}, {reference_kind::zone, quest.get_zone_id()}, {reference_kind::material, found}};
        std::vector<std::tuple<int, QString, int>> left;
        for (const user_data::reference_subject& next : way) {
            const int kind = kinds->currentIndex();
            const QString name = panel->text_lines().value(0);
            left.emplace_back(kind, name, follow(next));
            QVERIFY2(std::get<2>(left.back()) >= 0, qPrintable(name));
            QCOMPARE(kinds->currentIndex(), static_cast<int>(next.get_kind()));
        }
        QCOMPARE(panel->text_lines().value(0), item_name(found));
        QVERIFY(std::ranges::any_of(left, [](const auto& one) { return std::get<2>(one) > 0; }));
        for (const auto& [kind, name, stood] : left | std::views::reverse) {
            QVERIFY(back->isEnabled());
            child<QToolButton>(page, "reference_back")->click();
            settle();
            QCOMPARE(kinds->currentIndex(), kind);
            QCOMPARE(panel->text_lines().value(0), name);
            QCOMPARE(panel->verticalScrollBar()->value(), stood);
        }
        QCOMPARE(panel->text_lines().value(0), item_name(item));
    }

    // minutes in one go, side by side as neighbours they fall into other parts of ctest
    void every_thing_can_be_opened_1() {
        open_things(0);
    }

    void every_thing_can_be_opened_2() {
        open_things(1);
    }

    void every_thing_can_be_opened_3() {
        open_things(2);
    }

    void every_thing_can_be_opened_4() {
        open_things(3);
    }

    void every_thing_can_be_opened_5() {
        open_things(4);
    }

    void every_thing_can_be_opened_6() {
        open_things(5);
    }

    void every_thing_can_be_opened_7() {
        open_things(6);
    }

    void every_thing_can_be_opened_8() {
        open_things(7);
    }

    void panel_follows_the_colours() {
        const auto light = picture_palette_scope(false);
        reference_page page;
        open_reference_page(page);
        page.open(shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, reference()->game->get_weapons().find("Buster Blade")->get_id())));
        const reference_link* link = reference_link_to(page, "Buster Sword+");
        QCOMPARE(link->palette().color(QPalette::WindowText), link_colour(picture_palette(false)));
        const auto dark = picture_palette_scope(true);
        recolour_tree(&page);
        QCOMPARE(link->palette().color(QPalette::WindowText), link_colour(picture_palette(true)));
        QVERIFY(link_colour(picture_palette(true)) != link_colour(picture_palette(false)));
    }

    // some desktop themes have a palette of their own for lists
    void tables_have_the_colours_of_the_panel() {
        const auto dark = picture_palette_scope(true);
        reference_page page;
        open_reference_page(page);
        page.open(shown_thing(*reference()->game->find_item("Machalite Ore")));
        auto* table = child<reference_panel>(page, "reference_panel")->widget()->findChild<link_table*>();
        const QImage before = table->grab().toImage();
        const QPalette lists = QApplication::palette("QAbstractItemView");
        const auto restore = qScopeGuard([&lists] { QApplication::setPalette(lists, "QAbstractItemView"); });
        QPalette other = picture_palette(true);
        other.setColor(QPalette::Link, QColor(0, 160, 60));
        other.setColor(QPalette::WindowText, QColor(200, 120, 40));
        QApplication::setPalette(other, "QAbstractItemView");
        QCOMPARE(table->palette().color(QPalette::Link), other.color(QPalette::Link));
        QCOMPARE(table->grab().toImage(), before);
    }

    // a card with a weapon in the window, open
    static set_card* opened_card(main_window& window) {
        window.resize(1500, 1000);
        window.show();
        window.start_search(user_data::search_conditions({"Guts"}, true, true, 3, "", data_structures::exclusions(), 1000, 100));
        if (!QTest::qWaitFor([&] { return child<QPushButton>(window, "stop_button")->isHidden(); }, 30000)) {
            return nullptr;
        }
        const QList<set_card*> cards = window.findChildren<set_card*>();
        if (cards.isEmpty()) {
            return nullptr;
        }
        cards.front()->toggle();
        child<cost_section>(*cards.front(), "cost_section")->choose_weapon(reference()->game->get_weapons().find("Ancient Blade")->get_id());
        settle();
        return cards.front();
    }

    static QString thing_name(const shown_thing& thing) {
        const user_data::reference_catalog catalog(*reference()->game, reference_book_of_game());
        const int* item = std::get_if<int>(&thing);
        const std::optional<user_data::reference_subject> subject = item != nullptr ? catalog.of_item(*item) : catalog.of_gear(std::get<user_data::gear_ref>(thing));
        const auto& entries = catalog.entries(subject->get_kind());
        return QString::fromStdString(std::ranges::find(entries, *subject, &user_data::reference_entry::get_subject)->get_name());
    }

    void shift_click_opens_a_thing_from_a_card() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        const set_card* card = opened_card(window);
        QVERIFY(card != nullptr);
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        QWidget* sets = tabs->currentWidget();
        const auto& page = *child<reference_page>(window, "reference_page");
        std::map<int, int> tried;
        QList<QPointer<QWidget>> shown;
        for (QWidget* widget : card->findChildren<QWidget*>()) {
            if (widget->isVisible() && gear_shown_by(widget)) {
                shown << widget;
            }
        }
        for (const QPointer<QWidget>& widget : shown) {
            QVERIFY(widget != nullptr);
            const shown_thing thing = *gear_shown_by(widget);
            const int kind = std::holds_alternative<int>(thing) ? -1 : static_cast<int>(std::get<user_data::gear_ref>(thing).get_kind());
            if (tried[kind]++ >= 8) {
                continue;
            }
            // on the text or the picture inside, as a hand does
            const QPoint middle = widget->rect().center();
            QWidget* inner = widget->childAt(middle);
            QWidget* under = inner != nullptr ? inner : widget.data();
            QTest::mouseClick(under, Qt::LeftButton, Qt::ShiftModifier, under->mapFrom(widget.data(), middle));
            settle();
            QCOMPARE(tabs->currentWidget(), &page);
            QCOMPARE(reference_choice(page), thing_name(thing));
            tabs->setCurrentWidget(sets);
            QVERIFY(card->is_open());
            QVERIFY(card->findChild<QSpinBox*>("have_box") == nullptr);
        }
        // pieces, a weapon, decorations and materials
        QCOMPARE(tried.size(), std::size_t{4});
    }

    void shift_click_opens_a_thing_from_owned() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        {
            user_data::owned_records store = user_data::owned_records::open(files.get_user_data());
            store.set_material("Firestone", 3);
            store.set_decoration("Fierce Jewel", 2, 0);
            store.set_armor(1, "Fatalis Head Z", 0);
            store.set_weapon(false, "Ancient Blade", std::optional<std::optional<data_structures::bowgun_state>>(std::in_place));
        }
        main_window window(files, settings);
        window.resize(1500, 1000);
        window.show();
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        auto* owned = child<owned_page>(window, "owned_page");
        const auto& page = *child<reference_page>(window, "reference_page");
        const QStringList names = {"Firestone", "Fierce Jewel", "Fatalis Head Z", "Ancient Blade"};
        for (int kind = 0; kind < names.size(); kind++) {
            for (const bool twice : {false, true}) {
                tabs->setCurrentWidget(owned);
                child<QTabWidget>(*owned, "owned_kinds")->setCurrentIndex(kind);
                QCoreApplication::processEvents();
                QListView* view = owned_view(*owned, kind);
                const QPoint at = view->visualRect(owned_row(*owned, kind, names[kind])).center();
                int asked = 0;
                const auto heard = connect(window.findChild<reference_opener*>(), &reference_opener::requested, &window, [&asked] { asked++; });
                QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::ShiftModifier, at);
                QCoreApplication::processEvents();
                QCOMPARE(reference_choice(page), names[kind]);
                if (twice) {
                    // the second click comes to what stands there now
                    QWidget* there = window.childAt(view->viewport()->mapTo(&window, at));
                    QTest::mouseDClick(there, Qt::LeftButton, Qt::ShiftModifier, there->mapFrom(&window, view->viewport()->mapTo(&window, at)));
                    QCoreApplication::processEvents();
                }
                disconnect(heard);
                QCOMPARE(tabs->currentWidget(), &page);
                QCOMPARE(reference_choice(page), names[kind]);
                QCOMPARE(asked, 1);
                QVERIFY(view->viewport()->findChild<QSpinBox*>() == nullptr);
            }
        }
    }

    // the second click of a double one on a link of the page goes nowhere
    void shift_double_click_stays_on_the_thing() {
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* place = new QLabel("place", &window);
        // a link opens when the button is let go
        auto* page = new reference_link(reference_data(reference()->game, reference()->icons, reference_book_of_game()), {user_data::reference_kind::weapon, reference()->game->get_weapons().find("Bone Blade")->get_id()}, &window);
        layout->addWidget(place);
        layout->addWidget(page);
        show_gear(place, shown_thing(1));
        const reference_opener opener(&window, page, [](const shown_thing&) { return true; });
        int asked = 0;
        int clicked = 0;
        connect(&opener, &reference_opener::requested, &window, [&asked] { asked++; });
        connect(page, &reference_link::clicked, &window, [&clicked] { clicked++; });
        window.show();
        QTest::mouseClick(place, Qt::LeftButton, Qt::ShiftModifier);
        QCoreApplication::processEvents();
        QTest::mouseEvent(QTest::MouseDClick, page, Qt::LeftButton, Qt::ShiftModifier, page->rect().center());
        QTest::mouseEvent(QTest::MouseRelease, page, Qt::LeftButton, Qt::ShiftModifier, page->rect().center());
        QCoreApplication::processEvents();
        QCOMPARE(asked, 1);
        QCOMPARE(clicked, 0);
        // the next click is one of its own
        QTest::mouseClick(page, Qt::LeftButton, Qt::ShiftModifier);
        QCOMPARE(clicked, 1);
        // let go beside it, as with a button
        QTest::mousePress(place, Qt::LeftButton, Qt::ShiftModifier);
        QTest::mouseRelease(place, Qt::LeftButton, Qt::ShiftModifier, QPoint(-20, -20));
        QCoreApplication::processEvents();
        QCOMPARE(asked, 1);
    }

    void plain_click_works_as_before() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        const set_card* card = opened_card(window);
        QVERIFY(card != nullptr);
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        const QWidget* sets = tabs->currentWidget();
        QWidget* piece = nullptr;
        for (QWidget* widget : card->findChildren<QWidget*>()) {
            if (piece == nullptr && widget->isVisible() && gear_shown_by(widget)) {
                piece = widget;
            }
        }
        QTest::mouseClick(piece, Qt::LeftButton);
        settle();
        QCOMPARE(tabs->currentWidget(), sets);
        // Shift where nothing is shown
        QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::ShiftModifier, tabs->tabBar()->tabRect(tabs->indexOf(child<owned_page>(window, "owned_page"))).center());
        QCOMPARE(tabs->currentWidget(), static_cast<QWidget*>(child<owned_page>(window, "owned_page")));
    }

    void right_click_offers_reference() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        user_data::owned_records::open(files.get_user_data()).set_material("Firestone", 3);
        main_window window(files, settings);
        window.resize(1500, 1000);
        window.show();
        auto* tabs = child<QTabWidget>(window, "right_tabs");
        auto* owned = child<owned_page>(window, "owned_page");
        auto& page = *child<reference_page>(window, "reference_page");
        const auto right_click = [&](QWidget* widget, const QPoint& at) {
            QContextMenuEvent event(QContextMenuEvent::Mouse, at, widget->mapToGlobal(at));
            QApplication::sendEvent(widget, &event);
            return qobject_cast<QMenu*>(QApplication::activePopupWidget());
        };
        tabs->setCurrentWidget(owned);
        QCoreApplication::processEvents();
        QListView* view = owned_view(*owned, 0);
        const QPoint row = view->visualRect(owned_row(*owned, 0, "Firestone")).center();
        QMenu* menu = right_click(view->viewport(), row);
        QVERIFY(menu != nullptr);
        QCOMPARE(menu->actions().size(), qsizetype{1});
        QCOMPARE(menu->actions().front()->text(), QString("Show in Reference"));
        // left alone it opens nothing
        menu->close();
        QCoreApplication::processEvents();
        QCOMPARE(tabs->currentWidget(), static_cast<QWidget*>(owned));
        menu = right_click(view->viewport(), row);
        QTest::mouseClick(menu, Qt::LeftButton, {}, menu->actionGeometry(menu->actions().front()).center());
        QCoreApplication::processEvents();
        QCOMPARE(tabs->currentWidget(), static_cast<QWidget*>(&page));
        QCOMPARE(reference_choice(page), QString("Firestone"));
        // nothing on the page itself, on an empty place and in a text field of its own menu
        auto* list = child<QTreeView>(page, "reference_list");
        QVERIFY(right_click(list->viewport(), list->visualRect(list->currentIndex()).center()) == nullptr);
        tabs->setCurrentWidget(owned);
        QCoreApplication::processEvents();
        QVERIFY(right_click(view->viewport(), QPoint(row.x(), view->viewport()->height() - 3)) == nullptr);
        QWidget host(&window);
        show_gear(&host, shown_thing(*reference()->game->find_item("Firestone")));
        auto* field = new QLineEdit(&host);
        menu = right_click(field, QPoint(2, 2));
        QVERIFY(menu == nullptr || menu->actions().size() > 1);
        if (menu != nullptr) {
            menu->close();
        }
    }

    // the card is drawn again while the button is down
    void shift_click_on_a_card_that_goes_away() {
        QWidget window;
        auto* place = new QLabel("place", &window);
        place->resize(80, 20);
        show_gear(place, shown_thing(1));
        QWidget page(&window);
        page.move(0, 60);
        const reference_opener opener(&window, &page, [](const shown_thing& thing) { return thing != shown_thing(2); });
        int asked = 0;
        connect(&opener, &reference_opener::requested, &window, [&asked] { asked++; });
        window.resize(200, 200);
        window.show();
        QTest::mousePress(place, Qt::LeftButton, Qt::ShiftModifier);
        delete place;
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::ShiftModifier, QPoint(10, 10));
        QCoreApplication::processEvents();
        QCOMPARE(asked, 0);
        // released where another one stands now
        auto* other = new QLabel("other", &window);
        show_gear(other, shown_thing(3));
        other->show();
        QTest::mouseRelease(other, Qt::LeftButton, Qt::ShiftModifier);
        QCoreApplication::processEvents();
        QCOMPARE(asked, 0);
        // gone right after the click
        QTest::mouseClick(other, Qt::LeftButton, Qt::ShiftModifier);
        delete other;
        QCoreApplication::processEvents();
        QCOMPARE(asked, 1);
        // what Reference does not know keeps its click
        auto* unknown = new QPushButton("unknown", &window);
        int clicked = 0;
        connect(unknown, &QPushButton::clicked, &window, [&clicked] { clicked++; });
        show_gear(unknown, shown_thing(2));
        unknown->show();
        QTest::mouseClick(unknown, Qt::LeftButton, Qt::ShiftModifier);
        QCoreApplication::processEvents();
        QCOMPARE(asked, 1);
        QCOMPARE(clicked, 1);
    }

    void shift_click_leaves_dialogs_alone() {
        QWidget window;
        QWidget page(&window);
        const reference_opener opener(&window, &page, [](const shown_thing&) { return true; });
        int asked = 0;
        connect(&opener, &reference_opener::requested, &window, [&asked] { asked++; });
        window.show();
        QDialog dialog(&window);
        auto* list = new QListWidget(&dialog);
        for (const int id : {1, 2}) {
            auto* item = new QListWidgetItem(QString::number(id), list);
            item->setData(GEAR_ROLE, QVariant::fromValue(shown_thing(id)));
        }
        dialog.show();
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::ShiftModifier, list->visualItemRect(list->item(1)).center());
        QCoreApplication::processEvents();
        QCOMPARE(list->currentRow(), 1);
        QCOMPARE(asked, 0);
    }

    void main_window_has_reference_last() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        const auto* tabs = child<QTabWidget>(window, "right_tabs");
        const int place = tabs->indexOf(child<reference_page>(window, "reference_page"));
        QCOMPARE(tabs->tabText(place), QString("Reference"));
        QCOMPARE(tabs->indexOf(child<QWidget>(window, "saved_page")), place - 1);
        QCOMPARE(place, tabs->count() - 1);
        QVERIFY(tabs->widget(place)->isEnabledTo(&window));
    }

    void unchecked_item_stays_until_refilter() {
        QTemporaryDir directory;
        const auto helmet = std::ranges::find_if(reference()->game->get_data().get_armor_pieces(), [](const data_structures::armor_piece_record& record) {
            return record.get_piece()->get_type() == data_structures::armor_piece_type::HELMET;
        });
        const QString name = QString::fromStdString(helmet->get_piece()->get_name());
        user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).set_armor(1, name.toStdString(), 3);
        owned_page page;
        open_owned_page(page, directory);
        auto* kinds = child<QTabWidget>(page, "owned_kinds");
        QCOMPARE(kinds->tabText(2), QString("Armor (1)"));
        QCOMPARE(owned_names(page, 2), QStringList{name});
        QAbstractItemModel* model = owned_view(page, 2)->model();
        QVERIFY(model->setData(model->index(0, 0), Qt::Unchecked, Qt::CheckStateRole));
        QCOMPARE(owned_names(page, 2), QStringList{name});
        QCOMPARE(model->index(0, 0).data(Qt::CheckStateRole).toInt(), static_cast<int>(Qt::Unchecked));
        QCOMPARE(kinds->tabText(2), QString("Armor (0)"));
        QVERIFY(user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).load_owned().get_armor().empty());
        child<QComboBox>(*kinds->widget(2), "owned_sort")->setCurrentText("Name");
        QCOMPARE(owned_names(page, 2), QStringList());
    }

    // a change through the state shows on the page, an edit on the page reaches the state and keeps its row
    void owned_page_follows_owned_state() {
        QTemporaryDir directory;
        const auto helmet = std::ranges::find_if(reference()->game->get_data().get_armor_pieces(), [](const data_structures::armor_piece_record& record) {
            return record.get_piece()->get_type() == data_structures::armor_piece_type::HELMET;
        });
        const QString name = QString::fromStdString(helmet->get_piece()->get_name());
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        QSignalSpy changed(&state, &owned_state::changed);
        auto* kinds = child<QTabWidget>(page, "owned_kinds");
        QCOMPARE(kinds->tabText(2), QString("Armor (0)"));
        state.set_armor(1, name.toStdString(), true);
        QCOMPARE(kinds->tabText(2), QString("Armor (1)"));
        QCOMPARE(owned_names(page, 2), QStringList{name});
        QAbstractItemModel* model = owned_view(page, 2)->model();
        QVERIFY(model->setData(model->index(0, 0), Qt::Unchecked, Qt::CheckStateRole));
        QCOMPARE(changed.count(), 2);
        QVERIFY(state.get().get_armor().empty());
        QCOMPARE(owned_names(page, 2), QStringList{name});
        QCOMPARE(kinds->tabText(2), QString("Armor (0)"));
    }

    // a list with nothing owned says so and offers Add…
    void owned_nothing_owned() {
        QTemporaryDir directory;
        const auto helmet = std::ranges::find_if(reference()->game->get_data().get_armor_pieces(), [](const data_structures::armor_piece_record& record) {
            return record.get_piece()->get_type() == data_structures::armor_piece_type::HELMET;
        });
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        const auto* kinds = child<QTabWidget>(page, "owned_kinds");
        QWidget* armor = kinds->widget(2);
        QCOMPARE(empty_title(*armor, "owned_empty"), QString("Nothing owned"));
        QCOMPARE(empty_line(*armor, "owned_empty"), QString("Read a save file or add a piece."));
        QVERIFY(empty_icon_shown(*armor, "owned_empty"));
        auto* action = child<QPushButton>(*child<empty_state>(*armor, "owned_empty"), "empty_action");
        QVERIFY(action->isVisibleTo(armor));
        QCOMPARE(action->text(), QString("Add…"));
        action->click();
        QPointer<QDialog> dialog = child<QDialog>(page, "owned_add_dialog");
        QCOMPARE(dialog->windowTitle(), QString("Add Armor"));
        dialog->reject();
        settle();
        QVERIFY(dialog.isNull());
        QCOMPARE(empty_line(*kinds->widget(3), "owned_empty"), QString("Read a save file or add a weapon."));
        for (const int items : {0, 1}) {
            QCOMPARE(empty_title(*kinds->widget(items), "owned_empty"), QString("Nothing owned"));
            QCOMPARE(empty_line(*kinds->widget(items), "owned_empty"), QString("Read a save file or add an item."));
            QVERIFY(child<QPushButton>(*child<empty_state>(*kinds->widget(items), "owned_empty"), "empty_action")->isVisibleTo(kinds->widget(items)));
        }
        state.set_armor(1, helmet->get_piece()->get_name(), true);
        QVERIFY(empty_title(*armor, "owned_empty").isEmpty());
    }

    // without a save Add… of armor offers what the sex of the form wears
    void owned_armor_fits_the_sex() {
        using search_logic::hunter_sex;
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        const QString female_only = "Pink Metal Boots";
        QVERIFY(armor_record(female_only.toStdString()).is_female() && !armor_record(female_only.toStdString()).is_male());
        const QString male_only = piece_only_for(hunter_sex::male);
        QVERIFY(!male_only.isEmpty());
        QVERIFY(!addable_armor(page).contains(female_only));
        QVERIFY(addable_armor(page).contains(male_only));
        QCOMPARE(addable_armor(page).size(), pieces_for(hunter_sex::male));
        page.set_form_sex(hunter_sex::female);
        QVERIFY(addable_armor(page).contains(female_only));
        QVERIFY(!addable_armor(page).contains(male_only));
        QCOMPARE(addable_armor(page).size(), pieces_for(hunter_sex::female));
        QVERIFY(pieces_for(hunter_sex::female) < static_cast<qsizetype>(reference()->game->get_data().get_armor_pieces().size()));
    }

    // a piece the hunter has stays in the list and can be taken off, whatever the sex
    void owned_piece_of_the_other_sex_stays() {
        using search_logic::hunter_sex;
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        page.set_form_sex(hunter_sex::female);
        const data_structures::armor_piece& boots = *armor_record("Pink Metal Boots").get_piece();
        QVERIFY(state.set_armor(std::to_underlying(boots.get_type()) + 1, boots.get_name(), true));
        page.set_form_sex(hunter_sex::male);
        QCOMPARE(owned_names(page, 2), QStringList{"Pink Metal Boots"});
        QAbstractItemModel* model = owned_view(page, 2)->model();
        QCOMPARE(model->index(0, 0).data(Qt::CheckStateRole).toInt(), static_cast<int>(Qt::Checked));
        QVERIFY(model->setData(model->index(0, 0), Qt::Unchecked, Qt::CheckStateRole));
        QVERIFY(state.get().get_armor().empty());
    }

    // the sex of a read save decides over the form
    void save_sex_wins_over_the_form() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.set_form_sex(search_logic::hunter_sex::female);
        QVERIFY(addable_armor(page).contains("Pink Metal Boots"));
        page.choose_save(save);
        // the second hunter of the made up save is male
        child<QComboBox>(page, "hunter")->setCurrentIndex(1);
        page.read_save();
        QVERIFY(!addable_armor(page).contains("Pink Metal Boots"));
        QVERIFY(addable_armor(page).contains(piece_only_for(search_logic::hunter_sex::male)));
    }

    // Add… of armor offers the pieces the hunter lacks in the order and with the icons of the list, materials and decorations have none
    void owned_add_offers_the_missing_pieces() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        state.set_armor(1, "Fatalis Head Z", true);
        const auto* kinds = child<QTabWidget>(page, "owned_kinds");
        for (int kind = 0; kind < 4; kind++) {
            QCOMPARE(child<QPushButton>(*kinds->widget(kind), "owned_add")->text(), QString("Add…"));
        }
        QDialog* dialog = open_add_dialog(page, 2);
        QVERIFY(dialog->isVisible());
        QCOMPARE(dialog->windowTitle(), QString("Add Armor"));
        QCOMPARE(child<QLineEdit>(*dialog, "filter")->placeholderText(), QString("Find a piece"));
        const auto* names = child<QListWidget>(*dialog, "names");
        const auto wearable = std::ranges::count_if(reference()->game->get_data().get_armor_pieces(), [](const data_structures::armor_piece_record& record) {
            return search_logic::fits_sex(record, search_logic::hunter_sex::male);
        });
        QCOMPARE(names->count(), static_cast<int>(wearable) - 1);
        // in the order the list has them
        own_all(page, 2);
        QStringList missing = owned_names(page, 2);
        missing.removeOne("Fatalis Head Z");
        QCOMPARE(shown_names(names), missing);
        const auto image = [](const QIcon& icon) { return icon.pixmap(QSize(16, 16), 1.0).toImage().convertToFormat(QImage::Format_ARGB32); };
        const QImage expected = image(owned_row(page, 2, "Fatalis Hide Z").data(Qt::DecorationRole).value<QIcon>());
        QVERIFY(has_drawn_pixels(expected));
        QVERIFY(image(row_named(names, "Fatalis Hide Z")->icon()) == expected);
        dialog->reject();
        settle();
        const QDialog* weapons = open_add_dialog(page, 3);
        QCOMPARE(weapons->windowTitle(), QString("Add Weapons"));
        QCOMPARE(child<QLineEdit>(*weapons, "filter")->placeholderText(), QString("Find a weapon"));
    }

    // Add writes the ticked pieces at their lowest level in one write, the list shows them and the first is current
    void owned_add_writes_the_ticked_pieces() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        // a level kept from an earlier tick of this run is not added
        own(page, 2, {"Fatalis Head Z"});
        QAbstractItemModel* model = owned_view(page, 2)->model();
        QVERIFY(model->setData(owned_row(page, 2, "Fatalis Head Z"), 3, owned_model::level_role));
        QVERIFY(model->setData(owned_row(page, 2, "Fatalis Head Z"), Qt::Unchecked, Qt::CheckStateRole));
        QSignalSpy changed(&state, &owned_state::changed);
        QPointer<QDialog> dialog = open_add_dialog(page, 2);
        auto* add = child<QPushButton>(*dialog, "add_chosen");
        QCOMPARE(add->text(), QString("Add"));
        QVERIFY(!add->isEnabled());
        tick_to_add(*dialog, {"Fatalis Feet Z", "Fatalis Head Z"});
        QVERIFY(add->isEnabled());
        add->click();
        settle();
        QVERIFY(dialog.isNull());
        QCOMPARE(changed.count(), 1);
        QCOMPARE(owned_lines(state.get()), (std::vector<std::string>{"armor 1 Fatalis Head Z 0", "armor 5 Fatalis Feet Z 0"}));
        // the box has the head before the legs
        QCOMPARE(owned_names(page, 2), (QStringList{"Fatalis Head Z", "Fatalis Feet Z"}));
        QCOMPARE(child<QTabWidget>(page, "owned_kinds")->tabText(2), QString("Armor (2)"));
        QCOMPARE(owned_view(page, 2)->currentIndex().data().toString(), QString("Fatalis Head Z"));
        // a piece ticked and unticked again is not added
        dialog = open_add_dialog(page, 2);
        tick_to_add(*dialog, {"Fatalis Hide Z"});
        row_named(child<QListWidget>(*dialog, "names"), "Fatalis Hide Z")->setCheckState(Qt::Unchecked);
        QVERIFY(!child<QPushButton>(*dialog, "add_chosen")->isEnabled());
    }

    void owned_shows_only_what_the_hunter_has() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        QVERIFY(page.findChild<QCheckBox*>("owned_only") == nullptr);
        QVERIFY(state.write([](user_data::owned_records& store) {
            store.set_material("Machalite Ore", 3);
            // only in the equipment
            store.set_decoration("Guts Jewel", 0, 1);
        }));
        QCOMPARE(owned_names(page, 0), QStringList{"Machalite Ore"});
        QCOMPARE(owned_names(page, 1), QStringList{"Guts Jewel"});
    }

    // materials and decorations get the count of their box, 1 where it was left alone, in one write
    void owned_add_writes_items_with_counts() {
        const std::array<std::array<QString, 5>, 2> kinds = {{{"Add Materials", "Find a material", "Iron Ore", "Machalite Ore", "material Iron Ore 1|material Machalite Ore 7"},
                                                             {"Add Decorations", "Find a decoration", "Fierce Jewel", "Guts Jewel", "decoration Fierce Jewel 1 0|decoration Guts Jewel 7 0"}}};
        for (int kind = 0; kind < 2; kind++) {
            const auto& [title, hint, first, second, lines] = kinds.at(kind);
            QTemporaryDir directory;
            owned_state state;
            owned_page page(&state);
            open_owned_page(page, directory);
            QSignalSpy changed(&state, &owned_state::changed);
            QPointer<QDialog> dialog = open_add_dialog(page, kind);
            QCOMPARE(dialog->windowTitle(), title);
            QCOMPARE(child<QLineEdit>(*dialog, "filter")->placeholderText(), hint);
            auto* names = child<QListWidget>(*dialog, "names");
            QCOMPARE(names->findChildren<QSpinBox*>().size(), 0);
            tick_to_add(*dialog, {first, second});
            const auto count_of = [&](const QString& name) { return names->itemWidget(row_named(names, name))->findChild<QSpinBox*>(); };
            QCOMPARE(names->findChildren<QSpinBox*>().size(), 2);
            QCOMPARE(count_of(first)->value(), 1);
            QCOMPARE(count_of(first)->minimum(), 1);
            QCOMPARE(count_of(first)->maximum(), HIGHEST_COUNT);
            // the box is typed into, Enter adds
            count_of(second)->selectAll();
            QTest::keyClicks(count_of(second), "7");
            QTest::keyClick(count_of(second), Qt::Key_Return);
            settle();
            QVERIFY(dialog.isNull());
            QCOMPARE(changed.count(), 1);
            std::vector<std::string> stored = owned_lines(state.get());
            std::ranges::sort(stored);
            const QStringList want = lines.split('|');
            QCOMPARE(QString::fromStdString(stored.at(0)), want.at(0));
            QCOMPARE(QString::fromStdString(stored.at(1)), want.at(1));
            QCOMPARE(stored.size(), std::size_t(2));
            dialog = open_add_dialog(page, kind);
            names = child<QListWidget>(*dialog, "names");
            QVERIFY(row_named(names, first) == nullptr);
            QVERIFY(row_named(names, second) == nullptr);
        }
    }

    // a click beside the count takes the mark off, a click on the count does not, and a new mark starts at 1
    void owned_add_click_beside_the_count_unticks() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        QDialog* dialog = open_add_dialog(page, 0);
        QVERIFY(QTest::qWaitForWindowExposed(dialog));
        auto* names = child<QListWidget>(*dialog, "names");
        QListWidgetItem* row = names->item(2);
        const auto click_name = [&] { QTest::mouseClick(names->viewport(), Qt::LeftButton, Qt::NoModifier, names->visualItemRect(row).topLeft() + QPoint(60, 6)); };
        click_name();
        QCOMPARE(row->checkState(), Qt::Checked);
        QPointer<QSpinBox> box = names->itemWidget(row)->findChild<QSpinBox*>();
        QVERIFY(names->visualItemRect(row).contains(QRect(box->mapTo(names->viewport(), QPoint()), box->size())));
        box->setValue(5);
        QTest::mouseClick(box, Qt::LeftButton, Qt::NoModifier, QPoint(5, box->height() / 2));
        QCOMPARE(row->checkState(), Qt::Checked);
        // the name through the widget that lies over the row
        QWidget* over = names->viewport()->childAt(names->visualItemRect(row).topLeft() + QPoint(60, 6));
        QTest::mouseClick(over != nullptr ? over : names->viewport(), Qt::LeftButton, Qt::NoModifier,
                          (over != nullptr ? over : names->viewport())->mapFrom(names->viewport(), names->visualItemRect(row).topLeft() + QPoint(60, 6)));
        QCOMPARE(row->checkState(), Qt::Unchecked);
        settle();
        QVERIFY(box.isNull());
        click_name();
        QCOMPARE(names->itemWidget(row)->findChild<QSpinBox*>()->value(), 1);
    }

    // a wrong 0 is no loss while the list is open, the next time it is shown the row is gone
    void owned_zero_stays_until_the_list_is_shown_again() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        own(page, 0, {"Iron Ore", "Machalite Ore"});
        QListView* view = owned_view(page, 0);
        view->setCurrentIndex(owned_row(page, 0, "Machalite Ore"));
        auto* kinds = child<QTabWidget>(page, "owned_kinds");
        // nothing lost, the current row stays
        kinds->setCurrentIndex(1);
        kinds->setCurrentIndex(0);
        QCOMPARE(view->currentIndex().data().toString(), QString("Machalite Ore"));
        for (const QString name : {"Iron Ore", "Machalite Ore"}) {
            QVERIFY(view->model()->setData(owned_row(page, 0, name), 0, owned_model::count_role));
        }
        QCOMPARE(owned_names(page, 0).size(), 2);
        QCOMPARE(kinds->tabText(0), QString("Materials (0)"));
        kinds->setCurrentIndex(1);
        kinds->setCurrentIndex(0);
        QCOMPARE(owned_names(page, 0), QStringList());
        QCOMPARE(empty_title(*kinds->widget(0), "owned_empty"), QString("Nothing owned"));
    }

    // Cancel and Escape write nothing
    void owned_add_cancel_keeps_the_list() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        QSignalSpy changed(&state, &owned_state::changed);
        QPointer<QDialog> dialog = open_add_dialog(page, 2);
        tick_to_add(*dialog, {"Fatalis Head Z"});
        child<QDialogButtonBox>(*dialog, "add_buttons")->button(QDialogButtonBox::Cancel)->click();
        settle();
        QVERIFY(dialog.isNull());
        dialog = open_add_dialog(page, 2);
        tick_to_add(*dialog, {"Fatalis Head Z"});
        QTest::keyClick(dialog, Qt::Key_Escape);
        settle();
        QVERIFY(dialog.isNull());
        QCOMPARE(changed.count(), 0);
        QVERIFY(state.get().get_armor().empty());
    }

    // a weapon is added as it comes from the smithy, a bowgun at its first stage without mods
    void owned_add_writes_weapons() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        const std::vector<data_structures::weapon>& all = reference()->game->get_weapons().get_weapons();
        const auto melee = std::ranges::find_if(all, [](const data_structures::weapon& weapon) { return !weapon.is_ranged(); });
        const auto bowgun = std::ranges::find_if(all, [](const data_structures::weapon& weapon) { return data_structures::is_bowgun(weapon.get_class()); });
        // a stage kept from an earlier tick of this run is not added
        QAbstractItemModel* model = owned_view(page, 3)->model();
        const QString bowgun_name = QString::fromStdString(bowgun->get_name());
        own(page, 3, {bowgun_name});
        QVERIFY(model->setData(owned_row(page, 3, bowgun_name), 2, owned_model::stage_role));
        QVERIFY(model->setData(owned_row(page, 3, bowgun_name), Qt::Unchecked, Qt::CheckStateRole));
        QDialog* dialog = open_add_dialog(page, 3);
        tick_to_add(*dialog, {QString::fromStdString(melee->get_name()), QString::fromStdString(bowgun->get_name())});
        child<QPushButton>(*dialog, "add_chosen")->click();
        settle();
        QCOMPARE(owned_lines(state.get()), (std::vector<std::string>{"weapon 0 " + melee->get_name(), "weapon 1 " + bowgun->get_name() + " stage 0"}));
    }

    // an error of a write has no close button, the next write that works ends it
    void owned_error_clears_after_a_write() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        const QString user_file = directory.filePath("user-data.sqlite3");
        own(page, 0, {"Iron Ore"});
        QAbstractItemModel* model = owned_view(page, 0)->model();
        const QModelIndex row = model->index(0, 0);
        QVERIFY(QFile::setPermissions(user_file, QFileDevice::ReadOwner));
        (void) model->setData(row, 3, owned_model::count_role);
        const QString failed = notice_sentence(page, "owned_notice");
        QFile::setPermissions(user_file, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QVERIFY2(!failed.isEmpty(), "the write did not fail");
        QVERIFY(model->setData(model->index(0, 0), 4, owned_model::count_role));
        QCOMPARE(notice_sentence(page, "owned_notice"), QString());
    }

    // without game data the lists are empty, not a statement that nothing is owned
    void owned_without_game_says_nothing() {
        QTemporaryDir directory;
        owned_state state;
        owned_page page(&state);
        open_owned_page(page, directory);
        page.set_game(nullptr, game_icons::none());
        QVERIFY(empty_title(*child<QTabWidget>(page, "owned_kinds")->widget(2), "owned_empty").isEmpty());
    }

    void owned_columns_follow_width() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        own_all(page, 0);
        const auto columns = [&](const int width) {
            page.resize(width, 600);
            QApplication::processEvents();
            QListView* view = owned_view(page, 0);
            view->doItemsLayout();
            std::map<int, std::vector<std::pair<int, int>>> by_x;
            for (int row = 0; row < view->model()->rowCount(); row++) {
                const QRect place = view->visualRect(view->model()->index(row, 0));
                by_x[place.x()].emplace_back(place.y(), row);
            }
            return by_x;
        };
        const auto narrow = columns(400);
        const auto wide = columns(1200);
        QVERIFY(narrow.size() != wide.size());
        QVERIFY(wide.size() > 1);
        // down the first column, then on at the top of the second
        const std::vector<std::pair<int, int>>& first = wide.begin()->second;
        const std::vector<std::pair<int, int>>& second = std::next(wide.begin())->second;
        QCOMPARE(std::ranges::max(first).second + 1, std::ranges::min(second).second);
        QVERIFY(std::ranges::is_sorted(first));
    }

    void owned_tab_reads_save_in_window() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        auto* owned = child<owned_page>(window, "owned_page");
        QVERIFY(owned->isEnabled());
        owned->choose_save(save);
        child<QComboBox>(*owned, "hunter")->setCurrentIndex(0);
        owned->read_save();
        QCOMPARE(notice_sentence(*owned, "owned_notice"), QString("Read successful"));
        QCOMPARE(user_data::owned_records::open(files.get_user_data()).load_owned().get_materials().size(), sample_owned(0).get_materials().size());
        QCOMPARE(child<QTabWidget>(*owned, "owned_kinds")->tabText(0), QString("Materials (%1)").arg(sample_owned(0).get_materials().size()));
    }

    // a click on the money opens a box up to the most the game holds, Enter writes it, Escape not; a reading overwrites it and its Undo brings it back
    void money_label_edits_the_money() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 700);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        auto* label = child<QLabel>(page, "owned_money");
        QCOMPARE(label->text(), QString("—"));
        QTest::mouseClick(label, Qt::LeftButton);
        auto* box = child<QSpinBox>(page, "money_box");
        QCOMPARE(box->minimum(), 0);
        QCOMPARE(box->maximum(), 9999999);
        QCOMPARE(box->value(), 0);
        QVERIFY(box->geometry().width() <= label->width());
        QTest::keyClicks(box, "5000");
        QTest::keyClick(box, Qt::Key_Return);
        settle();
        QCOMPARE(user_data::owned_records::open(file).load_owned().get_money(), std::optional<int>(5000));
        QCOMPARE(label->text(), money(5000));
        QTest::mouseClick(label, Qt::LeftButton);
        box = child<QSpinBox>(page, "money_box");
        QTest::keyClicks(box, "77");
        QTest::keyClick(box, Qt::Key_Escape);
        settle();
        QVERIFY(page.findChild<QSpinBox*>("money_box") == nullptr);
        QCOMPARE(user_data::owned_records::open(file).load_owned().get_money(), std::optional<int>(5000));
        page.choose_save(save);
        child<QComboBox>(page, "hunter")->setCurrentIndex(1);
        page.read_save();
        QCOMPARE(label->text(), money(242842));
        child<QPushButton>(*child<notice_bar>(page, "owned_notice"), "notice_action")->click();
        QCOMPARE(label->text(), money(5000));
        QCOMPARE(user_data::owned_records::open(file).load_owned().get_money(), std::optional<int>(5000));
    }

    // unknown money stays unknown when the box only loses the focus, Enter writes the 0 it shows
    void left_money_box_keeps_unknown_money() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        owned_page page;
        open_owned_page(page, directory);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        auto* label = child<QLabel>(page, "owned_money");
        auto* path = child<QLineEdit>(page, "save_path");
        QTest::mouseClick(label, Qt::LeftButton);
        path->setFocus();
        settle();
        QVERIFY(page.findChild<QSpinBox*>("money_box") == nullptr);
        QCOMPARE(label->text(), QString("—"));
        QCOMPARE(user_data::owned_records::open(file).load_owned().get_money(), std::optional<int>());
        // what was clicked keeps the focus
        QVERIFY(path->hasFocus());
        QTest::mouseClick(label, Qt::LeftButton);
        QTest::keyClicks(child<QSpinBox>(page, "money_box"), "50");
        path->setFocus();
        settle();
        QCOMPARE(user_data::owned_records::open(file).load_owned().get_money(), std::optional<int>(50));
        child<QPushButton>(page, "owned_reset")->click();
        QCOMPARE(label->text(), QString("—"));
        QTest::mouseClick(label, Qt::LeftButton);
        QTest::keyClick(child<QSpinBox>(page, "money_box"), Qt::Key_Return);
        settle();
        QCOMPARE(user_data::owned_records::open(file).load_owned().get_money(), std::optional<int>(0));
    }

    // typed money keeps the sex and the save of the last reading
    void typed_money_keeps_the_save() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        owned_page page;
        open_owned_page(page, directory);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.choose_save(save);
        child<QComboBox>(page, "hunter")->setCurrentIndex(1);
        page.read_save();
        auto* label = child<QLabel>(page, "owned_money");
        QTest::mouseClick(label, Qt::LeftButton);
        auto* box = child<QSpinBox>(page, "money_box");
        QCOMPARE(box->value(), 242842);
        QTest::keyClicks(box, "100");
        QTest::keyClick(box, Qt::Key_Return);
        settle();
        const user_data::owned_records store = user_data::owned_records::open(file);
        QCOMPARE(store.load_owned().get_money(), std::optional<int>(100));
        QCOMPARE(store.load_owned().get_sex(), std::optional(search_logic::hunter_sex::male));
        QCOMPARE(store.load_save_source()->get_hunter_name(), std::string("Hunter"));
        QCOMPARE(child<QLabel>(page, "owned_sex")->text(), QString("Male"));
    }

    // 0 is money the hunter has, not unknown money
    void zero_money_is_known() {
        QTemporaryDir directory;
        user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).set_money(0);
        owned_page page;
        open_owned_page(page, directory);
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), money(0));
    }

    // the sex shows while a save told it
    void owned_sex_shows_the_save() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        auto* sex = child<QLabel>(page, "owned_sex");
        QVERIFY(sex->isHidden());
        page.choose_save(save);
        child<QComboBox>(page, "hunter")->setCurrentIndex(0);
        page.read_save();
        QVERIFY(!sex->isHidden());
        QCOMPARE(sex->text(), QString("Female"));
        child<QPushButton>(page, "owned_reset")->click();
        QVERIFY(sex->isHidden());
        QCOMPARE(child<QLabel>(page, "owned_money")->text(), QString("—"));
    }

    // a read save sets the sex of the form and locks it, Reset unlocks it and its Undo locks it again
    void form_sex_follows_the_save() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        auto* form = child<search_form>(window, "search_form");
        auto* male = child<QRadioButton>(*form, "male_button");
        auto* female = child<QRadioButton>(*form, "female_button");
        auto* source = child<QLabel>(*form, "sex_source");
        QVERIFY(male->isChecked() && male->isEnabled() && female->isEnabled());
        QVERIFY(source->isHidden());
        auto* owned = child<owned_page>(window, "owned_page");
        owned->choose_save(save);
        // the first hunter of the made up save is female
        child<QComboBox>(*owned, "hunter")->setCurrentIndex(0);
        owned->read_save();
        QVERIFY(female->isChecked());
        QVERIFY(!male->isEnabled() && !female->isEnabled());
        QVERIFY(!source->isHidden());
        QCOMPARE(source->text(), QString("Locked to savefile"));
        QVERIFY(!form->conditions().is_male());
        child<QPushButton>(*owned, "owned_reset")->click();
        QVERIFY(male->isEnabled() && female->isEnabled() && source->isHidden());
        QVERIFY(female->isChecked());
        child<QPushButton>(*child<notice_bar>(*owned, "owned_notice"), "notice_action")->click();
        QVERIFY(!male->isEnabled() && !female->isEnabled() && !source->isHidden());
    }

    // without a read save nothing is known about the progress, so the box is off; Reset and Undo follow
    void reach_needs_a_save() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        // a list read before the progress was kept
        user_data::owned_records::open(files.get_user_data())
            .replace_owned(user_data::save_source(save.toStdString(), 1, "Old", "2026-11-01T10:00:00Z"),
                           user_data::owned_list({}, {}, {}, {}, 1000, search_logic::hunter_sex::male));
        main_window window(files, settings);
        auto* form = child<search_form>(window, "search_form");
        auto* box = child<QCheckBox>(*form, "only_reachable");
        QCOMPARE(box->text(), QString("Only obtainable gear"));
        QVERIFY(!box->isEnabled() && !box->isChecked());
        QCOMPARE(box->toolTip(), QString("Read the save in Owned"));
        auto* owned = child<owned_page>(window, "owned_page");
        owned->choose_save(save);
        child<QComboBox>(*owned, "hunter")->setCurrentIndex(1);
        owned->read_save();
        QVERIFY(box->isEnabled() && !box->isChecked() && box->toolTip().isEmpty());
        QVERIFY(!form->conditions().is_only_reachable());
        box->click();
        QVERIFY(form->conditions().is_only_reachable());
        child<QPushButton>(*owned, "owned_reset")->click();
        QVERIFY(!box->isEnabled() && !box->isChecked() && !form->conditions().is_only_reachable());
        child<QPushButton>(*child<notice_bar>(*owned, "owned_notice"), "notice_action")->click();
        QVERIFY(box->isEnabled() && box->isChecked() && form->conditions().is_only_reachable());
        // a search filled in between has its own choice
        child<QPushButton>(*owned, "owned_reset")->click();
        (void) form->set_conditions(attack_search());
        child<QPushButton>(*child<notice_bar>(*owned, "owned_notice"), "notice_action")->click();
        QVERIFY(box->isEnabled() && !box->isChecked());
    }

    void reach_is_kept_over_a_restart() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        write_new_hunter(files);
        {
            main_window window(files, settings);
            child<QCheckBox>(window, "only_reachable")->click();
        }
        main_window window(files, settings);
        QVERIFY(child<QCheckBox>(window, "only_reachable")->isChecked());
    }

    void reach_limits_both_searches() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        write_new_hunter(files);
        main_window window(files, settings);
        auto* form = child<search_form>(window, "search_form");
        const user_data::search_conditions all({"Attack Up (Small)"}, true, true, 0, "", data_structures::exclusions({"Leather Helm"}, {}, {}, 1, 10), 1000, 100);
        const auto extra_names = [&](const user_data::search_conditions& conditions) {
            window.start_extra(conditions);
            wait_for_extra(window);
            const auto* list = child<QTreeWidget>(window, "extra_list");
            QSet<QString> names;
            for (int row = 0; row < list->topLevelItemCount(); row++) {
                names.insert(list->topLevelItem(row)->text(0));
            }
            return names;
        };
        const QSet<QString> every = extra_names(all);
        const QSet<QString> reachable = extra_names(all.with_only_reachable(true));
        QVERIFY(!reachable.isEmpty() && reachable.size() < every.size() && every.contains(reachable));

        window.start_search(all.with_only_reachable(true));
        QTRY_VERIFY_WITH_TIMEOUT(form->isEnabled(), 300000);
        child<QPushButton>(window, "save_button")->click();
        const user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
        QCOMPARE(store.list().size(), std::size_t{1});
        const std::optional<user_data::saved_search> found = store.load(store.list().front().get_id());
        QVERIFY(found.has_value() && !found->get_sets().empty());
        const user_data::out_of_reach out =
            user_data::find_out_of_reach(*reference()->game, user_data::owned_records::open(files.get_user_data()).load_owned(), search_logic::hunter_sex::male);
        for (const user_data::saved_set& set : found->get_sets()) {
            for (const std::string& piece : set.get_pieces()) {
                QVERIFY2(!std::ranges::contains(out.get_pieces(), piece), piece.c_str());
            }
            for (const auto* decorations : {&set.get_equipped_decorations(), &set.get_plate_decorations()}) {
                for (const auto& [name, count] : *decorations) {
                    QVERIFY2(!std::ranges::contains(out.get_decorations(), name), name.c_str());
                }
            }
        }
        // what the player left out stays as it was, in the form and in the saved search
        QVERIFY(found->get_conditions() == all.with_only_reachable(true));
        QCOMPARE(form->conditions().get_excluded().get_piece_names(), std::vector<std::string>({"Leather Helm"}));
        QVERIFY(form->conditions().get_excluded().get_decoration_names().empty());
    }

    // the same conditions mean another search once the hunter can get more
    void changed_owned_forgets_old_extra_skills() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        write_new_hunter(files);
        main_window window(files, settings);
        const user_data::search_conditions wanted =
            user_data::search_conditions({"Attack Up (Small)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100).with_only_reachable(true);
        const auto* list = child<QTreeWidget>(window, "extra_list");
        const auto search = [&] {
            window.start_search(wanted);
            QTRY_VERIFY_WITH_TIMEOUT(child<search_form>(window, "search_form")->isEnabled(), 300000);
        };
        window.start_extra(wanted);
        wait_for_extra(window);
        const int rows = list->topLevelItemCount();
        QVERIFY(rows > 0);
        search();
        QCOMPARE(list->topLevelItemCount(), rows);
        QVERIFY(window.findChild<owned_state*>()->set_material("Velociprey Scle+", 1));
        search();
        QCOMPARE(list->topLevelItemCount(), 0);
    }

    void opened_search_without_a_save_says_so() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-12-25T10:00:00Z", "Reach", attack_search().with_only_reachable(true), {});
        main_window window(files, settings);
        window.show();
        click_open(window, 0);
        QCOMPARE(notice_sentence(window, "run_notice"), QString("Read the save in Owned to use Only obtainable gear."));
        const auto* form = child<search_form>(window, "search_form");
        QCOMPARE(form->conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Large)"}));
        QVERIFY(!form->conditions().is_only_reachable());
        // the next start shows the form as the player last saw it
        const auto current = user_data::current_search::open(files.get_user_data()).load_current();
        QVERIFY(current.has_value() && !current->is_only_reachable());
    }

    // a label that shows this thing in a window of its own, with the tips of the reference game data
    static std::unique_ptr<QWidget> tip_window_over(const shown_thing& thing, const owned_state* owned) {
        auto window = std::make_unique<QWidget>();
        auto* label = new QLabel("Here", window.get());
        label->setObjectName("here");
        show_gear(label, thing);
        auto* tips = new window_tips(window.get());
        tips->set_game(reference()->game, reference()->icons);
        tips->set_owned(owned);
        window->show();
        return window;
    }

    static QStringList tip_of(const shown_thing& thing, const owned_state* owned = nullptr) {
        const std::unique_ptr<QWidget> window = tip_window_over(thing, owned);
        return tip_over(*child<QLabel>(*window, "here"));
    }

    void tip_tells_the_values_and_recipes_of_armor() {
        const shown_thing boots = piece_ref("Chrome Metal Boots");
        const QStringList values = {"Chrome Metal Boots", "A smooth and brilliantly polished alloy. Shines like a star in a dark sky.", "Defence | 24", "Fully upgraded | 48", "After Absolute Zero | 58",
                                    "Fire | 2", "Water | −2", "Thunder | 0", "Ice | 0", "Dragon | 0", "Slots | –", "Rarity | 3", "Torso Inc | ", "Forge with a ticket"};
        QCOMPARE(tip_of(boots), values + QStringList({"key Hard Ticket ×1", "key Dragonite Ore ×1"}));
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        user_data::owned_records::open(file).replace_owned(
            user_data::save_source("/saves/MHP2NDG.BIN", 0, "New", "2026-12-25T10:00:00Z"),
            user_data::owned_list({}, {}, {}, {}, 1000, search_logic::hunter_sex::male, user_data::hunter_progress({"Dragonite Ore"}, 6)));
        owned_state owned;
        owned.set_file(file);
        QCOMPARE(tip_of(boots, &owned), values + QStringList({"key Hard Ticket ×1", "✓ key Dragonite Ore ×1"}));
        // a count the player typed is had too
        QVERIFY(owned.set_material("Hard Ticket", 1));
        QCOMPARE(tip_of(boots, &owned), values + QStringList({"✓ key Hard Ticket ×1", "✓ key Dragonite Ore ×1"}));
        // only the keys are marked
        const QStringList blade = tip_of(user_data::gear_ref(user_data::gear_kind::weapon, reference()->game->get_weapons().find("Buster Blade G")->get_id()), &owned);
        QVERIFY2(blade.contains("Dragonite Ore ×20"), qPrintable(blade.join('\n')));
        // two recipes, each opens on its own
        const QStringList piercing = tip_of(piece_ref("Comrade Piercing"));
        QCOMPARE(piercing.sliced(piercing.indexOf("Forge")), QStringList({"Forge", "key Commendation G ×8", "Felyne Fur Ruby ×2", "Emperor Cricket ×10", "FlynMealPassPlus ×10",
                                                                         "Forge with a ticket", "key Comrade Ticket ×8"}));
        QVERIFY(piercing.contains("ComrdGuide | +15"));
        const QStringList hood = tip_of(piece_ref("Mafumofu Hood"));
        QCOMPARE(hood.sliced(hood.indexOf("Forge")), QStringList({"Forge", "Always available", "Anteka Pelt ×1"}));
        QVERIFY(hood.contains("Heat Res | −2"));
        const QStringList hide = tip_of(piece_ref("Fatalis Hide Z"));
        QVERIFY2(hide.contains("Only | Blademaster") && hide.contains("Slots | 2"), qPrintable(hide.join('\n')));
    }

    void tip_tells_the_values_and_recipes_of_a_weapon() {
        const auto tip_of_weapon = [](const char* name) { return tip_of(user_data::gear_ref(user_data::gear_kind::weapon, reference()->game->get_weapons().find(name)->get_id())); };
        QCOMPARE(tip_of_weapon("Buster Blade G"),
                 QStringList({"Buster Blade G", "Crafted through the newest techniques, its shape is the same, but now it's G-Level.", "Attack | 1344", "Affinity | 0%",
                              "Sharpness | 90 40 110 70 60 30 0", "Slots | –", "Rarity | 9", "Forge", "After Absolute Zero", "Commendation G ×1", "Iron Ore ×40", "Dragonite Ore ×20", "Eltalite Ore ×10"}));
        const QStringList hitter = tip_of_weapon("Average Hitter");
        QCOMPARE(hitter.sliced(2, 3), QStringList({"Attack | 299", "Poison | 180", "Affinity | 0%"}));
        QVERIFY(hitter.contains("Shelling | Normal Lv2"));
        QCOMPARE(hitter.sliced(hitter.indexOf("Upgrade from Great Bone Gunlance")), QStringList({"Upgrade from Great Bone Gunlance", "Pur Rubbery Hide ×4", "Lightcrystal ×2", "Poison Sac ×5"}));
        const QStringList horn = tip_of_weapon("Bone Horn");
        QVERIFY(horn.contains("Upgrade from Cyclo-Hammer or Ivory Horn") && horn.contains("Notes | 3") && horn.contains("Defence | +5"));
        const QStringList harp = tip_of_weapon("Dragonhead Harp III");
        QVERIFY(harp.contains("Water | 300") && harp.contains("Affinity | 30%"));
        // the fourth one needs a skill
        QCOMPARE(harp.filter("Charge"), QStringList({"Charge 1 | Scatter 5", "Charge 2 | Rapid 2", "Charge 3 | Rapid 1"}));
        QVERIFY(harp.contains("Coatings | Power, Poison, Para,\nSleep, Close Range, Paint"));
        const QStringList bowgun = tip_of_weapon("Rajang Barrage");
        QVERIFY(bowgun.contains("Reload | Normal") && bowgun.contains("Recoil | Moderate") && bowgun.contains("Rapid Fire | Crag S Lv1"));
        QVERIFY(bowgun.contains("Normal S | 9 / 9 / 12") && bowgun.contains("Clust S | 1 / – / –") && bowgun.contains("Flaming S | 3"));
    }

    // ammo and coatings have the icon of their item before the name
    void tip_draws_ammo_and_coatings() {
        const auto icons_of = [](const char* name) {
            const user_data::gear_ref gear(user_data::gear_kind::weapon, reference()->game->get_weapons().find(name)->get_id());
            const gear_stats stats(*reference()->game, reference()->icons, gear, nullptr);
            QStringList out;
            for (const QLabel* icon : stats.findChildren<QLabel*>("named_item_icon")) {
                out << (icon->pixmap().isNull() ? u"nothing"_s : icon->property("item").toString());
            }
            return out;
        };
        QCOMPARE(icons_of("Dragonhead Harp III"), QStringList({"Power Coating", "Poison Coating", "ParalysisCoating", "Sleep Coating", "CloseRngCoating", "Paint Coating"}));
        const QStringList bowgun = icons_of("Rajang Barrage");
        QCOMPARE(bowgun.first(2), QStringList({"Crag S Lv1", "Normal S Lv1"}));
        QVERIFY(bowgun.contains("Flaming S") && bowgun.contains("Clust S Lv1") && !bowgun.contains("nothing"));
        QVERIFY(icons_of("Buster Blade G").isEmpty());
    }

    // every ammo and coating of the game is an item
    void every_shot_has_an_item() {
        for (const data_structures::weapon& weapon : reference()->game->get_weapons().get_weapons()) {
            const std::string& name = weapon.get_name();
            const user_data::weapon_stats& stats = reference()->game->weapon_stats_of(weapon.get_id());
            for (const user_data::coating_kind kind : stats.get_coatings().get_kinds()) {
                QVERIFY2(reference()->game->find_item(user_data::coating_item(kind)), name.c_str());
            }
            if (stats.get_bowgun()) {
                for (const user_data::loaded_ammo& ammo : stats.get_bowgun()->get_ammo()) {
                    QVERIFY2(reference()->game->find_item(reference()->game->get_moves().get_shots().ammo_of(ammo.get_ammo_id()).get_name()), name.c_str());
                }
            }
        }
    }

    void tip_tells_the_songs_of_a_horn() {
        const int id = reference()->game->get_weapons().find("Bone Horn")->get_id();
        const gear_stats stats(*reference()->game, reference()->icons, user_data::gear_ref(user_data::gear_kind::weapon, id), nullptr);
        const std::vector<shown_song> songs = songs_of(*reference()->game, id)->get_songs();
        const qsizetype first = stats.text_lines().indexOf("Notes | 3") + 1;
        QVERIFY(first > 0 && songs.size() > 1);
        for (std::size_t place = 0; place < songs.size(); place++) {
            QVERIFY2(stats.text_lines().at(first + static_cast<qsizetype>(place)).startsWith(songs.at(place).get_name() + " | #"), qPrintable(stats.text_lines().join('\n')));
        }
        QCOMPARE(stats.findChildren<notes_label*>().size(), static_cast<qsizetype>(songs.size()) + 1);
    }

    void damage_tip_draws_ammo_and_coatings() {
        const auto icons_of = [](const char* name) {
            const int id = reference()->game->get_weapons().find(name)->get_id();
            const user_data::weapon_stats& stats = reference()->game->weapon_stats_of(id);
            const user_data::target none = user_data::target::none();
            const damage_tip tip(damage_of(user_data::damage_with_skills(stats, {}, {}, none, reference()->game->get_moves()).get_plain(), none), reference()->game.get(), reference()->icons, nullptr);
            QStringList out;
            for (const QLabel* icon : tip.findChildren<QLabel*>("named_item_icon")) {
                out << icon->property("item").toString();
            }
            return out;
        };
        QCOMPARE(icons_of("Dragonhead Harp III"), QStringList({"Power Coating"}));
        const QStringList bowgun = icons_of("Rajang Barrage");
        QVERIFY2(!bowgun.isEmpty() && std::ranges::all_of(bowgun, [](const QString& item) { return item.contains(" S"); }), qPrintable(bowgun.join(", ")));
        QVERIFY(icons_of("Buster Blade G").isEmpty());
        // also the ones that are shot for their status
        using enum user_data::damage_source;
        const damage_tip statuses(shown_damage({{arrows, 100}, {coatings, 0, "Poison Coating", 14}, {coatings, 0, "Paralysis Coating", 12}, {coatings, 0, "Sleep Coating", 9}, {coatings, 5, "Close Range Coating", 20},
                                                {ammo, 0, "Para S Lv1", 8}, {ammo, 0, "Sleep S Lv2", 8}, {ammo, 0, "Poison S Lv1", 8}}, "About"),
                                  reference()->game.get(), reference()->icons, nullptr);
        QStringList drawn;
        for (const QLabel* icon : statuses.findChildren<QLabel*>("named_item_icon")) {
            drawn << (icon->pixmap().isNull() ? u"nothing"_s : icon->property("item").toString());
        }
        QCOMPARE(drawn, QStringList({"Poison Coating", "ParalysisCoating", "Sleep Coating", "CloseRngCoating", "Para S Lv1", "Sleep S Lv2", "Poison S Lv1"}));
    }

    void tip_tells_the_combinations_of_an_item() {
        QCOMPARE(tip_of(7), QStringList({"Potion", "Restores a small amount of Health.", "Combined from", "Herb + Blue Mushroom, 95%", "Combines with", "Huskberry → Recov S Lv2, 90%",
                                         "Honey → Mega Potion, 90%"}));
        const QStringList berry = tip_of(93);
        QVERIFY(berry.contains("Huskberry + Iron Ore, alchemy, makes 5, 75%"));
        QVERIFY(berry.contains("Iron Ore → Huskberry ×5, alchemy, 75%") && berry.contains("Needleberry → Normal S Lv2 ×2–4, 95%"));
        // drawn as told
        const thing_tip drawn(reference()->game, reference()->icons, 93, user_data::owned_list({}, {}, {}, {}), "", QSize(1366, 768), nullptr);
        QStringList names;
        for (const auto* label : drawn.findChildren<QLabel*>()) {
            names << label->text();
        }
        for (const user_data::item_combination& one : reference()->game->get_combinations().using_item(93)) {
            const QString other = QString::fromStdString(*reference()->game->item_name(one.other_than(93)));
            QVERIFY2(names.contains(other), qPrintable(other));
        }
        const QStringList ore = tip_of(item_id_of("Dragonite Ore"));
        QCOMPARE(ore.value(ore.indexOf("Material for") + 1), QString("79 weapons, 110 armor pieces, 2 decorations"));
        const QStringList sphere = tip_of(223);
        QCOMPARE(sphere.value(sphere.indexOf("Material for") + 1), QString("armor upgrades"));
    }

    // everything the window can name, on the smallest screen
    void every_tip_fits_the_screen() {
        const user_data::loaded_game& game = *reference()->game;
        std::vector<shown_thing> things;
        std::ranges::transform(game.get_materials(), std::back_inserter(things), [](const user_data::material_entry& one) { return shown_thing(one.get_item_id()); });
        std::ranges::transform(game.get_weapons().get_weapons(), std::back_inserter(things), [](const data_structures::weapon& one) { return shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, one.get_id())); });
        std::ranges::transform(game.get_data().get_armor_pieces(), std::back_inserter(things), [](const data_structures::armor_piece_record& one) { return shown_thing(user_data::gear_ref(user_data::gear_kind::piece, one.get_piece()->get_id())); });
        std::ranges::transform(game.get_decoration_lookup(), std::back_inserter(things), [](const auto& one) { return shown_thing(user_data::gear_ref(user_data::gear_kind::decoration, one.first)); });
        const user_data::owned_list owned({}, {}, {}, {}, 1000, search_logic::hunter_sex::male, user_data::hunter_progress({"Dragonite Ore"}, 6));
        const QSize screen(1366, 768);
        QSize largest;
        for (const shown_thing& thing : things) {
            QVERIFY(thing_tip::tells_of(game, thing));
            const thing_tip tip(reference()->game, reference()->icons, thing, owned, "In box 0, on gear 0", screen, nullptr);
            const QSize size = tip.sizeHint();
            largest = largest.expandedTo(size);
            QVERIFY2(size.width() <= screen.width() && size.height() <= screen.height(), qPrintable(QString("%1: %2 x %3").arg(tip.text_lines().front()).arg(size.width()).arg(size.height())));
        }
        qInfo("%zu tips, the largest %d x %d", things.size(), largest.width(), largest.height());
        QVERIFY(!thing_tip::tells_of(game, shown_thing(-1)));
        QVERIFY(!thing_tip::tells_of(game, shown_thing(user_data::gear_ref(user_data::gear_kind::weapon, -1))));
    }

    void tip_names_the_gear_of_a_material() {
        const user_data::loaded_game& game = *reference()->game;
        const int ticket = item_id_of("Hard Ticket");
        const QStringList lines = tip_of(ticket);
        QCOMPARE(lines.size() - lines.indexOf("Key for") - 1, static_cast<qsizetype>(game.get_smithy().key_for(ticket).size()));
        QCOMPARE(lines.front(), QString("Hard Ticket"));
        QVERIFY(lines.contains("Chrome Metal Boots"));
        QTemporaryDir directory;
        const app_files files = copied_game_data(directory);
        write_new_hunter(files);
        owned_state owned;
        owned.set_file(files.get_user_data());
        const auto known = std::ranges::find_if(game.get_materials(), [&game](const user_data::material_entry& material) {
            return !game.get_smithy().key_for(material.get_item_id()).empty();
        });
        QVERIFY(owned.set_material(known->get_name(), 1));
        QCOMPARE(tip_of(known->get_item_id(), &owned).front(), QString::fromStdString(known->get_name()) + " ✓ obtained");
    }

    void tip_shows_wherever_gear_is_named() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        window.show();
        const auto* tabs = child<QTabWidget>(window, "right_tabs");
        const auto show_page = [&](const char* page) { const_cast<QTabWidget*>(tabs)->setCurrentWidget(child<QWidget>(window, page)); };
        // Owned: materials, decorations, armor, weapons
        show_page("owned_page");
        auto* owned = child<owned_page>(window, "owned_page");
        auto* kinds = child<QTabWidget>(*owned, "owned_kinds");
        const std::array<std::pair<QString, QString>, 4> rows = {std::pair<QString, QString>("Hard Ticket", "Key for"), {"Fierce Jewel", "Forge"},
                                                                 {"Chrome Metal Boots", "Forge with a ticket"}, {"Buster Blade G", "After Absolute Zero"}};
        for (int kind = 0; kind < 4; kind++) {
            kinds->setCurrentIndex(kind);
            own(*owned, kind, {rows.at(kind).first});
            const QStringList lines = tip_over(*owned_view(*owned, kind), owned_row(*owned, kind, rows.at(kind).first));
            QVERIFY2(lines.size() > 1 && lines.at(0) == rows.at(kind).first && lines.contains(rows.at(kind).second), qPrintable(lines.join(" | ")));
            // what the row said before is the last line
            QCOMPARE(lines.back() == "In box 1, on gear 0", kind == 1);
        }
        // Leave Out: both lists of each kind
        show_page("leave_out_page");
        auto* left_kinds = child<QTabWidget>(window, "leave_out_kinds");
        const std::array<std::pair<const char*, QString>, 3> pickers = {std::pair<const char*, QString>("excluded_pieces", "Chrome Metal Boots"),
                                                                        {"excluded_decorations", "Fierce Jewel"}, {"excluded_materials", "Dragonite Ore"}};
        for (int kind = 0; kind < 3; kind++) {
            left_kinds->setCurrentIndex(kind);
            auto* picker = child<QWidget>(window, pickers.at(kind).first);
            auto* names = child<QListWidget>(*picker, "names");
            QListWidgetItem* row = row_named(names, pickers.at(kind).second);
            QVERIFY(row != nullptr);
            QCOMPARE(tip_over(*names, names->indexFromItem(row)).value(0), pickers.at(kind).second);
            window.findChild<exclusion_list*>("exclusions")->toggle(static_cast<exclusion_kind>(kind), pickers.at(kind).second.toStdString());
            auto* left_out = child<QListWidget>(*picker, "left_out");
            QListWidgetItem* gone = row_named(left_out, pickers.at(kind).second + " ✕");
            QVERIFY(gone != nullptr);
            const QStringList lines = tip_over(*left_out, left_out->indexFromItem(gone));
            QCOMPARE(lines.value(0), pickers.at(kind).second);
            QCOMPARE(lines.back(), QString("Click to put back"));
        }
        window.hide();
        QVERIFY(shown_tip() == nullptr);
        // the weapons to choose, only over the name
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Buster Blade G");
        (new window_tips(dialog.get()))->set_game(reference()->game, reference()->icons);
        auto* list = child<QTreeView>(*dialog, "weapon_list");
        const QModelIndex named = weapon_row(*dialog, "Buster Blade G", Qt::DisplayRole);
        QCOMPARE(tip_over(*list, named.siblingAtColumn(0)).value(0), QString("Buster Blade G"));
        QVERIFY(tip_over(*list, named.siblingAtColumn(1)).isEmpty());
    }

    void tip_shows_on_a_card() {
        exclusion_list exclusions;
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* tips = new window_tips(&window);
        tips->set_game(reference()->game, reference()->icons);
        set_card* card = sketch_card(*sketch_set(), &exclusions, nullptr).release();
        layout->addWidget(card);
        open_cost_table(*card);
        window.show();
        settle();
        const auto label_of = [&](const QWidget& parent, const QString& text) -> QLabel* {
            const QList<QLabel*> labels = parent.findChildren<QLabel*>();
            const auto found = std::ranges::find_if(labels, [&text](const QLabel* label) { return label->text() == text; });
            return found == labels.end() ? nullptr : *found;
        };
        const auto* body = card->findChild<set_body*>();
        QVERIFY(body != nullptr);
        QLabel* hide = label_of(*body, "Fatalis Hide Z");
        QVERIFY(hide != nullptr);
        QVERIFY(tip_over(*hide).value(0) == "Fatalis Hide Z" && tip_over(*hide).contains("key HrdFatlisCrmHorn ×2"));
        auto* table = child<cost_table>(*card, "cost_table");
        QLabel* row = label_of(*table, "Fatalis Hide Z");
        QVERIFY(row != nullptr);
        QVERIFY(tip_over(*row).contains("Forge"));
        const auto* weapon = child<QLabel>(*card, "weapon_name");
        QCOMPARE(tip_over(*const_cast<QLabel*>(weapon)).value(0), weapon->text());
        // the button in the row of a jewel still says what it does
        auto* leave_out = child<QToolButton>(*card, "leave_out_decoration");
        QCOMPARE(tip_over(*leave_out), QStringList({"Leave out"}));
        QVERIFY(tip_over(*leave_out->parentWidget()).contains("Forge"));
        // a material that is key and one that is not
        const QList<QLabel*> marks = table->findChildren<QLabel*>("key_mark");
        QVERIFY(!marks.isEmpty());
        QVERIFY(tip_over(*marks.front()).contains("Key for"));
        QVERIFY(QApplication::sendEvent(marks.front(), std::make_unique<QEvent>(QEvent::Leave).get()));
        QTRY_VERIFY(shown_tip() == nullptr);
    }

    void by_piece_marks_key_materials() {
        exclusion_list exclusions;
        const std::unique_ptr<set_card> card = sketch_card(*sketch_set(), &exclusions, nullptr);
        open_cost_table(*card);
        QStringList marked;
        for (const QLabel* mark : child<cost_table>(*card, "cost_table")->findChildren<QLabel*>("key_mark")) {
            QCOMPARE(mark->accessibleName(), QString("Key material"));
            for (const QLabel* label : mark->parentWidget()->findChildren<QLabel*>()) {
                if (!label->text().isEmpty()) {
                    marked.append(label->text());
                }
            }
        }
        const auto named = [&marked](const QString& name) { return std::ranges::count_if(marked, [&name](const QString& text) { return text.startsWith(name + " "); }); };
        QCOMPARE(named("HrdFatlisCrmHorn") > 0, true);
        QCOMPARE(named("Akito Jewel"), 1);
        QCOMPARE(named("HvnlyTigrexScale"), 0);
        // the summary of the whole set has no marks
        QCOMPARE(card->findChildren<QLabel*>("key_mark").size(), marked.size());
    }

    // the longest list in every corner of a small screen, under and over the cursor
    void tip_stays_on_the_screen() {
        const QRect screen(100, 50, 1366, 768);
        const shown_thing ticket = 911;
        QCOMPARE(reference()->game->get_smithy().key_for(911).size(), std::size_t{76});
        const thing_tip longest(reference()->game, reference()->icons, ticket, user_data::owned_list({}, {}, {}, {}), "Note", screen.size(), nullptr);
        const QSize size = longest.sizeHint();
        QVERIFY2(size.width() <= screen.width() && size.height() <= screen.height(), qPrintable(QString("%1 x %2").arg(size.width()).arg(size.height())));
        QCOMPARE(longest.text_lines().size() - longest.text_lines().indexOf("Key for") - 2, 76);
        const thing_tip small(reference()->game, reference()->icons, piece_ref("Chrome Metal Boots"), user_data::owned_list({}, {}, {}, {}), QString(), screen.size(), nullptr);
        for (const QSize& each : {size, small.sizeHint()}) {
            for (const QPoint& cursor : {screen.topLeft(), screen.topRight(), screen.bottomLeft(), screen.bottomRight(), screen.center()}) {
                QVERIFY(screen.contains(QRect(tip_window::place(cursor, each, screen), each)));
            }
        }
        // a small one never covers the cursor
        QVERIFY(!QRect(tip_window::place(screen.bottomRight(), small.sizeHint(), screen), small.sizeHint()).contains(screen.bottomRight()));
    }

    // a chain of a real weapon wraps and the whole tip stays readable
    void damage_tip_of_a_real_weapon() {
        const user_data::target& rathian = reference()->game->monster_named("Rathian");
        const damage_tip tip(damage_of(damage_in_set("Phantom Mirage", {}, "Rathian").get_with_skills(), rathian), nullptr, game_icons::none(), nullptr);
        QVERIFY2(is_fight(tip.text_lines().at(1), "G rank Rathian"), qPrintable(tip.text_lines().at(1)));
        QVERIFY2(QStringList({"Head", "Neck", "Back", "Belly", "Tail", "Wings", "Legs"}).contains(tip.text_lines().at(2)), qPrintable(tip.text_lines().at(2)));
        QVERIFY2(tip.text_lines().at(3).startsWith(u"Vertical\u00A0Slash → Spirit\u00A0Slash\u00A0I → Rising\u00A0Slash"), qPrintable(tip.text_lines().join('\n')));
        QVERIFY(tip.sizeHint().width() < 520);
        QVERIFY(tip.text_lines().filter("Sharpened").size() == 1);
        // Adrenaline +2
        QVERIFY(is_fight(damage_of(damage_in_set("Phantom Mirage", {164}, "Rathian"), rathian).get_about(), "G rank Rathian at 40% of your health"));
        QVERIFY(is_fight(damage_of(damage_in_set("Phantom Mirage", {163}, "Rathian"), rathian).get_about(), "G rank Rathian"));
    }

    // a pinned one stays while the mouse is on another weapon
    void damage_tip_tells_the_weapon() {
        const int weapon = reference()->game->get_weapons().find("Teostra del Sol")->get_id();
        const user_data::damage_result damage = damage_in_set("Teostra del Sol", {}, "Rathian").get_with_skills();
        const shown_damage told = damage_of(damage, reference()->game->monster_named("Rathian")).of_weapon(weapon);
        const damage_tip tip(told, reference()->game.get(), reference()->icons, nullptr);
        QCOMPARE(tip.text_lines().first(2), QStringList({"Teostra del Sol", QString("Simulated DPM %1").arg(damage.get_per_minute())}));
        QVERIFY(tip.findChild<QWidget*>("tip_weapon_icon") != nullptr);
    }

    void every_simulated_dpm_knows_its_weapon() {
        const std::unique_ptr<weapon_dialog> dialog = made_dialog(true, {}, "Knockout Dragonsword");
        wait_for_damage(*dialog);
        const QAbstractItemModel* model = rows_of(*dialog);
        for (int row = 0; row < model->rowCount(); row++) {
            const std::optional<shown_damage> shown = damage_in(model->index(row, section_of(*dialog, "Simulated DPM")).data(DAMAGE_ROLE));
            QVERIFY(shown);
            QCOMPARE(shown->get_weapon(), std::optional(model->index(row, 0).data(weapon_table_model::ID_ROLE).toInt()));
        }
    }

    // for every class of weapons and skills that change each part
    void damage_tip_adds_up() {
        for (const char* name : {"Teostra del Sol", "Fire and Ice", "Dragonhead Harp III", "Raven Heirloom", "Ukanlos Slicer"}) {
            const user_data::damage_result damage = damage_in_set(name, {29, 33}, "Rathian").get_with_skills();
            const damage_tip tip(damage_of(damage, reference()->game->monster_named("Rathian")), nullptr, game_icons::none(), nullptr);
            QCOMPARE(tip.text_lines().front(), QString("Simulated DPM %1").arg(damage.get_per_minute()));
            int sum = 0;
            for (const QLabel* amount : tip.findChildren<QLabel*>("damage_amount")) {
                sum += amount->text().replace(u'−', u'-').toInt();
            }
            QCOMPARE(sum, damage.get_per_minute());
        }
    }

    void tip_goes_with_the_mouse() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        for (const QEvent::Type type : {QEvent::Hide, QEvent::WindowDeactivate}) {
            QVERIFY(!tip_over(*label).isEmpty());
            QEvent event(type);
            QApplication::sendEvent(label, &event);
            QVERIFY(shown_tip() == nullptr);
        }
        QVERIFY(!tip_over(*label).isEmpty());
        QTest::mouseClick(label, Qt::LeftButton);
        QVERIFY(shown_tip() == nullptr);
        QVERIFY(!tip_over(*label).isEmpty());
        QTest::keyClick(window.get(), Qt::Key_Down);
        QVERIFY(shown_tip() == nullptr);
        QVERIFY(!tip_over(*label).isEmpty());
        QWheelEvent wheel(QPointF(2, 2), label->mapToGlobal(QPointF(2, 2)), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(label, &wheel);
        QVERIFY(shown_tip() == nullptr);
    }

    static void send(QWidget& widget, const QEvent::Type type) {
        if (type == QEvent::Enter) {
            QEnterEvent event(QPointF(5, 5), QPointF(5, 5), widget.mapToGlobal(QPointF(5, 5)));
            QApplication::sendEvent(&widget, &event);
            return;
        }
        QEvent event(type);
        QApplication::sendEvent(&widget, &event);
    }

    static void move_with_alt(QWidget& widget, const QPoint& at, const Qt::KeyboardModifiers held = Qt::AltModifier) {
        QMouseEvent move(QEvent::MouseMove, QPointF(at), widget.mapToGlobal(QPointF(at)), Qt::NoButton, Qt::NoButton, held);
        QApplication::sendEvent(&widget, &move);
    }

    void tip_stays_while_alt_is_held() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        QVERIFY(!tip_over(*label).isEmpty());
        const QPointer<tip_window> tip = shown_tip();
        auto* pin = child<QAbstractButton>(*tip, "tip_pin");
        // until then the mouse goes through it
        QVERIFY(tip->windowFlags().testFlag(Qt::WindowTransparentForInput) && !pin->isVisible());
        QTest::keyPress(window.get(), Qt::Key_Alt);
        QVERIFY(!tip->windowFlags().testFlag(Qt::WindowTransparentForInput) && pin->isVisible());
        send(*label, QEvent::Leave);
        move_with_alt(*tip, QPoint(5, 40));
        // a click on it is no reason to go
        QTest::mouseClick(tip, Qt::LeftButton, Qt::AltModifier, QPoint(5, 40));
        QVERIFY(tip != nullptr && tip->isVisible());
        QTest::keyRelease(window.get(), Qt::Key_Alt);
        QVERIFY(shown_tip() == nullptr);
        // over its place it stays without the key too
        QVERIFY(!tip_over(*label).isEmpty());
        QTest::keyPress(window.get(), Qt::Key_Alt);
        QTest::keyRelease(window.get(), Qt::Key_Alt);
        QVERIFY(shown_tip() != nullptr && shown_tip()->windowFlags().testFlag(Qt::WindowTransparentForInput));
        // another key closes it even then
        QTest::keyPress(window.get(), Qt::Key_Alt);
        QTest::keyClick(window.get(), Qt::Key_Down, Qt::AltModifier);
        QVERIFY(shown_tip() == nullptr);
    }

    void held_tip_is_pinned() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        QVERIFY(!tip_over(*label).isEmpty());
        QTest::keyPress(window.get(), Qt::Key_Alt);
        QTest::mouseClick(child<QAbstractButton>(*shown_tip(), "tip_pin"), Qt::LeftButton, Qt::AltModifier);
        QTest::keyRelease(window.get(), Qt::Key_Alt);
        send(*label, QEvent::Leave);
        QCOMPARE(tips_on_screen(true).size(), std::size_t{1});
        // the next one starts anew
        QVERIFY(!tip_over(*label).isEmpty());
        send(*label, QEvent::Leave);
        QVERIFY(shown_tip() == nullptr);
    }

    // the key was let go over another program
    void tip_goes_when_alt_was_let_go_elsewhere() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        QVERIFY(!tip_over(*label).isEmpty());
        QTest::keyPress(window.get(), Qt::Key_Alt);
        send(*label, QEvent::Leave);
        move_with_alt(*window, QPoint(150, 50));
        QVERIFY(shown_tip() != nullptr);
        move_with_alt(*window, QPoint(151, 50), Qt::NoModifier);
        QVERIFY(shown_tip() == nullptr);
    }

    // Alt alone opens the menus, but not when it holds a tip
    void held_tip_leaves_the_menus_alone() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        contrast_style style(QStyleFactory::create("Fusion"));
        auto* menus = new QMenuBar(window.get());
        menus->setStyle(&style);
        menus->addMenu("File")->addAction("Quit");
        menus->show();
        window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(window.get()));
        const auto press_alt = [&] {
            QTest::keyPress(window.get(), Qt::Key_Alt);
            QTest::keyRelease(window.get(), Qt::Key_Alt);
        };
        QVERIFY(!tip_over(*child<QLabel>(*window, "here")).isEmpty());
        press_alt();
        QVERIFY(menus->activeAction() == nullptr);
        QTest::mouseClick(window.get(), Qt::LeftButton);
        QVERIFY(shown_tip() == nullptr);
        press_alt();
        QVERIFY(menus->activeAction() != nullptr);
        press_alt();
    }

    void tip_goes_when_the_mouse_goes_elsewhere() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        QVERIFY(!tip_over(*label).isEmpty());
        move_with_alt(*label, QPoint(3, 3), Qt::NoModifier);
        QVERIFY(shown_tip() != nullptr);
        send(*label, QEvent::Leave);
        QVERIFY(shown_tip() == nullptr);
    }

    void one_tip_at_a_time() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* other = new QLabel("There", window.get());
        show_gear(other, piece_ref("Mafumofu Hood"));
        other->move(0, 60);
        other->show();
        auto* label = child<QLabel>(*window, "here");
        QVERIFY(!tip_over(*label).isEmpty());
        QCOMPARE(tip_over(*other).front(), QString("Mafumofu Hood"));
        QCOMPARE(tips_on_screen(false).size(), std::size_t{1});
        // the place of a held tip is not the only one the mouse crosses
        QTest::keyPress(window.get(), Qt::Key_Alt);
        send(*other, QEvent::Leave);
        QCOMPARE(tip_over(*label).front(), QString("Mafumofu Hood"));
        QTest::keyRelease(window.get(), Qt::Key_Alt);
        QCOMPARE(tip_over(*label).front(), QString("Chrome Metal Boots"));
        QCOMPARE(tips_on_screen(false).size(), std::size_t{1});
    }

    // a search draws the cards again, the held tip is still read
    void held_tip_outlives_its_card() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        QVERIFY(!tip_over(*label).isEmpty());
        QTest::keyPress(window.get(), Qt::Key_Alt);
        delete label;
        QVERIFY(shown_tip() != nullptr);
        QTest::keyRelease(window.get(), Qt::Key_Alt);
        QVERIFY(shown_tip() == nullptr);
    }

    void old_place_does_not_close_the_next_tip() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* old = new QLabel("Old", window.get());
        old->setToolTip("Old");
        old->show();
        QCOMPARE(tip_over(*old), QStringList({"Old"}));
        QTest::mouseClick(old, Qt::LeftButton);
        QVERIFY(!tip_over(*child<QLabel>(*window, "here")).isEmpty());
        delete old;
        QVERIFY(shown_tip() != nullptr);
    }

    void tip_stays_over_the_empty_part_of_a_list() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* list = new QListWidget(window.get());
        list->addItem("One");
        list->setToolTip("Click to put back");
        list->resize(200, 200);
        list->show();
        const auto send_at = [list](const QEvent::Type type, const QPoint& at) {
            if (type == QEvent::ToolTip) {
                QHelpEvent help(type, at, list->viewport()->mapToGlobal(at));
                QApplication::sendEvent(list->viewport(), &help);
                return;
            }
            QMouseEvent move(type, QPointF(at), list->viewport()->mapToGlobal(QPointF(at)), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(list->viewport(), &move);
        };
        list->viewport()->setMouseTracking(true);
        send_at(QEvent::ToolTip, QPoint(50, 150));
        QVERIFY(shown_tip() != nullptr);
        send_at(QEvent::MouseMove, QPoint(51, 150));
        QVERIFY(shown_tip() != nullptr);
        // the row is another place
        send_at(QEvent::MouseMove, QPoint(51, 5));
        QVERIFY(shown_tip() == nullptr);
    }

    void pinned_tips_stay() {
        std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        for (std::size_t count = 1; count <= 2; count++) {
            QVERIFY(!tip_over(*label).isEmpty());
            shown_tip()->pin();
            QVERIFY(shown_tip() == nullptr);
            QCOMPARE(tips_on_screen(true).size(), count);
        }
        send(*label, QEvent::Leave);
        QTest::mouseClick(window.get(), Qt::LeftButton);
        QTest::keyClick(window.get(), Qt::Key_Down);
        send(*window, QEvent::WindowDeactivate);
        QVERIFY(!tip_over(*label).isEmpty());
        QCOMPARE(tips_on_screen(true).size(), std::size_t{2});
        // the data of another game
        window->findChild<window_tips*>()->set_game(reference()->game, reference()->icons);
        QVERIFY(tips_on_screen(true).empty() && shown_tip() == nullptr);
        // closed one by one, then with their window
        QVERIFY(!tip_over(*label).isEmpty());
        shown_tip()->pin();
        window->close();
        QVERIFY(tips_on_screen(true).empty());
    }

    void plain_tooltips_share_the_look() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* button = new QPushButton("Button", window.get());
        button->setToolTip("What it does");
        button->move(0, 60);
        button->show();
        auto* list = new QTreeWidget(window.get());
        list->setHeaderLabels({"Name"});
        list->headerItem()->setToolTip(0, "A header");
        auto* row = new QTreeWidgetItem(list, {"Row"});
        row->setToolTip(0, "First\nSecond");
        list->setGeometry(0, 100, 200, 100);
        list->show();
        QCOMPARE(tip_over(*button), QStringList({"What it does"}));
        QVERIFY(!shown_tip()->can_pin());
        // these go at once
        send(*button, QEvent::Leave);
        QVERIFY(shown_tip() == nullptr);
        QCOMPARE(tip_over(*list, list->indexFromItem(row)), QStringList({"First", "Second"}));
        QCOMPARE(tip_at(*list->header()->viewport(), QPoint(10, 5)), QStringList({"A header"}));
        QVERIFY(!QToolTip::isVisible());
        // the row has none, neither has the list
        row->setToolTip(0, QString());
        QVERIFY(tip_over(*list, list->indexFromItem(row)).isEmpty());
        // on a child of what has one
        auto* inner = new QLabel("Inner", button);
        inner->show();
        QCOMPARE(tip_over(*inner), QStringList({"What it does"}));
    }

    void damage_shows_its_parts() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* number = new QLabel("29900", window.get());
        show_damage(number, shown_damage({{user_data::damage_source::attack, 1400}}, "About"));
        number->move(0, 60);
        number->show();
        QCOMPARE(tip_over(*number), QStringList({"Simulated DPM 1400", "About", "Attack | 1400"}));
        QVERIFY(shown_tip()->can_pin());
    }

    // a search that finds better sets draws the cards again under the mouse
    void tip_goes_with_what_it_tells_of() {
        const std::unique_ptr<QWidget> window = tip_window_over(piece_ref("Chrome Metal Boots"), nullptr);
        auto* label = child<QLabel>(*window, "here");
        QVERIFY(!tip_over(*label).isEmpty());
        delete label;
        QVERIFY(shown_tip() == nullptr);
    }

    // what the game data does not have has the plain tooltip
    void plain_tooltips_still_show() {
        const std::unique_ptr<QWidget> window = tip_window_over(-1, nullptr);
        auto* label = child<QLabel>(*window, "here");
        label->setToolTip("Plain");
        QCOMPARE(tip_over(*label), QStringList({"Plain"}));
        show_gear(label, user_data::gear_ref(user_data::gear_kind::weapon, -1));
        QCOMPARE(tip_over(*label), QStringList({"Plain"}));
    }

    // a search of the other sex keeps the sex of the save while it is the source
    void locked_sex_survives_a_loaded_search() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        auto* form = child<search_form>(window, "search_form");
        form->set_hunter_sex(search_logic::hunter_sex::female);
        const user_data::search_conditions male_search(std::vector<std::string>{}, true, true, 0, "", data_structures::exclusions(), 1000, 100);
        QVERIFY(male_search.is_male());
        (void) form->set_conditions(male_search);
        QVERIFY(child<QRadioButton>(*form, "female_button")->isChecked());
        QVERIFY(!form->conditions().is_male());
        QCOMPARE(form->sex(), search_logic::hunter_sex::female);
    }

    // without a save the sex of the form decides the armor of Owned
    void form_sex_reaches_owned() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        auto* owned = child<owned_page>(window, "owned_page");
        QVERIFY(!addable_armor(*owned).contains("Pink Metal Boots"));
        child<QRadioButton>(window, "female_button")->setChecked(true);
        QVERIFY(addable_armor(*owned).contains("Pink Metal Boots"));
        child<QRadioButton>(window, "male_button")->setChecked(true);
        QVERIFY(!addable_armor(*owned).contains("Pink Metal Boots"));
    }

    // each change in an editor is written at once and none undoes another
    void owned_editors_write_every_value() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 700);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const user_data::loaded_game& game = *reference()->game;
        const auto stored = [&] { return user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).load_owned(); };

        const QString jewel = QString::fromStdString(game.get_data().get_decorations().front().get_name());
        QWidget* editor = open_owned_editor(page, 1, jewel);
        child<QSpinBox>(*editor, "owned_count")->setValue(3);
        child<QSpinBox>(*editor, "owned_attached")->setValue(2);
        QCOMPARE(owned_row(page, 1, jewel).data(owned_model::count_role).toInt(), 3);
        QCOMPARE(owned_row(page, 1, jewel).data(owned_model::attached_role).toInt(), 2);
        QCOMPARE(stored().get_decorations().size(), std::size_t(1));
        QCOMPARE(stored().get_decorations().front().get_attached(), 2);

        const auto helmet = std::ranges::find_if(game.get_data().get_armor_pieces(), [](const data_structures::armor_piece_record& record) {
            return record.get_piece()->get_type() == data_structures::armor_piece_type::HELMET;
        });
        const QString piece = QString::fromStdString(helmet->get_piece()->get_name());
        // the row has its own box, a level or a stage makes the piece owned
        editor = open_owned_editor(page, 2, piece);
        QVERIFY(editor->findChild<QCheckBox*>() == nullptr);
        child<QSpinBox>(*editor, "owned_level")->setValue(4);
        QVERIFY(owned_row(page, 2, piece).data(owned_model::owned_role).toBool());
        QCOMPARE(owned_row(page, 2, piece).data(owned_model::level_role).toInt(), 3);
        QCOMPARE(stored().get_armor().size(), std::size_t(1));
        QCOMPARE(stored().get_armor().front().get_level(), 3);

        const auto light = std::ranges::find(game.get_weapons().get_weapons(), data_structures::weapon_class::light_bowgun, &data_structures::weapon::get_class);
        const QString bowgun = QString::fromStdString(light->get_name());
        editor = open_owned_editor(page, 3, bowgun);
        QVERIFY(editor->findChild<QCheckBox*>("owned_mark") == nullptr);
        child<QSpinBox>(*editor, "owned_stage")->setValue(3);
        QVERIFY(owned_row(page, 3, bowgun).data(owned_model::owned_role).toBool());
        child<QCheckBox>(*editor, "owned_attachment_0")->setChecked(true);
        QCOMPARE(owned_row(page, 3, bowgun).data(owned_model::stage_role).toInt(), 2);
        QCOMPARE(owned_row(page, 3, bowgun).data(owned_model::attachments_role).toInt(), 1 << std::to_underlying(data_structures::bowgun_attachment::silencer));
        // the long barrel takes the silencer off as in the game
        child<QCheckBox>(*editor, "owned_attachment_1")->setChecked(true);
        QCOMPARE(owned_row(page, 3, bowgun).data(owned_model::attachments_role).toInt(), 1 << std::to_underlying(data_structures::bowgun_attachment::long_barrel));
        QCOMPARE(stored().get_weapons().size(), std::size_t(1));
        QVERIFY(stored().get_weapons().front().get_bowgun().has_value());
        QCOMPARE(stored().get_weapons().front().get_bowgun()->get_stage(), 2);
        QVERIFY(stored().get_weapons().front().get_bowgun()->has(data_structures::bowgun_attachment::long_barrel));
    }

    // a weapon that is not a bowgun has nothing to change but its box
    void owned_plain_weapon_has_no_editor() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 700);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const user_data::loaded_game& game = *reference()->game;
        const auto sword = std::ranges::find_if(game.get_weapons().get_weapons(), [](const data_structures::weapon& weapon) { return !data_structures::is_bowgun(weapon.get_class()); });
        const QString name = QString::fromStdString(sword->get_name());
        auto* kinds = child<QTabWidget>(page, "owned_kinds");
        kinds->setCurrentIndex(3);
        own(page, 3, {name});
        const QModelIndex row = owned_row(page, 3, name);
        QVERIFY(row.isValid());
        QVERIFY(!(row.flags() & Qt::ItemIsEditable));
        QVERIFY(row.flags() & Qt::ItemIsUserCheckable);
        QListView* view = owned_view(page, 3);
        view->setCurrentIndex(row);
        view->edit(row);
        QVERIFY(page.findChild<QWidget*>("owned_editor") == nullptr);
    }

    // the rectangle of a row and of its editor on the page, and what the list shows
    static QRect row_on(owned_page& page, const QString& name) {
        const QListView* view = owned_view(page, 3);
        const QRect row = view->visualRect(owned_row(page, 3, name));
        return {view->viewport()->mapTo(&page, row.topLeft()), row.size()};
    }

    static QRect on_page(const owned_page& page, const QWidget& widget) {
        return {widget.mapTo(&page, QPoint()), widget.size()};
    }

    void bowgun_editor_opens_under_its_row() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 500);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const QListView* view = owned_view(page, 3);
        const auto* area = child<QTabWidget>(page, "owned_kinds")->widget(3)->findChild<QScrollArea*>();
        const auto placed = [&](const QString& name) {
            const QWidget* editor = open_owned_editor(page, 3, name);
            QCoreApplication::processEvents();
            const QRect row = row_on(page, name);
            const QRect panel = on_page(page, *editor);
            const QRect seen = on_page(page, *area->viewport());
            QVERIFY2(seen.contains(panel), qPrintable(name));
            QVERIFY2(!panel.intersects(row), qPrintable(name));
            QVERIFY2(panel.top() == row.bottom() + 1 || panel.bottom() == row.top() - 1, qPrintable(name));
            QCOMPARE(panel.left(), std::min(row.left(), seen.right() + 1 - panel.width()));
        };
        // a bowgun of every place of the list: the first, the last and those between
        own_all(page, 3);
        QStringList bowguns;
        for (int row = 0; row < view->model()->rowCount(); row++) {
            const QModelIndex index = view->model()->index(row, 0);
            if (index.data(owned_model::weapon_class_role).isValid()) {
                bowguns.append(index.data().toString());
            }
        }
        QVERIFY(bowguns.size() > 20);
        for (qsizetype each = 0; each < bowguns.size(); each += 9) {
            placed(bowguns.at(each));
            if (QTest::currentTestFailed()) {
                return;
            }
        }
        placed(bowguns.back());
        // framed, one field under another
        const QWidget* editor = open_owned_editor(page, 3, bowguns.front());
        const auto* frame = qobject_cast<const QFrame*>(editor);
        QVERIFY(frame != nullptr && frame->frameShape() != QFrame::NoFrame);
        const QList<QWidget*> fields = {child<QSpinBox>(*editor, "owned_stage"), editor->findChildren<QCheckBox*>().at(0), editor->findChildren<QCheckBox*>().at(1),
                                        editor->findChildren<QCheckBox*>().at(2)};
        for (qsizetype field = 1; field < fields.size(); field++) {
            QVERIFY(fields.at(field)->geometry().top() > fields.at(field - 1)->geometry().bottom());
            QCOMPARE(fields.at(field)->geometry().left(), fields.front()->geometry().left());
        }
    }

    // the list of one owned bowgun is a row high, the panel has the room of the page
    void bowgun_editor_fits_a_short_list() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 500);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const std::vector<data_structures::weapon>& weapons = reference()->game->get_weapons().get_weapons();
        const QString bowgun = QString::fromStdString(std::ranges::find(weapons, data_structures::weapon_class::heavy_bowgun, &data_structures::weapon::get_class)->get_name());
        auto* list = child<QTabWidget>(page, "owned_kinds")->widget(3);
        child<QSpinBox>(*open_owned_editor(page, 3, bowgun), "owned_stage")->setValue(2);
        QListView* view = owned_view(page, 3);
        QCOMPARE(view->model()->rowCount(), 1);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        view->edit(view->model()->index(0, 0));
        QCoreApplication::processEvents();
        const auto* editor = child<QWidget>(*list, "owned_editor");
        QCOMPARE(editor->size(), editor->sizeHint());
        QVERIFY(on_page(page, *list->findChild<QScrollArea*>()->viewport()).contains(on_page(page, *editor)));
        QCOMPARE(on_page(page, *editor).top(), row_on(page, bowgun).bottom() + 1);
    }

    void bowgun_editor_closes_and_keeps_the_change() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 500);
        page.show();
        page.activateWindow();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const std::vector<data_structures::weapon>& weapons = reference()->game->get_weapons().get_weapons();
        const QString bowgun = QString::fromStdString(std::ranges::find(weapons, data_structures::weapon_class::light_bowgun, &data_structures::weapon::get_class)->get_name());
        auto* list = child<QTabWidget>(page, "owned_kinds")->widget(3);
        const auto* area = list->findChild<QScrollArea*>();
        const auto wheel_on = [](QWidget* widget) {
            QWheelEvent wheel(QPointF(2, 2), widget->mapToGlobal(QPointF(2, 2)), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(widget, &wheel);
        };
        const std::vector<std::function<void(QWidget*)>> ways = {
            [&](QWidget*) { QTest::mouseClick(child<QWidget>(page, "owned_kinds"), Qt::LeftButton, Qt::NoModifier, QPoint(990, 5)); },
            [&](QWidget* editor) { QTest::keyClick(child<QSpinBox>(*editor, "owned_stage"), Qt::Key_Escape); },
            [&](QWidget*) { wheel_on(owned_view(page, 3)->viewport()); },
            [&](QWidget*) { child<QLineEdit>(*list, "owned_find")->setFocus(); }};
        int stage = 1;
        for (const auto& leave : ways) {
            stage++;
            QPointer<QWidget> editor = open_owned_editor(page, 3, bowgun);
            child<QSpinBox>(*editor, "owned_stage")->setValue(stage);
            // the fields and the ground of the panel keep it open
            QTest::mouseClick(editor->findChildren<QCheckBox*>().at(2), Qt::LeftButton);
            QTest::mouseClick(editor, Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
            const int before = area->verticalScrollBar()->value();
            wheel_on(editor);
            QCOMPARE(area->verticalScrollBar()->value(), before);
            QVERIFY(editor->isVisible());
            leave(editor);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QVERIFY2(editor == nullptr, qPrintable(QString("way %1").arg(stage - 2)));
            const user_data::owned_list stored = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).load_owned();
            QCOMPARE(stored.get_weapons().front().get_bowgun()->get_stage(), stage - 1);
        }
    }

    void other_editors_stay_in_the_cell() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 500);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const user_data::loaded_game& game = *reference()->game;
        const std::array<std::string, 3> names = {game.get_materials().front().get_name(), game.get_data().get_decorations().front().get_name(),
                                                  game.get_data().get_armor_pieces().front().get_piece()->get_name()};
        for (int kind = 0; kind < 3; kind++) {
            const QString name = QString::fromStdString(names.at(kind));
            const QWidget* editor = open_owned_editor(page, kind, name);
            const QRect row = owned_view(page, kind)->visualRect(owned_row(page, kind, name));
            QVERIFY(editor->geometry().left() >= row.left() && editor->geometry().right() <= row.right());
            QVERIFY(std::abs(editor->geometry().center().y() - row.center().y()) <= 4);
        }
    }

    // a count typed and left for the find field stays
    void owned_edit_survives_find() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 700);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const QString material = QString::fromStdString(reference()->game->get_materials().front().get_name());
        QTest::keyClicks(child<QSpinBox>(*open_owned_editor(page, 0, material), "owned_count"), "7");
        auto* find = child<QLineEdit>(*child<QTabWidget>(page, "owned_kinds")->widget(0), "owned_find");
        find->setFocus();
        QTest::keyClicks(find, material.left(3));
        QCOMPARE(owned_row(page, 0, material).data(owned_model::count_role).toInt(), 7);
        const user_data::owned_list kept = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).load_owned();
        QCOMPARE(kept.get_materials().size(), std::size_t(1));
        QCOMPARE(kept.get_materials().front().get_count(), 7);
    }

    void choosing_another_save_forgets_the_reading() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.choose_save(save);
        page.read_save();
        QVERIFY(!child<QLabel>(page, "read_at")->text().isEmpty());
        write_text(directory.filePath("other.BIN"), "not a save");
        page.choose_save(directory.filePath("other.BIN"));
        QCOMPARE(child<QLabel>(page, "read_at")->text(), QString());
        const std::optional<user_data::save_source> source = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).load_save_source();
        QVERIFY(source.has_value());
        QCOMPARE(QString::fromStdString(source->get_path()), directory.filePath("other.BIN"));
        QVERIFY(source->get_read_at().empty() && source->get_hunter_name().empty());
    }

    // a count above the editor's old limit stays when its editor opens
    void large_count_survives_its_editor() {
        QTemporaryDir directory;
        const QString material = QString::fromStdString(reference()->game->get_materials().front().get_name());
        user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).set_material(material.toStdString(), 12000);
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 700);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        auto* count = child<QSpinBox>(*open_owned_editor(page, 0, material), "owned_count");
        QCOMPARE(count->value(), 12000);
        count->setValue(12001);
        QCOMPARE(owned_row(page, 0, material).data(owned_model::count_role).toInt(), 12001);
    }

    // Page Down moves by what the area shows, within the column
    void page_down_moves_by_the_view() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        page.resize(1000, 500);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        own_all(page, 0);
        QListView* view = owned_view(page, 0);
        view->setCurrentIndex(view->model()->index(0, 0));
        view->setFocus();
        QTest::keyClick(view, Qt::Key_PageDown);
        const QRect first = view->visualRect(view->model()->index(0, 0));
        const QRect now = view->visualRect(view->currentIndex());
        QVERIFY(view->currentIndex().row() > 1);
        QCOMPARE(now.x(), first.x());
        QVERIFY(now.y() < 500);
    }

    // the save is opened for the hunter names only when the page is shown, not at every start
    void hunters_are_read_when_shown() {
        const QTemporaryDir save_directory;
        const QString save = made_up_save_file(save_directory);
        QTemporaryDir directory;
        user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3"))).set_save_path(save.toStdString(), 1);
        owned_page page;
        open_owned_page(page, directory);
        auto* hunter = child<QComboBox>(page, "hunter");
        QCOMPARE(hunter->count(), 0);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        // the two hunters with a name
        QCOMPARE(hunter->count(), 2);
        QCOMPARE(hunter->currentData().toInt(), 1);
    }

    void game_order_is_default() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        QCOMPARE(child<QComboBox>(*child<QTabWidget>(page, "owned_kinds")->widget(0), "owned_sort")->currentText(), QString("Game order"));
        own_all(page, 0);
        const auto lowest = std::ranges::min(reference()->game->get_materials(), {}, &user_data::material_entry::get_item_id);
        QCOMPARE(owned_names(page, 0).front(), QString::fromStdString(lowest.get_name()));
    }

    // the item box of the game, the reference and the owned gear agree
    void owned_game_order_is_the_order_of_the_box() {
        QTemporaryDir directory;
        owned_page page;
        open_owned_page(page, directory);
        const user_data::reference_catalog catalog(*reference()->game, reference_book_of_game());
        for (const auto& [tab, kind] : {std::pair(2, user_data::reference_kind::armor), std::pair(3, user_data::reference_kind::weapon)}) {
            own_all(page, tab);
            const QStringList owned = owned_names(page, tab);
            QVERIFY(owned.size() > 1000);
            QStringList expected;
            // the owned list leaves out what the other sex wears
            const QSet<QString> shown(owned.begin(), owned.end());
            for (const user_data::reference_entry& entry : catalog.entries(kind)) {
                if (const QString name = QString::fromStdString(entry.get_name()); shown.contains(name)) {
                    expected.push_back(name);
                }
            }
            QCOMPARE(owned, expected);
        }
    }

    void goal_header_shows_progress() {
        QTemporaryDir directory;
        goal_state goals;
        const user_data::resolved_goal goal = sketch_goal(directory, goals);
        QVERIFY(goal.get_set().has_value());
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        goal_card card(goal, reference()->game, reference()->icons, &owned, &goals);
        QString text = card.header_text();
        QVERIFY2(text.contains("Sketch goal") && text.contains("0/5 pieces  " + money(goal_price(goal, owned))), qPrintable(text));
        QCOMPARE(labels_named(card, "missing_icon"), 6);
        QCOMPARE(labels_named(card, "have_icon"), 0);
        own_the_sketch_start(directory);
        QVERIFY(owned.reload());
        settle();
        text = card.header_text();
        QVERIFY2(text.contains("1/5 pieces  " + money(goal_price(goal, owned))), qPrintable(text));
        QCOMPARE(labels_named(card, "have_icon"), 1);
        QCOMPARE(labels_named(card, "missing_icon"), 5);
    }

    void goal_is_done_when_everything_is_owned() {
        QTemporaryDir directory;
        goal_state goals;
        const user_data::resolved_goal goal = sketch_goal(directory, goals);
        owned_state owned;
        owned.set_file(to_path(directory.filePath("user-data.sqlite3")));
        const data_structures::armor_set& set = *goal.get_set();
        for (const auto& piece : {set.get_helmet(), set.get_plate(), set.get_gauntlets(), set.get_waist(), set.get_leggings()}) {
            QVERIFY(owned.set_armor(std::to_underlying(piece->get_type()) + 1, piece->get_name(), true));
        }
        QVERIFY(owned.write([](user_data::owned_records& store) { store.set_decoration("Fierce Jewel", 5, 0); }));
        goal_card card(goal, reference()->game, reference()->icons, &owned, &goals);
        QVERIFY2(!card.header_text().contains("Done"), qPrintable(card.header_text()));
        QVERIFY(owned.set_weapon(false, "Knockout Dragonsword", true, false));
        settle();
        QVERIFY2(card.header_text().contains("Done"), qPrintable(card.header_text()));
        QCOMPARE(labels_named(card, "have_icon"), 6);
    }

    void goal_card_writes_a_way() {
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        {
            goal_card card(sketch_goal(directory, goals), reference()->game, reference()->icons, &owned, &goals);
            open_weapon_section(card);
            pick_way(card, "Bone Blade", "Forge");
        }
        goal_state again;
        again.set_file(to_path(directory.filePath("user-data.sqlite3")));
        const user_data::loaded_game& game = *reference()->game;
        goal_card card(user_data::resolve_goal(again.get().front(), game.get_data(), game.get_weapons(), game.get_decoration_costs()), reference()->game, reference()->icons, &owned, &again);
        open_weapon_section(card);
        QVERIFY2(card.weapon_text().contains("From Bone Blade (Forge)") && card.weapon_text().contains(money(289700)), qPrintable(card.weapon_text()));
    }

    void goal_card_writes_weapon_and_target() {
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        {
            goal_card card(sketch_goal(directory, goals, false, ""), reference()->game, reference()->icons, &owned, &goals);
            open_weapon_section(card);
            choose_weapon(card, "Bone Shooter");
            auto* target = card.findChild<QComboBox*>("mod_target");
            QVERIFY(target != nullptr);
            target->setCurrentIndex(target->findText("Mod 2"));
            settle();
        }
        goal_state again;
        again.set_file(to_path(directory.filePath("user-data.sqlite3")));
        QCOMPARE(again.get().front().get_content().get_weapon_name(), std::string("Bone Shooter"));
        const user_data::loaded_game& game = *reference()->game;
        goal_card card(user_data::resolve_goal(again.get().front(), game.get_data(), game.get_weapons(), game.get_decoration_costs()), reference()->game, reference()->icons, &owned, &again);
        open_weapon_section(card);
        QCOMPARE(card.findChild<QLabel*>("weapon_name")->text(), QString("Bone Shooter"));
        QCOMPARE(card.findChild<QComboBox*>("mod_target")->currentText(), QString("Mod 2"));
    }

    // a chain the game data does not know: the card takes the cheapest path and writes nothing until the player chooses
    void opening_a_goal_writes_nothing() {
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        const user_data::named_choices unknown(
            {user_data::named_row_way(user_data::cost_row_kind::weapon, "Knockout Dragonsword",
                                      user_data::named_weapon_path({"No Such Blade", "Knockout Dragonsword"}, 0, data_structures::step_kind::forge))},
            {});
        goal_card card(sketch_goal(directory, goals, true, "Knockout Dragonsword", unknown), reference()->game, reference()->icons, &owned, &goals);
        const QString file = directory.filePath("user-data.sqlite3");
        const QByteArray before = bytes_of(file);
        open_cost_table(card);
        open_weapon_section(card);
        QVERIFY(bytes_of(file) == before);
        QVERIFY2(card.cost_text().contains("weapon " + money(281350)), qPrintable(card.cost_text()));
        // the sketch has no row with a second way in its table
        auto* section = card.findChild<cost_section*>();
        QVERIFY(section != nullptr);
        section->choose_way(user_data::cost_row_kind::decoration, sketch_set()->get_equipped_decorations().begin()->first, 0);
        settle();
        QVERIFY(bytes_of(file) != before);
        const std::vector<user_data::named_row_way>& ways = goals.get().front().get_content().get_choices().get_ways();
        QCOMPARE(ways.size(), std::size_t{2});
        QVERIFY(std::ranges::contains(ways, unknown.get_ways().front()));
    }

    void goal_rename_and_empty_name() {
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        const user_data::resolved_goal goal = sketch_goal(directory, goals);
        goal_card card(goal, reference()->game, reference()->icons, &owned, &goals);
        card.toggle();
        auto* name = card.findChild<QLineEdit*>("goal_name");
        QVERIFY(name != nullptr);
        QCOMPARE(name->text(), QString("Sketch goal"));
        name->setText("Farm");
        Q_EMIT name->editingFinished();
        QCOMPARE(card.findChild<QLabel*>("goal_title")->text(), QString("Farm"));
        QCOMPARE(goals.get().front().get_name(), std::string("Farm"));
        name->setText("  ");
        Q_EMIT name->editingFinished();
        const std::string suggested = user_data::goal_name({}, goal.get_set()->get_reached_thresholds());
        QCOMPARE(goals.get().front().get_name(), suggested);
        QCOMPARE(name->text(), QString::fromStdString(suggested));
        QCOMPARE(card.findChild<QLabel*>("goal_title")->text(), QString::fromStdString(suggested));
    }

    void goal_card_has_no_leave_out_buttons() {
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        goal_card card(sketch_goal(directory, goals), reference()->game, reference()->icons, &owned, &goals);
        card.toggle();
        QVERIFY(card.is_open());
        QVERIFY(card.findChildren<QToolButton*>("leave_out_piece").isEmpty());
        QVERIFY(card.findChildren<QToolButton*>("leave_out_decoration").isEmpty());
        QVERIFY(card.findChild<QPushButton*>("goal_delete") != nullptr);
    }

    void cost_section_signals_only_choices() {
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        const user_data::loaded_game& game = *reference()->game;
        cost_section section(*set, reference()->game, reference()->icons, game.get_weapons().find("Knockout Dragonsword")->get_id(), true, nullptr);
        QSignalSpy ways(&section, &cost_section::way_chosen);
        QSignalSpy weapons(&section, &cost_section::weapon_chosen);
        QSignalSpy targets(&section, &cost_section::bowgun_target_chosen);
        section.refresh();
        QCOMPARE(ways.count() + weapons.count() + targets.count(), 0);
        section.choose_way(user_data::cost_row_kind::decoration, set->get_equipped_decorations().begin()->first, 1);
        QCOMPARE(ways.count(), 1);
        const int shooter = game.get_weapons().find("Bone Shooter")->get_id();
        section.choose_weapon(shooter);
        QCOMPARE(weapons.count(), 1);
        section.choose_bowgun_target(shooter, data_structures::bowgun_state(1, {}));
        QCOMPARE(targets.count(), 1);
        section.refresh();
        QCOMPARE(ways.count() + weapons.count() + targets.count(), 3);
    }

    // Save set needs the cost of the open card, so a closed card has none
    void closed_card_has_no_save_button() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        QVERIFY(save_set(card) == nullptr && save_name(card) == nullptr);
        card.toggle();
        QVERIFY(save_set(card) != nullptr && save_set(card)->isVisibleTo(&card));
        QVERIFY(save_name(card) != nullptr && save_name(card)->isVisibleTo(&card));
        card.toggle();
        QVERIFY(!save_set(card)->isVisibleTo(&card));
        QVERIFY(!save_name(card)->isVisibleTo(&card));
    }

    // every field for the name of a saved set or search holds 64 characters
    void name_fields_hold_64() {
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        exclusion_list exclusions;
        const user_data::resolved_goal goal = sketch_goal(directory, goals);
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card found(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        found.toggle();
        QCOMPARE(save_name(found)->maxLength(), 64);
        goal_card saved_set(goal, reference()->game, reference()->icons, &owned, &goals);
        saved_set.toggle();
        QCOMPARE(child<QLineEdit>(saved_set, "goal_name")->maxLength(), 64);
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", "Fatalis", 0}}));
        search_card saved_search(searches.get().front(), &searches);
        saved_search.toggle();
        QCOMPARE(child<QLineEdit>(saved_search, "search_name")->maxLength(), 64);
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        main_window window(files, settings);
        QCOMPARE(child<QLineEdit>(window, "save_name")->maxLength(), 64);
    }

    // a longer name saved before the limit shows whole and stays as it is
    void long_saved_name_stays() {
        const QString long_name = QString(70, u'x');
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        const user_data::resolved_goal goal = sketch_goal(directory, goals);
        QVERIFY(goals.rename(goal.get_goal().get_id(), long_name.toStdString()));
        const user_data::loaded_game& game = *reference()->game;
        const user_data::resolved_goal renamed = user_data::resolve_goal(goals.get().front(), game.get_data(), game.get_weapons(), game.get_decoration_costs());
        goal_card saved_set(renamed, reference()->game, reference()->icons, &owned, &goals);
        saved_set.toggle();
        auto* set_name = child<QLineEdit>(saved_set, "goal_name");
        QCOMPARE(set_name->text(), long_name);
        Q_EMIT set_name->editingFinished();
        QCOMPARE(QString::fromStdString(goals.get().front().get_name()), long_name);
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", long_name.toStdString(), 0}}));
        search_card saved_search(searches.get().front(), &searches);
        saved_search.toggle();
        auto* search_name = child<QLineEdit>(saved_search, "search_name");
        QCOMPARE(search_name->text(), long_name);
        Q_EMIT search_name->editingFinished();
        QCOMPARE(QString::fromStdString(searches.get().front().get_name()), long_name);
    }

    // the window shows a longer name it fills in whole: of an opened saved search and the suggested one of a search, a short one holds 64 again
    void window_fills_long_names_whole() {
        const QString long_name = QString(70, u'x');
        const QString suggested = QString::fromStdString(long_search().suggested_name());
        QVERIFY(suggested.size() > 64);
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        (void) user_data::saved_searches::open(files.get_user_data()).save("2026-11-28T10:00:00Z", long_name.toStdString(), attack_search(), {});
        main_window window(files, settings);
        window.show();
        auto* name = child<QLineEdit>(window, "save_name");
        click_open(window, 0);
        QCOMPARE(name->text(), long_name);
        window.start_search(long_search());
        QCOMPARE(name->text(), suggested);
        child<QPushButton>(window, "stop_button")->click();
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 300000);
        window.start_search(attack_search());
        QCOMPARE(name->maxLength(), 64);
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 300000);
    }

    // an emptied name takes a longer suggested one whole, and Enter again keeps it
    void emptied_name_keeps_a_long_suggestion() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        (void) user_data::saved_searches::open(file).save("2026-11-28T10:00:00Z", "Farm", long_search(), {});
        saved_search_state searches;
        searches.set_file(file);
        search_card card(searches.get().front(), &searches);
        card.toggle();
        auto* search_name = child<QLineEdit>(card, "search_name");
        const std::string suggested = long_search().suggested_name();
        search_name->clear();
        Q_EMIT search_name->editingFinished();
        QCOMPARE(searches.get().front().get_name(), suggested);
        QCOMPARE(search_name->text(), QString::fromStdString(suggested));
        Q_EMIT search_name->editingFinished();
        QCOMPARE(searches.get().front().get_name(), suggested);
        const std::string fallback(70, 'y');
        goal_state goals;
        const user_data::resolved_goal goal = sketch_goal(directory, goals);
        goal_name_row row(goal.get_goal().get_id(), "Sketch goal", fallback, &goals, nullptr);
        auto* set_name = child<QLineEdit>(row, "goal_name");
        set_name->clear();
        Q_EMIT set_name->editingFinished();
        QCOMPARE(goals.get().front().get_name(), fallback);
        QCOMPARE(set_name->text(), QString::fromStdString(fallback));
        Q_EMIT set_name->editingFinished();
        QCOMPARE(goals.get().front().get_name(), fallback);
    }

    // the name beside Save Set, empty or blank it is the one the field suggests
    void save_set_takes_the_typed_name() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        card.toggle();
        QLineEdit* name = save_name(card);
        QVERIFY(name != nullptr);
        const QString suggested = QString::fromStdString(user_data::goal_name({}, set->get_reached_thresholds()));
        QCOMPARE(name->placeholderText(), suggested);
        QVERIFY(name->text().isEmpty());
        QTest::keyClicks(name, "  Fatalis farm ");
        save_set(card)->click();
        QCOMPARE(goals.get().size(), std::size_t{1});
        QCOMPARE(goals.get().front().get_name(), std::string("Fatalis farm"));
        // a saved set needs no name, a changed one starts with the suggestion again
        QVERIFY(!name->isVisibleTo(&card));
        open_weapon_section(card);
        choose_weapon(card, "Red Dragonsword");
        QVERIFY(name->isVisibleTo(&card));
        QVERIFY(name->text().isEmpty());
        QTest::keyClicks(name, "   ");
        QTest::keyClick(name, Qt::Key_Return);
        QCOMPARE(goals.get().size(), std::size_t{2});
        QCOMPARE(goals.get().front().get_name(), suggested.toStdString());
        QCOMPARE(save_set(card)->text(), QString("Saved"));
    }

    void save_set_adds_a_goal() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        QVERIFY(save_set(card) == nullptr || !save_set(card)->isVisibleTo(&card));
        open_weapon_section(card);
        pick_way(card, "Bone Blade", "Forge");
        QPushButton* save = save_set(card);
        QVERIFY(save != nullptr && save->isVisibleTo(&card));
        QCOMPARE(save->text(), QString("Save Set"));
        save->click();
        QCOMPARE(save->text(), QString("Saved"));
        QVERIFY(!save->isEnabled());
        QCOMPARE(goals.get().size(), std::size_t{1});
        const user_data::goal_set& goal = goals.get().front();
        QCOMPARE(goal.get_name(), user_data::goal_name({}, set->get_reached_thresholds()));
        QCOMPARE(goal.get_content().get_weapon_name(), std::string("Knockout Dragonsword"));
        const std::vector<user_data::named_row_way>& ways = goal.get_content().get_choices().get_ways();
        QCOMPARE(ways.size(), std::size_t{1});
        QCOMPARE(std::get<user_data::named_weapon_path>(ways.front().get_way()).get_chain().front(), std::string("Bone Blade"));
        card.toggle();
        QVERIFY(!save->isVisibleTo(&card));
    }

    void saved_follows_the_weapon() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        open_weapon_section(card);
        save_set(card)->click();
        choose_weapon(card, "Red Dragonsword");
        QCOMPARE(save_set(card)->text(), QString("Save Set"));
        QVERIFY(save_set(card)->isEnabled());
        save_set(card)->click();
        QCOMPARE(goals.get().size(), std::size_t{2});
        QCOMPARE(goals.get().front().get_content().get_weapon_name(), std::string("Red Dragonsword"));
        choose_weapon(card, "Knockout Dragonsword");
        QCOMPARE(save_set(card)->text(), QString("Saved"));
    }

    void saved_survives_a_new_card() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        {
            found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
            card.toggle();
            save_set(card)->click();
        }
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        card.toggle();
        QCOMPARE(save_set(card)->text(), QString("Saved"));
    }

    void page_lists_goals_newest_first() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        const user_data::goal_content content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {});
        const std::optional<int> first = goals.add("First", content);
        const std::optional<int> second = goals.add("Second", content);
        QVERIFY(first && second);
        QCOMPARE(goal_ids(page), (std::vector<int>{*second, *first}));
        const std::vector<goal_card*> before = page.cards();
        const std::optional<int> third = goals.add("Third", content);
        QVERIFY(third);
        settle();
        QCOMPARE(goal_ids(page), (std::vector<int>{*third, *second, *first}));
        QVERIFY(page.cards().at(1) == before.at(0) && page.cards().at(2) == before.at(1));
        QVERIFY(page.isEnabled());
    }

    void deleted_goal_comes_back() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        const user_data::named_choices choices({user_data::named_row_way(user_data::cost_row_kind::decoration, "Fierce Jewel", 0)},
                                               {{"Shooter's Barrel", data_structures::bowgun_state(1, {})}});
        const user_data::goal_content content(true, true, sketch_saved(), "Knockout Dragonsword", {}, choices);
        {
            user_data::goal_records store = user_data::goal_records::open(file);
            (void) store.add_goal("2026-11-21T10:00:00Z", "First", content);
            (void) store.add_goal("2026-11-21T11:00:00Z", "Middle", content);
            (void) store.add_goal("2026-11-21T12:00:00Z", "Last", content);
        }
        goal_state goals;
        goals.set_file(file);
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        const user_data::goal_set middle = goals.get().at(1);
        delete_goal_card(page, 1);
        QCOMPARE(goals.get().size(), std::size_t(2));
        const notice_bar* bar = child<notice_bar>(page, "goals_undo");
        QVERIFY(!bar->isHidden());
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Middle"));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QCOMPARE(goals.get().size(), std::size_t(3));
        const user_data::goal_set& back = goals.get().at(1);
        QCOMPARE(back.get_name(), middle.get_name());
        QCOMPARE(back.get_saved_at(), middle.get_saved_at());
        QVERIFY(back.get_content() == middle.get_content());
        QCOMPARE(page.cards().at(1)->goal_id(), std::optional(back.get_id()));
        QVERIFY(bar->isHidden());
    }

    void undo_shows_the_delete_before() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        const user_data::goal_content content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {});
        QVERIFY(goals.add("First", content) && goals.add("Second", content));
        delete_goal_card(page, 0);
        delete_goal_card(page, 0);
        const notice_bar* bar = child<notice_bar>(page, "goals_undo");
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted First"));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Second"));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QVERIFY(bar->isHidden());
        QCOMPARE(goals.get().size(), std::size_t(2));
    }

    void close_forgets_deleted_goals() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        QVERIFY(goals.add("First", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {})));
        delete_goal_card(page, 0);
        notice_bar* bar = child<notice_bar>(page, "goals_undo");
        child<QToolButton>(*bar, "notice_close")->click();
        QVERIFY(bar->isHidden());
        QVERIFY(goals.add("Second", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {})));
        delete_goal_card(page, 0);
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Second"));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QVERIFY(bar->isHidden());
    }

    void delete_undo_delete_keeps_one_entry() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        QVERIFY(goals.add("Only", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {})));
        delete_goal_card(page, 0);
        notice_bar* bar = child<notice_bar>(page, "goals_undo");
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        delete_goal_card(page, 0);
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Only"));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QVERIFY(bar->isHidden());
        QCOMPARE(goals.get().size(), std::size_t(1));
    }

    void failed_restore_keeps_the_entry() {
        QTemporaryDir directory;
        const QString file = directory.filePath("user-data.sqlite3");
        goal_state goals;
        goals.set_file(to_path(file));
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        QVERIFY(goals.add("Only", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {})));
        delete_goal_card(page, 0);
        QVERIFY(QFile::setPermissions(file, QFileDevice::ReadOwner));
        notice_bar* bar = child<notice_bar>(page, "goals_undo");
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QVERIFY(!bar->isHidden());
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Only"));
        QVERIFY(!child<notice_bar>(page, "goals_notice")->isHidden());
        QVERIFY(QFile::setPermissions(file, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QCOMPARE(goals.get().size(), std::size_t(1));
        QVERIFY(bar->isHidden());
    }

    void delete_undo_delete_keeps_one_search() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", "Only", 1}}));
        saved_searches_page page(&searches);
        delete_search_card(page, 0);
        notice_bar* bar = child<notice_bar>(page, "searches_undo");
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        delete_search_card(page, 0);
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Only"));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QVERIFY(bar->isHidden());
        QCOMPARE(searches.get().size(), std::size_t(1));
    }

    void failed_restore_keeps_the_search() {
        QTemporaryDir directory;
        const std::filesystem::path file = searches_file(directory, {{"2026-11-21T10:00:00Z", "Only", 1}});
        saved_search_state searches;
        searches.set_file(file);
        saved_searches_page page(&searches);
        delete_search_card(page, 0);
        QVERIFY(QFile::setPermissions(to_qstring(file), QFileDevice::ReadOwner));
        notice_bar* bar = child<notice_bar>(page, "searches_undo");
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QVERIFY(!bar->isHidden());
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Only"));
        QVERIFY(!child<notice_bar>(page, "searches_notice")->isHidden());
        QVERIFY(QFile::setPermissions(to_qstring(file), QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QCOMPARE(searches.get().size(), std::size_t(1));
        QVERIFY(bar->isHidden());
        QVERIFY(child<notice_bar>(page, "searches_notice")->isHidden());
    }

    // Save is the window's, its error is told above the page and not left in the tab
    void failed_save_is_not_left_in_the_tab() {
        QTemporaryDir directory;
        const std::filesystem::path file = searches_file(directory, {{"2026-11-21T10:00:00Z", "Only", 1}});
        saved_search_state searches;
        searches.set_file(file);
        saved_searches_page page(&searches);
        QVERIFY(QFile::setPermissions(to_qstring(file), QFileDevice::ReadOwner));
        QVERIFY(!searches.save("Second", attack_search(), {}).has_value());
        QVERIFY(!searches.last_error().get_sentence().empty());
        QVERIFY(child<notice_bar>(page, "searches_notice")->isHidden());
        QVERIFY(QFile::setPermissions(to_qstring(file), QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    }

    void search_card_shows_the_search() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", "Fatalis", 12}}));
        search_card card(searches.get().front(), &searches);
        QCOMPARE(label_text(card, "search_title"), QString("Fatalis"));
        QStringList chips;
        for (const QLabel* label : card.findChildren<QLabel*>()) {
            if (label->property("chip").toString() == "wanted") {
                chips.append(label->text());
            }
        }
        QCOMPARE(chips, QStringList({"Guts", "Focus"}));
        QCOMPARE(label_text(card, "search_count"), QString("12 sets"));
        QVERIFY(child<QWidget>(card, "search_body")->isHidden());
        card.toggle();
        QVERIFY(!child<QWidget>(card, "search_body")->isHidden());
        QCOMPARE(label_text(card, "search_hunter"), QString("blademaster, male, weapon Iron Sword"));
        QCOMPARE(label_text(card, "search_limits"), QString("any penalties, rarity 1 to 10, 100 results"));
        QCOMPARE(label_text(card, "search_leave_out"), QString("2 pieces, 0 decorations, 0 materials"));
        QVERIFY(!label_text(card, "search_saved").isEmpty());
    }

    void search_card_counts() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", "One", 1}, {"2026-11-21T09:00:00Z", "None", 0}}));
        QCOMPARE(label_text(search_card(searches.get().at(0), &searches), "search_count"), QString("1 set"));
        QCOMPARE(label_text(search_card(searches.get().at(1), &searches), "search_count"), QString("no sets"));
    }

    // many skills wrap into more rows, Open stays in the card
    void search_card_wraps_its_skills() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        (void) user_data::saved_searches::open(file).save("2026-11-28T10:00:00Z", "Sharp blademaster", players_conditions(), {});
        saved_search_state searches;
        searches.set_file(file);
        search_card card(searches.get().front(), &searches);
        QVERIFY2(card.minimumSizeHint().width() <= 400, qPrintable(QString::number(card.minimumSizeHint().width())));
        card.resize(400, 300);
        card.show();
        settle();
        const auto* open = child<QPushButton>(card, "search_open");
        QVERIFY(card.rect().contains(QRect(open->mapTo(&card, QPoint(0, 0)), open->size())));
    }

    void search_card_empty_name_takes_suggested() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", "Fatalis", 0}}));
        search_card card(searches.get().front(), &searches);
        card.toggle();
        auto* name = child<QLineEdit>(card, "search_name");
        name->setText("Farm");
        Q_EMIT name->editingFinished();
        QCOMPARE(searches.get().front().get_name(), std::string("Farm"));
        QCOMPARE(label_text(card, "search_title"), QString("Farm"));
        name->setText("  ");
        Q_EMIT name->editingFinished();
        const std::string suggested = searches.get().front().get_conditions().suggested_name();
        QVERIFY(!suggested.empty());
        QCOMPARE(searches.get().front().get_name(), suggested);
        QCOMPARE(label_text(card, "search_title"), QString::fromStdString(suggested));
        QCOMPARE(name->text(), QString::fromStdString(suggested));
    }

    void deleted_search_comes_back() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T12:00:00Z", "Last", 0}, {"2026-11-21T11:00:00Z", "Middle", 3}, {"2026-11-21T10:00:00Z", "First", 0}}));
        saved_searches_page page(&searches);
        page.set_game(reference()->game, reference()->icons);
        const std::optional<user_data::saved_search> middle = searches.load(searches.get().at(1).get_id());
        QVERIFY(middle.has_value());
        search_card* card = page.cards().at(1);
        card->toggle();
        child<QPushButton>(*card, "search_delete")->click();
        settle();
        QCOMPARE(searches.get().size(), std::size_t(2));
        notice_bar* bar = child<notice_bar>(page, "searches_undo");
        QCOMPARE(child<QLabel>(*bar, "notice_sentence")->text(), QString("Deleted Middle"));
        child<QPushButton>(*bar, "notice_action")->click();
        settle();
        QVERIFY(bar->isHidden());
        QCOMPARE(searches.get().size(), std::size_t(3));
        const std::optional<user_data::saved_search> back = searches.load(searches.get().at(1).get_id());
        QVERIFY(back.has_value());
        QCOMPARE(back->get_name(), middle->get_name());
        QCOMPARE(back->get_saved_at(), middle->get_saved_at());
        QVERIFY(back->get_conditions() == middle->get_conditions());
        QVERIFY(back->get_sets() == middle->get_sets());
        QCOMPARE(page.cards().at(1)->search_id(), back->get_id());
    }

    // SQLite gives a new search the id of a deleted one, the card shows the new search; a rename keeps the card
    void card_follows_a_search_with_the_same_id() {
        QTemporaryDir directory;
        const std::filesystem::path file = searches_file(directory, {{"2026-11-21T10:00:00Z", "Old", 0}});
        saved_search_state searches;
        searches.set_file(file);
        saved_searches_page page(&searches);
        const int id = searches.get().front().get_id();
        {
            user_data::saved_searches store = user_data::saved_searches::open(file);
            store.remove(id);
            QCOMPARE(store.save("2026-11-28T10:00:00Z", "New", attack_search(), {}), id);
        }
        searches.set_file(file);
        settle();
        QCOMPARE(page.cards().size(), std::size_t(1));
        search_card* card = page.cards().front();
        QCOMPARE(label_text(*card, "search_title"), QString("New"));
        card->toggle();
        auto* name = child<QLineEdit>(*card, "search_name");
        name->setText("Newer");
        Q_EMIT name->editingFinished();
        settle();
        QCOMPARE(page.cards().front(), card);
        QCOMPARE(label_text(*card, "search_title"), QString("Newer"));
    }

    void saved_searches_empty() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(to_path(directory.filePath("user-data.sqlite3")));
        saved_searches_page page(&searches);
        page.set_game(reference()->game, reference()->icons);
        QCOMPARE(empty_title(page, "saved_searches_empty"), QString("No saved searches"));
        QCOMPARE(empty_line(page, "saved_searches_empty"), QString("Use Save Search above the sets."));
    }

    void open_button_asks_the_page() {
        QTemporaryDir directory;
        saved_search_state searches;
        searches.set_file(searches_file(directory, {{"2026-11-21T10:00:00Z", "Fatalis", 0}}));
        saved_searches_page page(&searches);
        page.set_game(reference()->game, reference()->icons);
        QSignalSpy asked(&page, &saved_searches_page::open_requested);
        auto* open = child<QPushButton>(*page.cards().front(), "search_open");
        // the window allows Open, until then it waits
        QVERIFY(!open->isEnabled());
        page.set_open_enabled(true);
        open->click();
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked.front().front().toInt(), searches.get().front().get_id());
    }

    void saved_sets_empty() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        QCOMPARE(empty_title(page, "saved_sets_empty"), QString("No saved sets"));
        QCOMPARE(empty_line(page, "saved_sets_empty"), QString("Use Save Set on a card."));
        QVERIFY(empty_icon_shown(page, "saved_sets_empty"));
        QVERIFY(goals.add("First", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {})));
        settle();
        QVERIFY(empty_title(page, "saved_sets_empty").isEmpty());
    }

    // without game data the goals are still there, the page does not say there are none
    void saved_sets_without_game_are_not_empty() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        QVERIFY(goals.add("First", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {})));
        settle();
        page.set_game(nullptr, game_icons::none());
        QVERIFY(empty_title(page, "saved_sets_empty").isEmpty());
    }

    void delete_removes_the_open_card() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        exclusion_list exclusions;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        card.toggle();
        save_set(card)->click();
        // Saved from opening the card again, so only the deletion can turn it back
        card.toggle();
        card.toggle();
        QCOMPARE(save_set(card)->text(), QString("Saved"));
        QCOMPARE(page.cards().size(), std::size_t{1});
        goal_card* goal = page.cards().front();
        goal->toggle();
        goal->findChild<QPushButton*>("goal_delete")->click();
        settle();
        QVERIFY(page.cards().empty());
        QVERIFY(page.findChildren<set_card*>().isEmpty());
        QVERIFY(goals.get().empty());
        QCOMPARE(save_set(card)->text(), QString("Save Set"));
        QVERIFY(save_set(card)->isEnabled());
    }

    void goal_survives_a_new_window() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const user_data::search_conditions conditions(std::vector<std::string>{}, true, true, 0, "Knockout Dragonsword", data_structures::exclusions(), 1000, 100);
        int id = 0;
        {
            user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
            id = store.save("2026-11-21T10:00:00Z", "Sketch", conditions, {sketch_saved()});
        }
        QString header;
        {
            main_window window(files, settings);
            QCOMPARE(saved_tab(window).second, QString("Sets (0)"));
            window.open_saved(id);
            const QList<set_card*> found = child<results_view>(window, "results")->findChildren<set_card*>();
            QCOMPARE(found.size(), 1);
            found.front()->toggle();
            save_set(*found.front())->click();
            QCOMPARE(saved_tab(window).second, QString("Sets (1)"));
            header = saved_tab(window).first->cards().front()->header_text();
        }
        const main_window again(files, settings);
        const auto [page, text] = saved_tab(again);
        QCOMPARE(text, QString("Sets (1)"));
        QCOMPARE(page->cards().size(), std::size_t{1});
        QCOMPARE(page->cards().front()->header_text(), header);
        QVERIFY2(header.contains("0/5 pieces"), qPrintable(header));
    }

    void missing_goal_card_has_name_and_delete() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        const user_data::saved_set unknown({"No Such Head", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {}, {}, 0, 0, 0, 0, {});
        (void) user_data::goal_records::open(file).add_goal("2026-11-21T12:00:00Z", "Lost", user_data::goal_content(true, true, unknown, "", {}, {}));
        goal_state goals;
        goals.set_file(file);
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        QCOMPARE(page.cards().size(), std::size_t{1});
        goal_card* card = page.cards().front();
        QVERIFY2(card->header_text().contains("Lost") && card->header_text().contains("No Such Head (missing)"), qPrintable(card->header_text()));
        card->toggle();
        card->findChild<QPushButton*>("goal_delete")->click();
        settle();
        QVERIFY(page.cards().empty());
        QVERIFY(goals.get().empty());
    }

    // a goal whose weapon the new data lacks cannot be built, the header names the weapon and the card opens without a cost
    void goal_with_unknown_weapon_is_missing() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        const user_data::saved_set fatalis({"Fatalis Head Z", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {}, {}, 0, 0, 0, 0, {});
        (void) user_data::goal_records::open(file).add_goal("2026-11-21T12:00:00Z", "Gone", user_data::goal_content(true, true, fatalis, "No Such Blade", {}, {}));
        goal_state goals;
        goals.set_file(file);
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        QCOMPARE(page.cards().size(), std::size_t{1});
        goal_card* card = page.cards().front();
        QVERIFY2(card->header_text().contains("No Such Blade (missing)"), qPrintable(card->header_text()));
        card->toggle();
        settle();
        QVERIFY(card->is_open());
        QCOMPARE(card->cost_text(), QString());
    }

    void no_user_file_no_goals() {
        owned_state owned;
        exclusion_list exclusions;
        goal_state no_file;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card plain(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned);
        plain.toggle();
        QVERIFY(save_set(plain) == nullptr);
        found_card without(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &no_file);
        without.toggle();
        QVERIFY(save_set(without) == nullptr || !save_set(without)->isVisibleTo(&without));
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = copied_game_data(directory);
        const QString data = to_qstring(files.get_game_data().parent_path());
        QVERIFY(set_folder_writable(data, false));
        const main_window window(files, settings);
        QVERIFY(set_folder_writable(data, true));
        const auto [page, text] = saved_tab(window);
        QVERIFY(page != nullptr);
        QTabWidget* tabs = tabs_of(window, page);
        QVERIFY(tabs != nullptr);
        QVERIFY(!tabs->isTabEnabled(tabs->indexOf(page)));
        QVERIFY(page->cards().empty());
    }

    // the file keeps the way of the weapon before, so the card shows it again
    void goal_card_keeps_the_way_after_swapping_back() {
        QTemporaryDir directory;
        goal_state goals;
        owned_state owned;
        goal_card card(sketch_goal(directory, goals), reference()->game, reference()->icons, &owned, &goals);
        open_weapon_section(card);
        pick_way(card, "Bone Blade", "Forge");
        choose_weapon(card, "Red Dragonsword");
        choose_weapon(card, "Knockout Dragonsword");
        QVERIFY2(card.weapon_text().contains("From Bone Blade (Forge)"), qPrintable(card.weapon_text()));
    }

    void unreadable_goals_show_an_error() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        {
            goal_state writer;
            const user_data::named_choices way({user_data::named_row_way(user_data::cost_row_kind::decoration, "Fierce Jewel", 0)}, {});
            (void) sketch_goal(directory, writer, true, "Knockout Dragonsword", way);
        }
        common::sqlite_database::open_or_create(file).execute("UPDATE GOAL_WAYS SET ROW_KIND = 'nonsense'");
        goal_state goals;
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        goals.set_file(file);
        page.set_game(reference()->game, reference()->icons);
        QCOMPARE(notice_sentence(page, "goals_notice"), QString("The saved data file cannot be read."));
        QVERIFY2(notice_details(page, "goals_notice").contains("unknown row"), qPrintable(notice_details(page, "goals_notice")));
    }

    void failed_save_shows_on_the_button() {
        goal_state goals;
        goals.set_file(std::filesystem::path("/nonexistent-setsmith/user-data.sqlite3"));
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        card.toggle();
        save_set(card)->click();
        QCOMPARE(save_set(card)->text(), QString("Not saved"));
        QVERIFY(save_set(card)->isEnabled());
        // the reason stands under the card, the details behind a toggle
        const reason_line* reason = card.findChild<reason_line*>("save_reason");
        QVERIFY(reason != nullptr && !reason->isHidden());
        QCOMPARE(reason->findChild<QLabel*>("reason_sentence")->text(), QString("The saved data file cannot be opened."));
        QVERIFY(!reason->findChild<QTextEdit*>("reason_details")->toPlainText().isEmpty());
    }

    // the leave out button stands between the icon and the name, the names of the pieces and of the weapon in one line
    void leave_out_stands_left_of_the_name() {
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, nullptr);
        card.resize(980, 900);
        card.show();
        card.toggle();
        QVERIFY(QTest::qWaitForWindowExposed(&card));
        const auto label = [&card](const std::string& text) {
            for (QLabel* found : card.findChildren<QLabel*>()) {
                if (found->isVisible() && found->text() == QString::fromStdString(text)) {
                    return QRect(found->mapTo(&card, QPoint()), found->size());
                }
            }
            return QRect();
        };
        const QList<QToolButton*> buttons = card.findChildren<QToolButton*>("leave_out_piece");
        QCOMPARE(buttons.size(), 5);
        const QRect weapon = label("Knockout Dragonsword");
        QVERIFY(weapon.isValid());
        for (const auto& [index, piece] : std::views::enumerate(card_parts::pieces_of(*set))) {
            const QRect name = label(piece->get_name());
            const QRect button(buttons.at(index)->mapTo(&card, QPoint()), buttons.at(index)->size());
            QVERIFY(name.isValid());
            QVERIFY(button.right() < name.left() && name.left() - button.right() < 20);
            QVERIFY(button.top() < name.center().y() && button.bottom() > name.center().y());
            QCOMPARE(name.left(), weapon.left());
        }
        // a card without the buttons leaves no room for them
        set_body plain(card_set(*set, {}, "", true, true, std::nullopt, {}), reference()->game, reference()->icons, nullptr, &owned, nullptr, nullptr);
        plain.resize(980, 900);
        plain.show();
        QVERIFY(QTest::qWaitForWindowExposed(&plain));
        QCOMPARE(child<QLabel>(plain, "weapon_name")->mapTo(&plain, QPoint()).x() - child<QLabel>(plain, "weapon_icon")->geometry().right() - 1, 10);
        // the materials of the set stand in columns
        const QWidget* area = nullptr;
        for (const have_label* have : card.findChildren<have_label*>()) {
            QVERIFY(have->toolTip().isEmpty());
            area = area == nullptr ? have->parentWidget()->parentWidget() : area;
        }
        QVERIFY(area != nullptr);
        std::map<int, int> columns;
        for (const QWidget* item : area->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
            columns[item->x()]++;
        }
        QVERIFY(columns.size() > 1);
        const auto [least, most] = std::ranges::minmax(columns | std::views::values);
        QVERIFY(most > 1 && most - least <= 1);
    }
    void clicking_saved_keeps_the_card_open() {
        QTemporaryDir directory;
        goal_state goals;
        goals.set_file(to_path(directory.filePath("user-data.sqlite3")));
        owned_state owned;
        exclusion_list exclusions;
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        found_card card(*set, reference()->game, reference()->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
        card.resize(980, 600);
        card.show();
        card.toggle();
        QTest::mouseClick(save_set(card), Qt::LeftButton);
        QCOMPARE(save_set(card)->text(), QString("Saved"));
        QTest::mouseClick(save_set(card), Qt::LeftButton);
        QVERIFY(card.is_open());
    }

    void missing_goal_suggests_positive_skills() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        const user_data::saved_set unknown({"No Such Head", "Fatalis Hide Z", "Fatalis Claw Z", "Fatalis Spine Z", "Fatalis Feet Z"}, 0, {}, {}, 0, 0, 0, 0,
                                           {"Sharpness +1", "Damage Rec Speed -1"});
        (void) user_data::goal_records::open(file).add_goal("2026-11-21T12:00:00Z", "Lost", user_data::goal_content(true, true, unknown, "", {}, {}));
        goal_state goals;
        goals.set_file(file);
        owned_state owned;
        const user_data::loaded_game& game = *reference()->game;
        goal_card card(user_data::resolve_goal(goals.get().front(), game.get_data(), game.get_weapons(), game.get_decoration_costs()), reference()->game, reference()->icons, &owned, &goals);
        card.toggle();
        auto* name = card.findChild<QLineEdit*>("goal_name");
        name->setText("");
        Q_EMIT name->editingFinished();
        QCOMPARE(goals.get().front().get_name(), std::string("Sharpness +1"));
    }

    // the goal is written although reading the file back fails
    void add_reports_a_written_goal() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        {
            goal_state writer;
            const user_data::named_choices way({user_data::named_row_way(user_data::cost_row_kind::decoration, "Fierce Jewel", 0)}, {});
            (void) sketch_goal(directory, writer, true, "Knockout Dragonsword", way);
        }
        common::sqlite_database::open_or_create(file).execute("UPDATE GOAL_WAYS SET ROW_KIND = 'nonsense'");
        goal_state goals;
        goals.set_file(file);
        QVERIFY(goals.add("Second", user_data::goal_content(true, true, sketch_saved(), "", {}, {})).has_value());
        QCOMPARE(count_all(directory.filePath("user-data.sqlite3"), "GOALS"), 2);
    }

    // a goal without a weapon keeps the room of its icon, the names line up
    void goal_names_line_up() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        {
            user_data::goal_records store = user_data::goal_records::open(file);
            (void) store.add_goal("2026-11-21T12:00:00Z", "With", user_data::goal_content(true, true, sketch_saved(), "Knockout Dragonsword", {}, {}));
            (void) store.add_goal("2026-11-21T12:00:01Z", "Without", user_data::goal_content(true, true, sketch_saved(), "", {}, {}));
        }
        goal_state goals;
        goals.set_file(file);
        owned_state owned;
        saved_sets_page page(&goals, &owned);
        page.set_game(reference()->game, reference()->icons);
        page.resize(980, 400);
        page.show();
        QCoreApplication::processEvents();
        QCOMPARE(page.cards().size(), std::size_t{2});
        const auto title_x = [](const set_card* card) { return card->findChild<QLabel*>("goal_title")->x(); };
        QCOMPARE(title_x(page.cards().at(0)), title_x(page.cards().at(1)));
    }
};

// ctest reads this exit code as a skipped test
constexpr int SKIPPED = 77;

// the tests of one of several processes: --part 2/4 leaves every fourth test from the second on, empty when the part is none
QStringList tests_of_part(const QMetaObject& tests, const QString& part) {
    static const QRegularExpression FORM("^([1-9][0-9]?)/([1-9][0-9]?)$");
    const QRegularExpressionMatch match = FORM.match(part);
    const int number = match.captured(1).toInt();
    const int parts = match.captured(2).toInt();
    if (!match.hasMatch() || number > parts) {
        return {};
    }
    static const QStringList NOT_TESTS = {"initTestCase", "cleanupTestCase", "init", "cleanup"};
    QStringList names;
    int index = 0;
    for (int method = tests.methodOffset(); method < tests.methodCount(); method++) {
        const QMetaMethod slot = tests.method(method);
        const QString name = slot.name();
        if (slot.methodType() == QMetaMethod::Slot && slot.access() == QMetaMethod::Private && slot.parameterCount() == 0 && !NOT_TESTS.contains(name)
            && !name.endsWith("_data") && index++ % parts == number - 1) {
            names.append(name);
        }
    }
    return names;
}

// the game data ctest builds from the ISO and the ISO itself, without them every test here is skipped
int main(int argc, char** argv) {
    if (!QFileInfo::exists(qEnvironmentVariable("SETSMITH_DB")) || !QFileInfo::exists(qEnvironmentVariable("SETSMITH_ISO"))) {
        std::cout << "SKIPPED: the window tests with game data need SETSMITH_ISO and the game data ctest builds from it\n";
        return SKIPPED;
    }
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    gui_game_tests tests;
    QTEST_SET_MAIN_SOURCE_PATH
    QStringList arguments = QApplication::arguments();
    if (const qsizetype at = arguments.indexOf("--part"); at >= 0) {
        const QStringList names = tests_of_part(gui_game_tests::staticMetaObject, arguments.value(at + 1));
        if (names.isEmpty()) {
            std::cerr << "--part is a number of all, as 2/4\n";
            return 2;
        }
        arguments.remove(at, 2);
        arguments.append(names);
    }
    // qExec returns the number of failed tests, 77 of them must not read as skipped
    const int failed = QTest::qExec(&tests, arguments);
    return failed == SKIPPED ? SKIPPED + 1 : failed;
}

#include "gui_game_tests.moc"
