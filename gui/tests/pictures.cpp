//
// Pictures of the cards, the window and its screens for a person to look at: SETSMITH_DB and SETSMITH_PICTURES, the folder to write to.
//

#include "test_support.h"

#include "owned_state.h"
#include "quick_fights.h"
#include "quick_import.h"
#include "route_chain_view.h"

#include <utility>

using namespace gui_test;

class pictures : public QObject {
    Q_OBJECT

    const window_texts built_in;

    // Qt Test takes a function whose name ends in _data for the data of another one and never runs it
private Q_SLOTS:
    // the style the window program sets
    void initTestCase() {
        QApplication::setStyle(new contrast_style);
    }

    void card_pictures() {
        const reference_search* found = reference();
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (found == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const auto torso_inc = std::ranges::find_if(found->sets, [](const data_structures::armor_set& set) { return set.has_torso_inc(); });
        QVERIFY(torso_inc != found->sets.end());
        const reference_search* attack = penalty_search();
        const auto penalty = std::ranges::find_if(attack->sets, [&attack](const data_structures::armor_set& set) {
            return !user_data::overview_of(set, attack->conditions.wanted_thresholds()).get_penalties().empty();
        });
        QVERIFY(penalty != attack->sets.end());
        // the first helmet left out, so that the pictures show a struck name
        exclusion_list exclusions;
        exclusions.toggle(exclusion_kind::piece, found->sets.front().get_helmet()->get_name());
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            for (const auto& [name, search, set] : {std::tuple<QString, const reference_search*, const data_structures::armor_set*>("first", found, &found->sets.front()),
                                                    {"torso", found, &*torso_inc}, {"penalty", attack, &*penalty}}) {
                for (const bool open : {false, true}) {
                    QWidget holder;
                    holder.setPalette(picture_palette(dark));
                    holder.setAutoFillBackground(true);
                    holder.setStyleSheet(set_card::style_sheet());
                    auto* layout = new QVBoxLayout(&holder);
                    layout->setContentsMargins(12, 12, 12, 12);
                    auto* card = new found_card(*set, search->game, search->icons, search->conditions.wanted_thresholds(), "", search->conditions.is_blademaster(), search->conditions.is_male(), &exclusions);
                    layout->addWidget(card);
                    if (open) {
                        card->toggle();
                    }
                    holder.resize(720, 10);
                    holder.show();
                    holder.resize(720, holder.sizeHint().height());
                    QCoreApplication::processEvents();
                    const QString file = QString("%1-%2-%3.png").arg(name, open ? "open" : "folded", dark ? "dark" : "light");
                    QVERIFY(holder.grab().save(QDir(pictures).filePath(file)));
                }
            }
        }
        // the cost of the sketch set with the By piece table: with nothing owned, with the second hunter of the save copy, who has much, the first, who has little,
        // and with the highest money typed without a save
        const std::optional<data_structures::armor_set> sketch = sketch_set();
        QVERIFY(sketch.has_value());
        const QString save = qEnvironmentVariable("SETSMITH_SAVE");
        for (const auto& [kind, slot] :
             {std::pair<QString, std::optional<int>>("nothing", std::nullopt), {"save", 1}, {"poor", 0}, {"typed", std::nullopt}}) {
            const bool with_save = slot.has_value();
            if (with_save && save.isEmpty()) {
                continue;
            }
            QTemporaryDir directory;
            const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
            if (kind == "typed") {
                user_data::owned_records::open(file).set_money(save_game::HIGHEST_MONEY);
            }
            if (with_save) {
                QTemporaryDir copy;
                QVERIFY(QFile::copy(save, copy.filePath("MHP2NDG.BIN")));
                user_data::owned_records::open(file).replace_owned(user_data::save_source(save.toStdString(), *slot, "", "2026-11-19T12:00:00Z"),
                                                           owned_in_save(copy.filePath("MHP2NDG.BIN"), *slot));
            }
            owned_state owned;
            owned.set_file(file);
            QCOMPARE(owned.get().get_materials().empty(), !with_save);
            for (const bool dark : {false, true}) {
                const auto palette = picture_palette_scope(dark);
                QWidget holder;
                holder.setPalette(picture_palette(dark));
                holder.setAutoFillBackground(true);
                holder.setStyleSheet(set_card::style_sheet());
                auto* layout = new QVBoxLayout(&holder);
                layout->setContentsMargins(12, 12, 12, 12);
                set_card* card = sketch_card(*sketch, &exclusions, &owned).release();
                layout->addWidget(card);
                // more height than the card needs goes below it
                layout->addStretch(1);
                open_cost_table(*card);
                holder.resize(980, 10);
                holder.show();
                // the wrapped materials need the height for this width
                QCoreApplication::processEvents();
                holder.resize(980, std::max(holder.sizeHint().height(), holder.heightForWidth(980)));
                QCoreApplication::processEvents();
                const QString name = QString("cost-%1-%2.png").arg(kind, dark ? "dark" : "light");
                QVERIFY(holder.grab().save(QDir(pictures).filePath(name)));
            }
        }
        // the box over a material count of the cost and over a jewel count of the By piece table
        QTemporaryDir count_directory;
        own_the_sketch_start(count_directory);
        owned_state counted;
        counted.set_file(to_path(count_directory.filePath("user-data.sqlite3")));
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            QWidget holder;
            holder.setPalette(picture_palette(dark));
            holder.setAutoFillBackground(true);
            holder.setStyleSheet(set_card::style_sheet());
            auto* layout = new QVBoxLayout(&holder);
            layout->setContentsMargins(12, 12, 12, 12);
            set_card* card = sketch_card(*sketch, &exclusions, &counted).release();
            layout->addWidget(card);
            layout->addStretch(1);
            open_cost_table(*card);
            // the counts of the cost before By piece go
            settle();
            holder.resize(980, 10);
            holder.show();
            QCoreApplication::processEvents();
            holder.resize(980, std::max(holder.sizeHint().height(), holder.heightForWidth(980)));
            QCoreApplication::processEvents();
            for (const auto& [name, item] : {std::pair<QString, QString>("material", "Firestone"), {"jewel", "Fierce Jewel"}}) {
                have_label* count = count_label(*card, item);
                QVERIFY(count != nullptr);
                QSpinBox* box = open_count_box(*count);
                QVERIFY(box != nullptr);
                QCoreApplication::processEvents();
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("count-%1-%2.png").arg(name, dark ? "dark" : "light"))));
                QTest::keyClick(box, Qt::Key_Escape);
                settle();
            }
        }
        // the open weapon section: the sketch weapon, a node that can only be had, a bowgun, the widest tree, an element with a status and a card without a weapon
        owned_state nothing_owned;
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            for (const auto& [name, weapon, blademaster, node] :
                 {std::tuple<QString, std::string, bool, std::string>("sketch", "Knockout Dragonsword", true, ""), {"have-only", "Knockout Dragonsword", true, "Red Dragonsword"},
                  {"bowgun", "Bone Shooter", false, ""}, {"widest", "Violet Pincer", true, ""}, {"status", "Melting Wail+", true, ""}, {"drawn", "Ancient Blade", true, ""}, {"none", "", true, ""},
                  {"ways", "Knockout Dragonsword", true, ""}, {"most-ways", "Grand Pincer", true, ""}, {"narrow-ways", "Grand Pincer", true, ""}}) {
                QWidget holder;
                holder.setPalette(picture_palette(dark));
                holder.setAutoFillBackground(true);
                holder.setStyleSheet(set_card::style_sheet());
                auto* layout = new QVBoxLayout(&holder);
                layout->setContentsMargins(12, 12, 12, 12);
                auto* card = new found_card(*sketch, reference()->game, reference()->icons, std::vector<std::string>{}, weapon, blademaster, true, &exclusions, &nothing_owned);
                layout->addWidget(card);
                layout->addStretch(1);
                open_weapon_section(*card);
                if (!node.empty()) {
                    click_node(*card, node);
                }
                if (name.endsWith("ways")) {
                    click_change_start(*card);
                }
                const int width = name == "narrow-ways" ? 620 : 980;
                holder.resize(width, 10);
                holder.show();
                QCoreApplication::processEvents();
                holder.resize(width, std::max(holder.sizeHint().height(), holder.heightForWidth(width)));
                QCoreApplication::processEvents();
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("weapon-%1-%2.png").arg(name, dark ? "dark" : "light"))));
            }
        }
        // Choose Weapon of a long sword, dual blades with two attributes, a hunting horn, a bow and a bowgun, with skills for each
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            for (const auto& [name, weapon, blademaster] : {std::tuple<QString, std::string, bool>("sword", "Knockout Dragonsword", true), {"dual", "Melting Wail+", true}, {"horn", "Bone Horn", true},
                                                            {"bow", "Blango Fur Bow I", false}, {"bowgun", "Rajang Barrage", false}}) {
                const user_data::loaded_game& all = *reference()->game;
                const std::vector<std::string> skills = blademaster ? std::vector<std::string>{"Attack Up (Medium)", "Sharpness +1", "Element Attack Up", "Reckless Abandon+1"}
                                                                    : std::vector<std::string>{"Attack Up (Medium)", "Capacity Up", "PelletS/ScattrBow Up", "Reloading Speed +1"};
                monster_state monster;
                monster.set_monsters(all.get_monster_list());
                monster.choose(name == "dual" ? std::nullopt : std::optional<std::string>("Rathian"));
                monster.choose_close_coating(name == "bow");
                auto* dialog = new weapon_dialog(reference()->game, reference()->icons, user_data::swap_weapons(all.get_weapons(), !blademaster, 0),
                                                 all.get_data().thresholds_of_names(skills), user_data::owned_list({}, {}, {}, {}), {}, &monster, all.get_weapons().find(weapon).value().get_id(),
                                                 name == "sword", nullptr);
                dialog->setPalette(picture_palette(dark));
                QSignalSpy counted(dialog->findChild<weapon_table_model*>(), &weapon_table_model::damage_shown);
                dialog->show();
                QVERIFY(counted.wait());
                QVERIFY(dialog->grab().save(QDir(pictures).filePath(QString("choose-%1-%2.png").arg(name, dark ? "dark" : "light"))));
                if (name == "dual") {
                    // over the whole screen, the list is a window of its own
                    auto* monsters = child<QComboBox>(*dialog, "monster");
                    monsters->showPopup();
                    QTRY_VERIFY(monsters->view()->isVisible());
                    QTest::qWait(200);
                    QVERIFY(dialog->screen()->grabWindow(0).save(QDir(pictures).filePath(QString("choose-monster-%1.png").arg(dark ? "dark" : "light"))));
                    monsters->hidePopup();
                }
                dialog->close();
            }
        }
        // the saved sets page with a goal not started, one begun and one done, an open goal card and Save set before and after
        QTemporaryDir goal_directory;
        const std::filesystem::path goal_file = to_path(goal_directory.filePath("user-data.sqlite3"));
        own_the_sketch_start(goal_directory);
        const user_data::loaded_game& game = *found->game;
        const data_structures::armor_set& finished = found->sets.at(1);
        {
            user_data::owned_records owned_rows = user_data::owned_records::open(goal_file);
            user_data::goal_records goal_rows = user_data::goal_records::open(goal_file);
            for (const auto& piece : {finished.get_helmet(), finished.get_plate(), finished.get_gauntlets(), finished.get_waist(), finished.get_leggings()}) {
                owned_rows.set_armor(std::to_underlying(piece->get_type()) + 1, piece->get_name(), 0);
            }
            std::map<std::string, int> jewels;
            for (const auto& placed : {finished.get_equipped_decorations(), finished.get_plate_decorations()}) {
                for (const auto& [id, count] : placed) {
                    jewels[game.get_decoration_lookup().at(id).get_name()] += count;
                }
            }
            for (const auto& [jewel, count] : jewels) {
                owned_rows.set_decoration(jewel, count, 0);
            }
            const std::vector<std::string> wanted = found->conditions.wanted_thresholds();
            const auto content_of = [&](const data_structures::armor_set& set, const bool blademaster, const std::string& weapon) {
                return user_data::goal_content_of(set, blademaster, true, weapon, wanted, {}, game.get_data(), game.get_decoration_costs(), game.get_weapons());
            };
            const bool blademaster = found->conditions.is_blademaster();
            (void) goal_rows.add_goal("2026-11-21T10:00:00Z", user_data::goal_name(wanted, finished.get_reached_thresholds()), content_of(finished, blademaster, ""));
            (void) goal_rows.add_goal("2026-11-21T11:00:00Z", user_data::goal_name(wanted, found->sets.front().get_reached_thresholds()),
                                  content_of(found->sets.front(), blademaster, blademaster ? "Knockout Dragonsword" : "Bone Shooter"));
            (void) goal_rows.add_goal("2026-11-21T12:00:00Z", "Fatalis farm", content_of(*sketch, true, "Knockout Dragonsword"));
        }
        owned_state goal_owned;
        goal_owned.set_file(goal_file);
        goal_state goals;
        goals.set_file(goal_file);
        for (const bool dark : {false, true}) {
            const QString tone = dark ? "dark" : "light";
            // the scroll area with its style sheet takes the palette of the application, as in window_pictures
            const auto palette = picture_palette_scope(dark);
            {
                QWidget holder;
                holder.setPalette(picture_palette(dark));
                holder.setAutoFillBackground(true);
                auto* layout = new QVBoxLayout(&holder);
                layout->setContentsMargins(12, 12, 12, 12);
                auto* page = new saved_sets_page(&goals, &goal_owned);
                page->set_game(found->game, found->icons);
                layout->addWidget(page);
                holder.resize(980, 320);
                holder.show();
                QCoreApplication::processEvents();
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("goals-page-%1.png").arg(tone))));
                page->cards().front()->toggle();
                holder.resize(980, 1100);
                QCoreApplication::processEvents();
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("goals-open-%1.png").arg(tone))));
            }
            QTemporaryDir save_directory;
            goal_state fresh;
            fresh.set_file(to_path(save_directory.filePath("user-data.sqlite3")));
            QWidget holder;
            holder.setPalette(picture_palette(dark));
            holder.setAutoFillBackground(true);
            holder.setStyleSheet(set_card::style_sheet());
            auto* layout = new QVBoxLayout(&holder);
            layout->setContentsMargins(12, 12, 12, 12);
            auto* card = new found_card(*sketch, found->game, found->icons, std::vector<std::string>{}, "Knockout Dragonsword", true, true, &exclusions, &nothing_owned, &fresh);
            layout->addWidget(card);
            layout->addStretch(1);
            card->toggle();
            holder.resize(980, 10);
            holder.show();
            QCoreApplication::processEvents();
            holder.resize(980, holder.sizeHint().height());
            QCoreApplication::processEvents();
            const QWidget* header = card->findChild<QWidget*>("card_header");
            const QRect top(0, 0, 980, card->mapTo(&holder, header->geometry().bottomLeft()).y() + 20);
            QVERIFY(holder.grab(top).save(QDir(pictures).filePath(QString("save-set-%1.png").arg(tone))));
            save_set(*card)->click();
            QCoreApplication::processEvents();
            QVERIFY(holder.grab(top).save(QDir(pictures).filePath(QString("saved-%1.png").arg(tone))));
        }
    }

    void window_pictures() {
        const reference_search* found = reference();
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (found == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const user_data::search_conditions conditions = players_conditions();
        const QPalette before = QApplication::palette();
        for (const bool dark : {false, true}) {
            // as on a desktop, the palette is there before the window is built
            QApplication::setPalette(picture_palette(dark));
            QTemporaryDir directory;
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
            main_window window(copied_game_data(directory), settings);
            window.resize(1400, 900);
            window.show();
            window.start_search(conditions);
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
            const QList<QFrame*> cards = window.findChildren<QFrame*>("set_card");
            QVERIFY(!cards.isEmpty());
            auto* first = dynamic_cast<set_card*>(cards.front());
            QVERIFY(first != nullptr);
            first->toggle();
            QTest::mouseClick(diagram_node(window, "0"), Qt::LeftButton);
            QVERIFY(diagram_node(window, "0")->property("selected").toBool());
            QCoreApplication::processEvents();
            bool saved = window.grab().save(QDir(pictures).filePath(dark ? "window-dark.png" : "window-light.png"));
            child<QPushButton>(window, "weapon_button")->click();
            auto* weapons = window.findChild<weapon_dialog*>();
            QVERIFY(weapons != nullptr);
            QCoreApplication::processEvents();
            saved = weapons->grab().save(QDir(pictures).filePath(dark ? "choose-search-dark.png" : "choose-search-light.png")) && saved;
            weapons->close();
            auto* groups = child<name_picker>(window, "skill_picker")->findChild<QComboBox*>("group_filter");
            QVERIFY(groups != nullptr);
            groups->setCurrentIndex(groups->findText("Bow"));
            QVERIFY(groups->currentIndex() > 0);
            QCoreApplication::processEvents();
            saved = window.grab().save(QDir(pictures).filePath(dark ? "skills-bow-dark.png" : "skills-bow-light.png")) && saved;
            groups->setCurrentIndex(0);
            child<QPushButton>(window, "extra_button")->click();
            wait_for_extra(window);
            auto* list = child<QTreeWidget>(window, "extra_list");
            QVERIFY(list->topLevelItemCount() > 0);
            QVERIFY(!list->isColumnHidden(2));
            list->expandItem(list->topLevelItem(0));
            QTRY_VERIFY_WITH_TIMEOUT(list->findChild<found_card*>() != nullptr, 60000);
            // the layout settles after the card is shown
            QTest::qWait(300);
            saved = window.grab().save(QDir(pictures).filePath(dark ? "extra-dark.png" : "extra-light.png")) && saved;
            // a row every branch reaches, in a narrow window
            list->collapseItem(list->topLevelItem(0));
            const QTreeWidgetItem* all = nullptr;
            for (int row = 0; row < list->topLevelItemCount() && all == nullptr; row++) {
                const QStringList counts = list->topLevelItem(row)->text(2).split(" of ");
                all = counts.first() == counts.last() ? list->topLevelItem(row) : nullptr;
            }
            QVERIFY(all != nullptr);
            window.resize(1280, 800);
            list->expandItem(all);
            QTRY_VERIFY_WITH_TIMEOUT(list->itemWidget(all->child(0), 0)->findChild<found_card*>() != nullptr, 60000);
            QTest::qWait(300);
            list->scrollToItem(all, QAbstractItemView::PositionAtTop);
            saved = window.grab().save(QDir(pictures).filePath(dark ? "extra-narrow-dark.png" : "extra-narrow-light.png")) && saved;
            window.resize(1400, 900);
            if (const QString save = qEnvironmentVariable("SETSMITH_SAVE"); !save.isEmpty()) {
                auto* owned = child<owned_page>(window, "owned_page");
                child<QTabWidget>(window, "right_tabs")->setCurrentWidget(owned);
                owned->choose_save(save);
                owned->read_save();
                auto* kinds = child<QTabWidget>(*owned, "owned_kinds");
                for (const auto& [kind, name] : {std::pair{0, "materials"}, std::pair{1, "decorations"}, std::pair{2, "armor"}, std::pair{3, "weapons"}}) {
                    kinds->setCurrentIndex(kind);
                    QCoreApplication::processEvents();
                    saved = window.grab().save(QDir(pictures).filePath(QString("owned-%1-%2.png").arg(name, dark ? "dark" : "light"))) && saved;
                }
                // the third hunter of the save copy is a woman: her row, her armor and the form locked to her
                auto* hunters = child<QComboBox>(*owned, "hunter");
                hunters->setCurrentIndex(hunters->findData(2));
                QVERIFY(hunters->currentIndex() >= 0);
                owned->read_save();
                kinds->setCurrentIndex(2);
                QCoreApplication::processEvents();
                saved = window.grab().save(QDir(pictures).filePath(QString("owned-female-%1.png").arg(dark ? "dark" : "light"))) && saved;
                auto* money = child<QLabel>(*owned, "owned_money");
                QTest::mouseClick(money, Qt::LeftButton);
                auto* money_box = owned->findChild<QSpinBox*>("money_box");
                QVERIFY(money_box != nullptr && money_box->isVisible());
                QCoreApplication::processEvents();
                saved = window.grab().save(QDir(pictures).filePath(QString("owned-money-edit-%1.png").arg(dark ? "dark" : "light"))) && saved;
                QTest::keyClick(money_box, Qt::Key_Escape);
                QCoreApplication::processEvents();
                child<QPushButton>(*owned, "owned_reset")->click();
                QCoreApplication::processEvents();
                saved = window.grab().save(QDir(pictures).filePath(QString("owned-reset-%1.png").arg(dark ? "dark" : "light"))) && saved;
                child<QPushButton>(*child<notice_bar>(*owned, "owned_notice"), "notice_action")->click();
            }
            QApplication::setPalette(before);
            QVERIFY(saved);
        }
    }

    // the Limits box before and after a save told what the hunter can get
    void reach_pictures() {
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (pictures.isEmpty()) {
            QSKIP("SETSMITH_PICTURES names no folder");
        }
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            for (const bool known : {false, true}) {
                QTemporaryDir directory;
                QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
                const app_files files = copied_game_data(directory);
                if (known) {
                    write_new_hunter(files);
                }
                main_window window(files, settings);
                window.resize(1280, 820);
                window.show();
                child<QCheckBox>(window, "only_reachable")->setChecked(known);
                QCoreApplication::processEvents();
                QVERIFY(window.grab().save(QDir(pictures).filePath(QString("reach-%1-%2.png").arg(known ? "known" : "unknown", dark ? "dark" : "light"))));
            }
        }
    }

    // the tree of a weapon with a stage clicked, for a hunter who has one of its weapons and some pieces out of reach
    void tree_pictures() {
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (reference() == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const std::optional<data_structures::armor_set> set = sketch_set();
        QVERIFY(set.has_value());
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        user_data::owned_records::open(file).replace_owned(
            user_data::save_source("/saves/MHP2NDG.BIN", 0, "New", "2026-12-25T10:00:00Z"),
            user_data::owned_list({{"Majestic Horn", 2}}, {}, {user_data::owned_armor(1, "Fatalis Head Z", 0)}, {user_data::owned_weapon(false, "Diablo Destroyer", std::nullopt)}, 90000,
                                  search_logic::hunter_sex::male, user_data::hunter_progress({"Majestic Horn"}, 6)));
        owned_state owned;
        owned.set_file(file);
        exclusion_list exclusions;
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            for (const auto& [name, weapon, node] : {std::tuple<QString, std::string, std::string>("open", "King Atillart Sword", ""), {"owned", "King Atillart Sword", "Diablo Destroyer"},
                                                     {"first", "King Atillart Sword", "Sword of the Diablos"}, {"drawn", "Ancient Blade", ""}, {"wide", "Knockout Dragonsword", "Fire Dragonsword"}}) {
                QWidget holder;
                holder.setPalette(picture_palette(dark));
                holder.setAutoFillBackground(true);
                holder.setStyleSheet(set_card::style_sheet());
                auto* layout = new QVBoxLayout(&holder);
                auto* card = new found_card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, weapon, true, true, &exclusions, &owned);
                layout->addWidget(card);
                auto* closed = new found_card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, weapon, true, true, &exclusions, &owned);
                layout->addWidget(closed);
                layout->addStretch(1);
                open_weapon_section(*card);
                if (!node.empty()) {
                    click_node(*card, node);
                }
                holder.resize(980, 10);
                holder.show();
                QCoreApplication::processEvents();
                holder.resize(980, std::max(holder.sizeHint().height(), holder.heightForWidth(980)));
                QCoreApplication::processEvents();
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("tree-%1-%2.png").arg(name, dark ? "dark" : "light"))));
            }
        }
    }

    // the tips of the key materials for a hunter who has had some of them, and By piece with its keys
    void key_pictures() {
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (reference() == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const user_data::loaded_game& game = *reference()->game;
        const user_data::owned_list owned({{"Hard Ticket", 1}}, {}, {}, {}, 1000, search_logic::hunter_sex::male,
                                          user_data::hunter_progress({"Commendation G", "Dragonite Ore"}, 6));
        const auto jewel = std::ranges::find_if(game.get_decoration_lookup(), [&game](const auto& entry) {
            const auto& recipes = game.get_smithy().recipes_of({user_data::gear_kind::decoration, entry.first});
            return !recipes.empty() && recipes.front().get_keys().size() == 2;
        });
        const auto weapon = [&game](const char* name) { return user_data::gear_ref(user_data::gear_kind::weapon, game.get_weapons().find(name)->get_id()); };
        const std::vector<std::tuple<QString, shown_thing, QString>> tips = {
            {"two-recipes", piece_ref("Comrade Piercing"), "Rarity 8"},
            {"two-keys", piece_ref("Chrome Metal Boots"), ""},
            {"jewel", user_data::gear_ref(user_data::gear_kind::decoration, jewel->first), "In box 2, on gear 1"},
            {"always", piece_ref("Mafumofu Hood"), ""},
            {"last-quest", weapon("Buster Blade G"), ""},
            {"stone", item_id_of("Flat Ruststone"), ""},
            {"drawn", weapon("Buster Sword"), ""},
            {"material", item_id_of("Dragonite Ore"), ""},
            {"long-list", 911, "Click to put back"},
            {"combinations", 93, ""},
            {"potion", 7, ""},
            {"armor", piece_ref("Fatalis Hide Z"), ""},
            {"blade", weapon("Agito"), ""},
            {"gunlance", weapon("Average Hitter"), ""},
            {"horn", weapon("Bone Horn"), ""},
            {"bow", weapon("Dragonhead Harp III"), ""},
            {"bowgun", weapon("Rajang Barrage"), ""},
        };
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            const QString tone = dark ? "dark" : "light";
            for (const auto& [name, thing, note] : tips) {
                thing_tip tip(reference()->game, reference()->icons, thing, owned, note, QSize(1366, 768), nullptr);
                tip.show();
                QCoreApplication::processEvents();
                // on a ground of the same tone, the corners are see-through
                QPixmap picture(tip.size() + QSize(16, 16));
                picture.fill(picture_palette(dark).color(QPalette::Base));
                tip.render(&picture, QPoint(8, 8), QRegion(), QWidget::DrawChildren);
                QVERIFY(picture.save(QDir(pictures).filePath(QString("tip-%1-%2.png").arg(name, tone))));
            }
            const auto save = [&](tip_window& tip, const char* name) {
                tip.show();
                QCoreApplication::processEvents();
                QPixmap picture((tip.size() + QSize(16, 16)) * tip.devicePixelRatioF());
                picture.setDevicePixelRatio(tip.devicePixelRatioF());
                picture.fill(picture_palette(dark).color(QPalette::Base));
                tip.render(&picture, QPoint(8, 8), QRegion(), QWidget::DrawChildren);
                QVERIFY(picture.save(QDir(pictures).filePath(QString("tip-%1-%2.png").arg(name, tone))));
            };
            for (const auto& [name, file] : {std::pair("Teostra del Sol", "damage-blade"), {"Dragonhead Harp III", "damage-bow"}, {"Raven Heirloom", "damage-bowgun"},
                                             {"Ukanlos Slicer", "damage-negative"}, {"Dragonbreaker G", "damage-hammer"}, {"Shish Kabob Stick", "damage-lance"},
                                             {"Princess Rapier", "damage-sword-and-shield"}, {"Shooter's Barrel", "damage-light-bowgun"}, {"Melting Wail+", "damage-dual-blades"},
                                             {"Phantom Mirage", "damage-long-sword"}, {"Bone Horn", "damage-hunting-horn"}, {"Average Hitter", "damage-gunlance"}}) {
                const user_data::target& monster = game.monster_named("Rathian");
                const shown_damage damage =
                    damage_of(user_data::damage_with_skills(game.weapon_stats_of(game.get_weapons().find(name)->get_id()), {29}, {}, monster, game.get_moves(), true).get_with_skills(), monster)
                        .of_weapon(game.get_weapons().find(name)->get_id());
                damage_tip tip(damage, reference()->game.get(), reference()->icons, nullptr);
                save(tip, file);
            }
            song_tip songs(*songs_of(game, game.get_weapons().find("Bone Horn")->get_id()), reference()->game.get(), reference()->icons, nullptr);
            save(songs, "songs");
            thing_tip pinned(reference()->game, reference()->icons, piece_ref("Chrome Metal Boots"), owned, QString(), QSize(1366, 768), nullptr);
            pinned.pin();
            save(pinned, "pinned");
            plain_tip plain("Available after the search", nullptr);
            save(plain, "plain");
        }
    }

    // a bowgun of the middle column of Owned while it is edited
    void bowgun_editor_pictures() {
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (reference() == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            QTemporaryDir directory;
            owned_page page;
            open_owned_page(page, directory);
            page.resize(1000, 500);
            page.show();
            QVERIFY(QTest::qWaitForWindowExposed(&page));
            QWidget* editor = open_owned_editor(page, 3, "Rajang Barrage");
            child<QSpinBox>(*editor, "owned_stage")->setValue(3);
            QCoreApplication::processEvents();
            QVERIFY(page.grab().save(QDir(pictures).filePath(QString("bowgun-editor-%1.png").arg(dark ? "dark" : "light"))));
        }
    }

    // the window built in the light palette, then switched to dark and back, as a desktop does when its theme changes
    void palette_switch_pictures() {
        const reference_search* found = reference();
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (found == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        QApplication::setPalette(picture_palette(false));
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(copied_game_data(directory), settings);
        window.resize(1400, 900);
        window.show();
        window.start_search(players_conditions());
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
        auto* first = dynamic_cast<set_card*>(window.findChildren<QFrame*>("set_card").front());
        QVERIFY(first != nullptr);
        first->toggle();
        QTest::mouseClick(diagram_node(window, "0"), Qt::LeftButton);
        bool saved = true;
        for (const bool dark : {true, false}) {
            QApplication::setPalette(picture_palette(dark));
            QCoreApplication::processEvents();
            saved = window.grab().save(QDir(pictures).filePath(dark ? "window-switched-dark.png" : "window-switched-light.png")) && saved;
        }
        QVERIFY(saved);
    }

    // the histories of Skills and Leave out, the saved searches, Undo of a delete and the question before Open
    // the strip and the grid in every state, at the usual width and in a small window
    void fight_pictures() {
        const reference_search* found = reference();
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (found == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const QPalette before = QApplication::palette();
        for (const bool dark : {false, true}) {
            QApplication::setPalette(picture_palette(dark));
            const auto restore = qScopeGuard([before] { QApplication::setPalette(before); });
            const auto save = [&pictures, dark](QWidget& shown, const QString& name) {
                QCoreApplication::processEvents();
                return shown.grab().save(QDir(pictures).filePath(name + (dark ? "-dark.png" : "-light.png")));
            };
            QTemporaryDir directory;
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
            const app_files files = app_files::in(directory.filePath("data"));
            test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), files.get_game_data());
            iso_file::of(directory.filePath("game.iso")).remember(settings);
            // Hypnocatrice breaks, Rathian stands still
            const auto held = std::make_shared<std::atomic<bool>>(true);
            const auto no_iso = std::make_shared<std::atomic<bool>>(false);
            const fight_source work = quick_fights(1ms, [held, no_iso](const std::string& monster, const int piece) {
                if (*no_iso) {
                    throw no_iso_error("no ISO");
                }
                if (monster == "Hypnocatrice") {
                    throw std::runtime_error("an unknown instruction");
                }
                while (monster == "Rathian" && piece == 3 && *held) {
                    std::this_thread::sleep_for(1ms);
                }
            });
            main_window window(files, settings, nullptr, quick_import(), work);
            const auto let_go = qScopeGuard([held] { *held = false; });
            window.resize(1400, 900);
            window.show();
            QTRY_VERIFY_WITH_TIMEOUT(label_text(window, "fight_line").contains("Rathian"), 60000);
            QTRY_VERIFY(child<QProgressBar>(window, "fight_progress")->value() > 0);
            bool saved = save(window, "fights-running");
            auto* details = child<QPushButton>(window, "fight_details");
            details->click();
            saved = save(window, "fights-grid") && saved;
            window.resize(1024, 640);
            saved = save(window, "fights-grid-small") && saved;
            window.resize(1400, 900);
            window.findChild<owned_state*>()->get_monster()->choose("Rathian");
            auto* weapons = new weapon_dialog(reference()->game, reference()->icons, user_data::swap_weapons(found->game->get_weapons(), false, 0), {}, user_data::owned_list({}, {}, {}, {}), {},
                                  window.findChild<owned_state*>()->get_monster(), std::nullopt, true, nullptr);
            weapons->show();
            saved = save(*weapons, "fights-choose") && saved;
            weapons->close();
            auto* action = child<QPushButton>(window, "fight_action");
            action->click();
            *held = false;
            QTest::qWait(300);
            saved = save(window, "fights-paused") && saved;
            action->click();
            QTRY_COMPARE_WITH_TIMEOUT(action->text(), QString("Try Again"), 60000);
            saved = save(window, "fights-failed") && saved;
            *no_iso = true;
            action->click();
            QTRY_COMPARE(action->text(), QString("Choose ISO…"));
            saved = save(window, "fights-no-iso") && saved;
            QVERIFY(saved);
        }
    }

    void history_pictures() {
        const reference_search* found = reference();
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (found == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const QPalette before = QApplication::palette();
        const std::vector<std::pair<QString, QPalette>> palettes = {{"light", picture_palette(false)}, {"dark", picture_palette(true)}, {"sweet", low_contrast_dark_palette()},
                                                                   {"mixed", mixed_palette(true)}};
        for (const auto& [tone, palette] : palettes) {
            QApplication::setPalette(palette);
            const auto restore = qScopeGuard([before] { QApplication::setPalette(before); });
            const auto path = [&pictures, &tone](const QString& name) { return QDir(pictures).filePath(name + "-" + tone + ".png"); };
            QTemporaryDir directory;
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
            const app_files files = copied_game_data(directory);
            {
                user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
                (void) store.save("2026-11-26T18:30:00Z", "Sharp blademaster", players_conditions(), std::vector<user_data::saved_set>(3, sketch_saved()));
                (void) store.save("2026-11-27T09:10:00Z", "Attack", attack_search(), {});
                (void) store.save("2026-11-28T08:00:00Z", "Guts gunner", user_data::search_conditions({"Guts"}, false, true, 3, "", data_structures::exclusions(), 1000, 100),
                                  {sketch_saved()});
            }
            main_window window(files, settings);
            window.resize(1400, 900);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            bool saved = true;
            auto* form = child<search_form>(window, "search_form");
            for (const char* skill : {"Attack Up (Medium)", "Guts", "Sharpness +1", "Sharp Sword", "Sharpening Skl Inc"}) {
                form->add_skills({skill});
            }
            form->skills_history()->undo();
            QCoreApplication::processEvents();
            auto* undo = child<history_button>(*child<history_buttons>(window, "skills_history"), "history_undo");
            // the splitter lays out the wider buttons a moment later
            QTest::qWait(200);
            saved = window.grab().save(path("skills-history")) && saved;
            QTimer::singleShot(500, &window, [&saved, &window, &path, undo] {
                auto* action = qobject_cast<QWidgetAction*>(undo->menu()->actions().value(0));
                auto* list = action == nullptr ? nullptr : qobject_cast<QListWidget*>(action->defaultWidget());
                if (list == nullptr || list->count() < 3) {
                    saved = false;
                    undo->menu()->hide();
                    return;
                }
                // the pointer on the third row
                Q_EMIT list->itemEntered(list->item(2));
                saved = save_screen(window, undo->menu(), path("skills-undo-list")) && saved;
                undo->menu()->hide();
            });
            undo->showMenu();
            auto* tabs = child<QTabWidget>(window, "right_tabs");
            tabs->setCurrentWidget(child<leave_out_page>(window, "leave_out_page"));
            auto* exclusions = child<exclusion_list>(window, "exclusions");
            const std::vector<std::string> pieces = exclusions->names(exclusion_kind::piece);
            QVERIFY(pieces.size() >= 2);
            exclusions->toggle(exclusion_kind::piece, pieces.at(0));
            exclusions->toggle(exclusion_kind::piece, pieces.at(1));
            exclusions->toggle(exclusion_kind::piece, pieces.at(0));
            QCoreApplication::processEvents();
            // the corner takes the wider buttons a moment later
            QTest::qWait(300);
            saved = window.grab().save(path("leave-out-history")) && saved;
            auto* page = child<saved_searches_page>(window, "saved_searches_page");
            show_saved(window, "saved_searches_page");
            QCoreApplication::processEvents();
            saved = window.grab().save(path("saved-searches")) && saved;
            page->cards().at(2)->toggle();
            QCoreApplication::processEvents();
            saved = window.grab().save(path("saved-search-open")) && saved;
            page->cards().at(2)->toggle();
            search_card* attack = page->cards().at(1);
            attack->toggle();
            child<QPushButton>(*attack, "search_delete")->click();
            settle();
            saved = window.grab().save(path("saved-search-deleted")) && saved;
            // the form has skills of no saved search
            click_open(window, 0);
            auto* question = window.findChild<QMessageBox*>("open_question");
            QVERIFY(question != nullptr);
            QTRY_VERIFY(question->isVisible());
            saved = save_screen(window, question, path("open-question")) && saved;
            question->button(QMessageBox::Cancel)->click();
            QTRY_VERIFY(question->isHidden());
            while (!page->cards().empty()) {
                search_card* card = page->cards().front();
                card->toggle();
                child<QPushButton>(*card, "search_delete")->click();
                settle();
            }
            child<QToolButton>(*child<notice_bar>(window, "searches_undo"), "notice_close")->click();
            settle();
            saved = window.grab().save(path("saved-searches-empty")) && saved;
            // two groups without a name, the second chosen to add to
            const user_data::condition_group groups = user_data::with_group_added(user_data::with_group_added(user_data::condition_group::all_of({"Guts"}), {}), {});
            (void) form->set_conditions(user_data::search_conditions(groups, true, true, 0, "", data_structures::exclusions(), 1000, 100));
            diagram_node(*form->findChild<condition_diagram*>(), "1")->findChild<QToolButton*>("diagram_add")->click();
            settle();
            saved = form->grab().save(path("unnamed-groups")) && saved;
            QVERIFY(saved);
        }
    }

    // the screens window_pictures does not show: start, import, errors, Leave out, the saved sets, menus, About
    void screen_pictures() {
        const reference_search* found = reference();
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (found == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        const QString missing_iso = "/srv/FUComplete.iso";
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            const QString suffix = dark ? "-dark.png" : "-light.png";
            const auto path = [&pictures, &suffix](const QString& name) { return QDir(pictures).filePath(name + suffix); };
            bool saved = true;
            {
                QTemporaryDir directory;
                QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
                main_window window(app_files::in(directory.filePath("data")), settings);
                window.resize(1000, 600);
                window.show();
                QVERIFY(QTest::qWaitForWindowExposed(&window));
                QCOMPARE(window.current_page(), QString("welcome"));
                saved = window.grab().save(path("start-empty")) && saved;
                window.start_import(missing_iso);
                saved = window.grab().save(path("importing")) && saved;
                QTRY_VERIFY_WITH_TIMEOUT(!notice_sentence(window, "welcome_notice").isEmpty(), 60000);
                saved = window.grab().save(path("import-failed")) && saved;
            }
            {
                QTemporaryDir directory;
                QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
                const app_files files = app_files::in(directory.filePath("data"));
                write_text(to_qstring(files.get_game_data()), "not a database");
                main_window window(files, settings);
                window.resize(1000, 600);
                window.show();
                QVERIFY(QTest::qWaitForWindowExposed(&window));
                saved = window.grab().save(path("start-unreadable")) && saved;
                child<QToolButton>(*shown_notice(window, "welcome_notice"), "notice_toggle")->click();
                QCoreApplication::processEvents();
                saved = window.grab().save(path("details-open")) && saved;
            }
            {
                // the reason under a card whose set could not be saved
                goal_state goals;
                goals.set_file(std::filesystem::path("/nonexistent-setsmith/user-data.sqlite3"));
                owned_state owned;
                exclusion_list exclusions;
                const std::optional<data_structures::armor_set> set = sketch_set();
                QVERIFY(set.has_value());
                QWidget holder;
                holder.setPalette(picture_palette(dark));
                holder.setAutoFillBackground(true);
                holder.setStyleSheet(set_card::style_sheet());
                auto* layout = new QVBoxLayout(&holder);
                layout->setContentsMargins(12, 12, 12, 12);
                auto* card = new found_card(*set, found->game, found->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
                layout->addWidget(card);
                card->toggle();
                holder.resize(720, 10);
                holder.show();
                save_set(*card)->click();
                holder.resize(720, holder.sizeHint().height());
                QCoreApplication::processEvents();
                saved = holder.grab().save(path("card-not-saved")) && saved;
            }
            QTemporaryDir directory;
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
            main_window window(copied_game_data(directory), settings);
            window.resize(1400, 900);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            saved = window.grab().save(path("search-start")) && saved;
            auto* tabs = child<QTabWidget>(window, "right_tabs");
            tabs->setCurrentWidget(child<extra_skills_page>(window, "extra_skills_page"));
            QCoreApplication::processEvents();
            saved = window.grab().save(path("extra-empty")) && saved;
            tabs->setCurrentWidget(child<owned_page>(window, "owned_page"));
            child<QTabWidget>(window, "owned_kinds")->setCurrentIndex(2);
            QCoreApplication::processEvents();
            saved = window.grab().save(path("owned-empty")) && saved;
            // Add… of armor, then found with a filter and two pieces ticked
            child<QPushButton>(*child<QTabWidget>(window, "owned_kinds")->widget(2), "owned_add")->click();
            auto* adding = child<QDialog>(window, "owned_add_dialog");
            QVERIFY(QTest::qWaitForWindowExposed(adding));
            QTest::qWait(300);
            saved = adding->grab().save(path("owned-add")) && saved;
            QTest::keyClicks(child<QLineEdit>(*adding, "filter"), "Rathalos");
            tick_to_add(*adding, {"Rathalos Helm", "Rathalos Mail"});
            QCoreApplication::processEvents();
            saved = adding->grab().save(path("owned-add-found")) && saved;
            child<QPushButton>(*adding, "add_chosen")->click();
            settle();
            saved = window.grab().save(path("owned-added")) && saved;
            child<QTabWidget>(window, "owned_kinds")->setCurrentIndex(0);
            tabs->setCurrentIndex(0);
            tabs->setCurrentWidget(child<leave_out_page>(window, "leave_out_page"));
            auto* kinds = child<QTabWidget>(window, "leave_out_kinds");
            for (int kind = 0; kind < kinds->count(); kind++) {
                kinds->setCurrentIndex(kind);
                QCoreApplication::processEvents();
                saved = window.grab().save(path(QString("leave-out-%1").arg(kind))) && saved;
            }
            // nothing left out of decorations
            kinds->setCurrentIndex(1);
            QCoreApplication::processEvents();
            saved = window.grab().save(path("left-out-empty")) && saved;
            kinds->setCurrentIndex(0);
            tabs->setCurrentIndex(0);
            {
                // a group of three with one skill, after Leave out: the form takes these exclusions
                const user_data::condition_group three_of_one("A", 3, true, {user_data::condition_leaf("Attack Up (Large)")}, {});
                const user_data::condition_group tree("", std::nullopt, true, {user_data::condition_leaf("Guts")}, {three_of_one});
                (void) child<search_form>(window, "search_form")->set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
                QCoreApplication::processEvents();
                saved = window.grab().save(path("search-reason")) && saved;
            }
            // a weak cut runs long enough to show the running search
            window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
            QTest::qWait(1500);
            saved = window.grab().save(path("searching")) && saved;
            QElapsedTimer stopping;
            stopping.start();
            child<QPushButton>(window, "stop_button")->click();
            saved = window.grab().save(path("stopping")) && saved;
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 300000);
            qInfo("stopping took %lld ms", stopping.elapsed());
            QCoreApplication::processEvents();
            saved = window.grab().save(path("stopped")) && saved;
            window.start_search({{"Guts"}, true, true, 0, "", data_structures::exclusions({"Chain Helm", "Hunter's Cap", "Hunter's Helm", "Leather Helm", "Mafumofu Hood"}, {}, {}, 1, 1),
                                 1000, 100});
            QTRY_COMPARE_WITH_TIMEOUT(empty_title(window, "results_empty"), QString("No sets found"), 300000);
            saved = window.grab().save(path("no-sets")) && saved;
            window.start_search(players_conditions());
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden() && label_text(window, "results_state").isEmpty(), 300000);
            child<QPushButton>(window, "save_button")->click();
            const auto shown_card = [&window]() -> set_card* {
                for (QFrame* card : window.findChildren<QFrame*>("set_card")) {
                    if (card->isVisible()) {
                        return dynamic_cast<set_card*>(card);
                    }
                }
                return nullptr;
            };
            QTRY_VERIFY_WITH_TIMEOUT(shown_card() != nullptr, 300000);
            set_card* first = shown_card();
            if (!first->is_open()) {
                first->toggle();
            }
            QVERIFY(save_set(*first)->isVisible());
            save_set(*first)->click();
            show_saved(window, "saved_sets_page");
            QCoreApplication::processEvents();
            saved = window.grab().save(path("saved-sets")) && saved;
            tabs->setCurrentIndex(0);
            window.start_import(missing_iso);
            QTRY_VERIFY_WITH_TIMEOUT(window.current_page() == "search", 60000);
            QCoreApplication::processEvents();
            saved = window.grab().save(path("import-failed-with-data")) && saved;
            window.activateWindow();
            for (QAction* action : window.menuBar()->actions()) {
                QMenu* menu = action->menu();
                window.menuBar()->setActiveAction(action);
                QTRY_VERIFY(menu->isVisible());
                const QString name = "menu-" + action->text().remove('&').toLower();
                saved = save_screen(window, menu, path(name)) && saved;
                menu->hide();
            }
            QAction* about = nullptr;
            for (QAction* action : window.menuBar()->actions()) {
                for (QAction* item : action->menu()->actions()) {
                    if (item->text() == "About MH Setsmith") {
                        about = item;
                    }
                }
            }
            QVERIFY(about != nullptr);
            QTimer::singleShot(500, &window, [this, &saved, &window, &path] {
                QWidget* box = QApplication::activeModalWidget();
                if (box == nullptr) {
                    saved = false;
                    return;
                }
                saved = save_screen(window, box, path("about")) && saved;
                box->close();
            });
            about->trigger();
            QVERIFY(saved);
        }
    }

    void reference_pictures() {
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (reference() == nullptr || pictures.isEmpty()) {
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
        }
        for (const bool dark : {false, true}) {
            const auto palette = picture_palette_scope(dark);
            const auto save = [&](QWidget& widget, const QString& name) {
                QCoreApplication::processEvents();
                return widget.grab().save(QDir(pictures).filePath(QString("reference-%1-%2.png").arg(name, dark ? "dark" : "light")));
            };
            reference_page page;
            open_reference_page(page);
            click_reference_tab(page, 4);
            QVERIFY(save(page, "quests"));
            for (const auto& [name, tab, search] : {std::tuple<QString, int, QString>("Iron Ore", 0, ""), {"Guts Jewel", 1, ""}, {"Rathalos Mail", 2, ""}, {"Buster Blade", 3, ""}, {"Bone Blade", 3, ""}, {"Azure Ogre Sword", 3, ""}, {"Bone Katana \"Wolf\"", 3, ""}, {"Rathalos Plate", 0, "rathalos"}, {"Rathalos Plate", 0, ""}, {"Hvy Armor Sphere", 0, ""}, {"The Carnivorous Leader", 4, ""}, {"A Horde of Congalalas", 4, ""}, {"Eliminate the Rathalos!", 4, "rathalos"}, {"Rathalos", 5, ""}, {"Fatalis", 5, ""}, {"Velociprey", 6, ""}, {"Rathalos", 5, "rathalos"}}) {
                click_reference_tab(page, tab);
                child<QLineEdit>(page, "reference_find")->setText(search);
                click_reference_row(page, name);
                QVERIFY(save(page, QString(name).remove(' ').toLower() + (search.isEmpty() ? "" : "-found")));
                if (name == "Bone Blade") {
                    QVERIFY(save(*child<weapon_tree_view>(page, "weapon_tree"), "whole-tree"));
                }
            }
            child<QLineEdit>(page, "reference_find")->setText("xyzzy");
            QVERIFY(save(page, "nothing"));

            QTemporaryDir directory;
            owned_page owned;
            open_owned_page(owned, directory);
            owned.show();
            child<QPushButton>(*child<QTabWidget>(owned, "owned_kinds")->widget(0), "owned_add")->click();
            auto* dialog = child<QDialog>(owned, "owned_add_dialog");
            auto* names = child<QListWidget>(*dialog, "names");
            for (const int row : {1, 3}) {
                QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, names->visualItemRect(names->item(row)).center());
            }
            QVERIFY(save(*dialog, "add-materials"));
            dialog->reject();

            child<QLineEdit>(page, "reference_find")->clear();
            // the whole panel, three ranks beside each other and one
            for (const int width : {1700, 552}) {
                page.resize(width, 900);
                click_reference_tab(page, 5);
                click_reference_row(page, "Rathalos");
                QVERIFY(save(*child<reference_panel>(page, "reference_panel")->widget(), QString("whole-rathalos-%1").arg(width)));
            }
            page.resize(552, 700);
            for (const auto& [name, tab] : {std::pair<QString, int>("Ice Crystal", 0), {"Rathalos Mail", 2}, {"Buster Blade", 3}, {"The Carnivorous Leader", 4}, {"Rathalos", 5}}) {
                click_reference_tab(page, tab);
                click_reference_row(page, name);
                QVERIFY(save(page, "narrow-" + QString(name).remove(' ').toLower()));
            }
            for (const auto& [name, width] : {std::pair<QString, int>("Frst&Hills(Day)", 1400), {"SnwyMntains(Day)", 1000}, {"Desert(Day)", 552}, {"Tower 2", 1400}, {"Arena", 1400}}) {
                page.resize(width, 1600);
                click_reference_tab(page, 7);
                click_reference_row(page, name);
                auto* map = child<zone_map>(page, "zone_map");
                if (map->shown_marks() > 0) {
                    QTest::mouseClick(map, Qt::LeftButton, {}, map->place_of(map_layer::gathering, reference_book_of_game().zone(zone_called(name.toStdString())).get_points().front().get_id())->center().toPoint());
                    QCoreApplication::processEvents();
                }
                QVERIFY(save(page, "zone-" + QString(name).remove(' ').remove('&').toLower()));
            }
            // the ways of the monsters
            const user_data::reference_book book = reference_book_of_game();
            for (const auto& [zone, monsters] : {std::pair<QString, std::vector<int>>("SnwyMntains(Day)", {15}), {"Frst&Hills(Day)", {11, 49, 1}}, {"Desert(Day)", {75}}, {"Jungle(Night)", {1}}, {"Tower 2", {}}}) {
                page.resize(1100, 1100);
                for (const int monster : monsters) {
                    page.open(book.subject_of_creature(monster));
                    Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called(zone.toStdString())});
                    QCoreApplication::processEvents();
                    QCoreApplication::processEvents();
                    QVERIFY(save(page, QString("route-%1-%2").arg(monster).arg(QString(zone).remove(' ').remove('&').remove('(').remove(')').toLower())));
                }
            }
            for (const int width : {552, 1100}) {
                page.resize(width, 4400);
                for (const int monster : {1, 49}) {
                    page.open(book.subject_of_creature(monster));
                    QCoreApplication::processEvents();
                    QVERIFY(save(page, QString("route-monster-%1-%2").arg(monster).arg(width)));
                }
            }
            page.open(book.subject_of_creature(49));
            QCoreApplication::processEvents();
            for (const int step : {1, 2}) {
                child<QToolButton>(*page.findChildren<route_chain_view*>("route_chain").front(), "zoom_in")->click();
                settle();
                QVERIFY(save(*child<QWidget>(page, "route_cards"), QString("route-chain-nearer-%1").arg(step)));
            }
            page.resize(1100, 1500);
            for (const auto& [id, quest] : book.get_quests()) {
                if (id == 101 || id == 1201 || id == 2234) {
                    page.open(user_data::reference_subject(user_data::reference_kind::quest, id));
                    QCoreApplication::processEvents();
                    QVERIFY(save(page, QString("route-quest-%1").arg(id)));
                }
            }
            for (const int width : {552, 1400}) {
                page.resize(width, 1100);
                for (const user_data::vendor seller : user_data::VENDORS) {
                    page.open(user_data::reference_subject(user_data::reference_kind::vendor, static_cast<int>(seller)));
                    QCoreApplication::processEvents();
                    QVERIFY(save(page, QString("vendor-%1-%2").arg(static_cast<int>(seller)).arg(width)));
                }
            }
            page.open(shown_thing(*reference()->game->find_item("Armor Sphere")));
            QCoreApplication::processEvents();
            QVERIFY(save(page, "vendor-sources"));
            page.open(shown_thing(*reference()->game->find_item("Paralysis Jewel")));
            QCoreApplication::processEvents();
            QVERIFY(save(page, "decoration-sources"));
            page.resize(552, 1100);
            page.open(shown_thing(*reference()->game->find_item("Armor Stone")));
            QCoreApplication::processEvents();
            QVERIFY(save(page, "vendor-sources-552"));
            page.set_cleared({287});
            for (const int width : {552, 1000, 1400}) {
                page.resize(width, 900);
                page.open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
                settle();
                QVERIFY(save(page, QString("quest-10104-%1").arg(width)));
            }
            page.set_cleared({});
            for (const int width : {552, 1400}) {
                page.resize(width, 1100);
                page.open(user_data::reference_subject(user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")));
                QCoreApplication::processEvents();
                QVERIFY(save(*child<link_table>(page, "veggie_trades"), QString("veggie-%1").arg(width)));
                page.open(user_data::reference_subject(user_data::reference_kind::quest, 3009));
                QCoreApplication::processEvents();
                QVERIFY(save(page, QString("quest-3009-%1").arg(width)));
            }
            window_tips tips(&page);
            tips.set_game(reference()->game, reference()->icons);
            const auto save_tip = [&](QWidget& over, const QPoint& at, const QString& name) {
                return !tip_at(over, at).isEmpty() && save(*shown_tip(), "tip-" + name);
            };
            page.open(user_data::reference_subject(user_data::reference_kind::vendor, static_cast<int>(user_data::vendor::kitchen)));
            settle();
            auto* chart = child<meal_chart>(page, "kitchen_meals");
            std::set<QString> kinds;
            for (int y = 0; y < chart->height(); y += 6) {
                for (int x = 0; x < chart->width(); x += 6) {
                    const auto sheet = chart->sheet_at({x, y});
                    if (const QString kind = sheet && sheet->first.get_heads().size() == 2 ? "meal" : "food"; sheet && kinds.insert(kind).second) {
                        QVERIFY(save_tip(*chart, {x, y}, kind));
                    }
                }
            }
            page.open(user_data::reference_subject(user_data::reference_kind::vendor, static_cast<int>(user_data::vendor::hire)));
            settle();
            auto* card = child<card_grid>(page, "felyne_skills")->findChildren<info_card*>().front();
            QVERIFY(save_tip(*card, card->rect().center(), "skill"));
            for (const int quest : {60019, 60009}) {
                page.open(user_data::reference_subject(user_data::reference_kind::quest, quest));
                settle();
                QVERIFY(save(page, QString("quest-%1").arg(quest)));
            }
            click_reference_tab(page, 5);
            click_reference_row(page, "Rajang");
            settle();
            QVERIFY(save(page, "breaks"));
            page.open(shown_thing(*reference()->game->find_item("Farcaster")));
            settle();
            QVERIFY(save(page, "offer-sources"));
            for (const int width : {552, 1400}) {
                page.resize(width, 1000);
                for (const auto& [item, name] : {std::pair<std::string, QString>("Machalite Ore", "ore"), {"Honey", "honey"}, {"Dragonite Ore", "dragonite"}}) {
                    for (const std::string zone : {"SnwyMntains(Day)", "Frst&Hills(Day)"}) {
                        page.open(shown_thing(*reference()->game->find_item(item)));
                        Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called(zone)});
                        settle();
                        QVERIFY(save(page, QString("sought-%1-%2-%3").arg(name).arg(zone_called(zone)).arg(width)));
                    }
                }
                page.open(reference_book_of_game().subject_of_creature(11));
                Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")});
                settle();
                QVERIFY(save(page, QString("sought-rathalos-%1").arg(width)));
            }
            for (const int width : {552, 860, 1400}) {
                page.resize(width, 1100);
                const std::vector<user_data::reference_subject> many{{user_data::reference_kind::material, *reference()->game->find_item("Machalite Ore")}, {user_data::reference_kind::material, *reference()->game->find_item("Honey")}, reference_book_of_game().subject_of_creature(75)};
                Q_EMIT child<reference_panel>(page, "reference_panel")->sought_changed({user_data::reference_kind::zone, zone_called("SnwyMntains(Day)")}, many);
                settle();
                QVERIFY(save(page, QString("many-%1").arg(width)));
            }
            {
                page.open(shown_thing(*reference()->game->find_item("Honey")));
                Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")});
                settle();
                auto* map = child<zone_map>(page, "zone_map");
                page.resize(1850, 1200);
                settle();
                for (int step = 0; step < 3; step++) {
                    child<QToolButton>(page, "zoom_in")->click();
                }
                settle();
                QVERIFY(save(page, "near"));
                page.resize(552, 900);
                settle();
                QVERIFY(save(page, "near-552"));
                for (int step = 0; step < 3; step++) {
                    child<QToolButton>(page, "zoom_out")->click();
                }
                QVERIFY(save_tip(*map, map->sought_places().front().center().toPoint(), "point"));
                QVERIFY(save_tip(*map, map->place_of(map_layer::veggie_elder, 0)->center().toPoint(), "elder"));
            }
            page.resize(1400, 1400);
            for (const auto& [id, zone] : reference_book_of_game().get_zones()) {
                page.open(user_data::reference_subject(user_data::reference_kind::zone, id));
                if (id == 1) {
                    child<QCheckBox>(page, "zone_layer_1")->setChecked(true);
                    child<QCheckBox>(page, "zone_layer_2")->setChecked(true);
                }
                QCoreApplication::processEvents();
                QVERIFY(child<zone_map>(page, "zone_map")->grab().save(QDir(pictures).filePath(QString("map-%1-%2.png").arg(id).arg(dark ? "dark" : "light"))));
            }
            page.resize(1400, 900);
            child<QLineEdit>(page, "reference_find")->clear();
            for (const auto& [name, tab] : {std::pair<QString, int>("Machalite Ore", 0), {"Rathalos Mail", 2}, {"Buster Blade", 3}, {"Rathalos", 5}}) {
                click_reference_tab(page, tab);
                click_reference_row(page, name);
                QVERIFY(save(page, "wide-" + QString(name).remove(' ').toLower()));
            }
            // every kind in a large window, one rank chosen
            page.resize(1850, 1000);
            child<QComboBox>(page, "reference_rank")->setCurrentText("High rank");
            for (const auto& [name, tab] : {std::pair<QString, int>("Machalite Ore", 0), {"Guts Jewel", 1}, {"Rathalos Mail", 2}, {"Buster Blade", 3}, {"Rathalos", 5}, {"Congalala", 5}, {"Ash Lao-Shan Lung", 5}, {"Velociprey", 6}, {"SnwyMntains(Day)", 7}, {"Pokke Farm", 8}}) {
                click_reference_tab(page, tab);
                click_reference_row(page, name);
                if (tab == 7) {
                    child<QCheckBox>(page, "zone_layer_1")->setChecked(true);
                    child<QCheckBox>(page, "zone_layer_2")->setChecked(true);
                    auto* map = child<zone_map>(page, "zone_map");
                    QTest::mouseClick(map, Qt::LeftButton, {}, map->place_of(map_layer::gathering, reference_book_of_game().zone(zone_called(name.toStdString())).get_points().front().get_id())->center().toPoint());
                    QCoreApplication::processEvents();
                }
                QVERIFY(save(page, QString("large-%1-%2").arg(tab).arg(QString(name).remove(' ').toLower())));
            }
            page.open(user_data::reference_subject(user_data::reference_kind::quest, 2120));
            QCoreApplication::processEvents();
            QVERIFY(save(page, "large-4-quest"));
            {
                user_data::owned_records store = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3")));
                store.set_material("Firestone", 3);
                store.set_material("Machalite Ore", 27);
                store.set_decoration("Fierce Jewel", 2, 1);
                store.set_armor(1, "Fatalis Head Z", 3);
                store.set_weapon(false, "Ancient Blade", std::optional<std::optional<data_structures::bowgun_state>>(std::in_place));
            }
            owned_page full;
            open_owned_page(full, directory);
            for (const int width : {1000, 1400}) {
                full.resize(width, 700);
                full.show();
                for (int kind = 0; kind < 4; kind++) {
                    child<QTabWidget>(full, "owned_kinds")->setCurrentIndex(kind);
                    QVERIFY(save(full, QString("owned-%1-%2").arg(kind).arg(width)));
                }
            }
            QTemporaryDir fresh;
            owned_page empty;
            open_owned_page(empty, fresh);
            empty.resize(1000, 700);
            empty.show();
            QVERIFY(save(empty, "owned-empty"));
        }
    }
};

QTEST_MAIN(pictures)
#include "pictures.moc"
