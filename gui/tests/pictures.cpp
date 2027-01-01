//
#include "route_chain_view.h"
// Pictures of the cards, the window and its screens for a person to look at: SETSMITH_DB and SETSMITH_PICTURES, the folder to write to.
#include "route_chain_view.h"
//
#include "route_chain_view.h"

#include "route_chain_view.h"
#include "test_support.h"
#include "route_chain_view.h"

#include "route_chain_view.h"
#include "owned_state.h"
#include "route_chain_view.h"
#include "quick_fights.h"
#include "route_chain_view.h"
#include "quick_import.h"
#include "route_chain_view.h"

#include "route_chain_view.h"
#include <utility>
#include "route_chain_view.h"

#include "route_chain_view.h"
using namespace gui_test;
#include "route_chain_view.h"

#include "route_chain_view.h"
class pictures : public QObject {
#include "route_chain_view.h"
    Q_OBJECT
#include "route_chain_view.h"

#include "route_chain_view.h"
    const window_texts built_in;
#include "route_chain_view.h"

#include "route_chain_view.h"
    // Qt Test takes a function whose name ends in _data for the data of another one and never runs it
#include "route_chain_view.h"
private Q_SLOTS:
#include "route_chain_view.h"
    // the style the window program sets
#include "route_chain_view.h"
    void initTestCase() {
#include "route_chain_view.h"
        QApplication::setStyle(new contrast_style);
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    void card_pictures() {
#include "route_chain_view.h"
        const reference_search* found = reference();
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (found == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const auto torso_inc = std::ranges::find_if(found->sets, [](const data_structures::armor_set& set) { return set.has_torso_inc(); });
#include "route_chain_view.h"
        QVERIFY(torso_inc != found->sets.end());
#include "route_chain_view.h"
        const reference_search* attack = penalty_search();
#include "route_chain_view.h"
        const auto penalty = std::ranges::find_if(attack->sets, [&attack](const data_structures::armor_set& set) {
#include "route_chain_view.h"
            return !user_data::overview_of(set, attack->conditions.wanted_thresholds()).get_penalties().empty();
#include "route_chain_view.h"
        });
#include "route_chain_view.h"
        QVERIFY(penalty != attack->sets.end());
#include "route_chain_view.h"
        // the first helmet left out, so that the pictures show a struck name
#include "route_chain_view.h"
        exclusion_list exclusions;
#include "route_chain_view.h"
        exclusions.toggle(exclusion_kind::piece, found->sets.front().get_helmet()->get_name());
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            for (const auto& [name, search, set] : {std::tuple<QString, const reference_search*, const data_structures::armor_set*>("first", found, &found->sets.front()),
#include "route_chain_view.h"
                                                    {"torso", found, &*torso_inc}, {"penalty", attack, &*penalty}}) {
#include "route_chain_view.h"
                for (const bool open : {false, true}) {
#include "route_chain_view.h"
                    QWidget holder;
#include "route_chain_view.h"
                    holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
                    holder.setAutoFillBackground(true);
#include "route_chain_view.h"
                    holder.setStyleSheet(set_card::style_sheet());
#include "route_chain_view.h"
                    auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
                    layout->setContentsMargins(12, 12, 12, 12);
#include "route_chain_view.h"
                    auto* card = new found_card(*set, search->game, search->icons, search->conditions.wanted_thresholds(), "", search->conditions.is_blademaster(), search->conditions.is_male(), &exclusions);
#include "route_chain_view.h"
                    layout->addWidget(card);
#include "route_chain_view.h"
                    if (open) {
#include "route_chain_view.h"
                        card->toggle();
#include "route_chain_view.h"
                    }
#include "route_chain_view.h"
                    holder.resize(720, 10);
#include "route_chain_view.h"
                    holder.show();
#include "route_chain_view.h"
                    holder.resize(720, holder.sizeHint().height());
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                    const QString file = QString("%1-%2-%3.png").arg(name, open ? "open" : "folded", dark ? "dark" : "light");
#include "route_chain_view.h"
                    QVERIFY(holder.grab().save(QDir(pictures).filePath(file)));
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        // the cost of the sketch set with the By piece table: with nothing owned, with the second hunter of the save copy, who has much, the first, who has little,
#include "route_chain_view.h"
        // and with the highest money typed without a save
#include "route_chain_view.h"
        const std::optional<data_structures::armor_set> sketch = sketch_set();
#include "route_chain_view.h"
        QVERIFY(sketch.has_value());
#include "route_chain_view.h"
        const QString save = qEnvironmentVariable("SETSMITH_SAVE");
#include "route_chain_view.h"
        for (const auto& [kind, slot] :
#include "route_chain_view.h"
             {std::pair<QString, std::optional<int>>("nothing", std::nullopt), {"save", 1}, {"poor", 0}, {"typed", std::nullopt}}) {
#include "route_chain_view.h"
            const bool with_save = slot.has_value();
#include "route_chain_view.h"
            if (with_save && save.isEmpty()) {
#include "route_chain_view.h"
                continue;
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QTemporaryDir directory;
#include "route_chain_view.h"
            const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
#include "route_chain_view.h"
            if (kind == "typed") {
#include "route_chain_view.h"
                user_data::owned_records::open(file).set_money(save_game::HIGHEST_MONEY);
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            if (with_save) {
#include "route_chain_view.h"
                QTemporaryDir copy;
#include "route_chain_view.h"
                QVERIFY(QFile::copy(save, copy.filePath("MHP2NDG.BIN")));
#include "route_chain_view.h"
                user_data::owned_records::open(file).replace_owned(user_data::save_source(save.toStdString(), *slot, "", "2026-11-19T12:00:00Z"),
#include "route_chain_view.h"
                                                           owned_in_save(copy.filePath("MHP2NDG.BIN"), *slot));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            owned_state owned;
#include "route_chain_view.h"
            owned.set_file(file);
#include "route_chain_view.h"
            QCOMPARE(owned.get().get_materials().empty(), !with_save);
#include "route_chain_view.h"
            for (const bool dark : {false, true}) {
#include "route_chain_view.h"
                const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
                QWidget holder;
#include "route_chain_view.h"
                holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
                holder.setAutoFillBackground(true);
#include "route_chain_view.h"
                holder.setStyleSheet(set_card::style_sheet());
#include "route_chain_view.h"
                auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
                layout->setContentsMargins(12, 12, 12, 12);
#include "route_chain_view.h"
                set_card* card = sketch_card(*sketch, &exclusions, &owned).release();
#include "route_chain_view.h"
                layout->addWidget(card);
#include "route_chain_view.h"
                // more height than the card needs goes below it
#include "route_chain_view.h"
                layout->addStretch(1);
#include "route_chain_view.h"
                open_cost_table(*card);
#include "route_chain_view.h"
                holder.resize(980, 10);
#include "route_chain_view.h"
                holder.show();
#include "route_chain_view.h"
                // the wrapped materials need the height for this width
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                holder.resize(980, std::max(holder.sizeHint().height(), holder.heightForWidth(980)));
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                const QString name = QString("cost-%1-%2.png").arg(kind, dark ? "dark" : "light");
#include "route_chain_view.h"
                QVERIFY(holder.grab().save(QDir(pictures).filePath(name)));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        // the box over a material count of the cost and over a jewel count of the By piece table
#include "route_chain_view.h"
        QTemporaryDir count_directory;
#include "route_chain_view.h"
        own_the_sketch_start(count_directory);
#include "route_chain_view.h"
        owned_state counted;
#include "route_chain_view.h"
        counted.set_file(to_path(count_directory.filePath("user-data.sqlite3")));
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            QWidget holder;
#include "route_chain_view.h"
            holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
            holder.setAutoFillBackground(true);
#include "route_chain_view.h"
            holder.setStyleSheet(set_card::style_sheet());
#include "route_chain_view.h"
            auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
            layout->setContentsMargins(12, 12, 12, 12);
#include "route_chain_view.h"
            set_card* card = sketch_card(*sketch, &exclusions, &counted).release();
#include "route_chain_view.h"
            layout->addWidget(card);
#include "route_chain_view.h"
            layout->addStretch(1);
#include "route_chain_view.h"
            open_cost_table(*card);
#include "route_chain_view.h"
            // the counts of the cost before By piece go
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            holder.resize(980, 10);
#include "route_chain_view.h"
            holder.show();
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            holder.resize(980, std::max(holder.sizeHint().height(), holder.heightForWidth(980)));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            for (const auto& [name, item] : {std::pair<QString, QString>("material", "Firestone"), {"jewel", "Fierce Jewel"}}) {
#include "route_chain_view.h"
                have_label* count = count_label(*card, item);
#include "route_chain_view.h"
                QVERIFY(count != nullptr);
#include "route_chain_view.h"
                QSpinBox* box = open_count_box(*count);
#include "route_chain_view.h"
                QVERIFY(box != nullptr);
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("count-%1-%2.png").arg(name, dark ? "dark" : "light"))));
#include "route_chain_view.h"
                QTest::keyClick(box, Qt::Key_Escape);
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        // the open weapon section: the sketch weapon, a node that can only be had, a bowgun, the widest tree, an element with a status and a card without a weapon
#include "route_chain_view.h"
        owned_state nothing_owned;
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            for (const auto& [name, weapon, blademaster, node] :
#include "route_chain_view.h"
                 {std::tuple<QString, std::string, bool, std::string>("sketch", "Knockout Dragonsword", true, ""), {"have-only", "Knockout Dragonsword", true, "Red Dragonsword"},
#include "route_chain_view.h"
                  {"bowgun", "Bone Shooter", false, ""}, {"widest", "Violet Pincer", true, ""}, {"status", "Melting Wail+", true, ""}, {"drawn", "Ancient Blade", true, ""}, {"none", "", true, ""},
#include "route_chain_view.h"
                  {"ways", "Knockout Dragonsword", true, ""}, {"most-ways", "Grand Pincer", true, ""}, {"narrow-ways", "Grand Pincer", true, ""}}) {
#include "route_chain_view.h"
                QWidget holder;
#include "route_chain_view.h"
                holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
                holder.setAutoFillBackground(true);
#include "route_chain_view.h"
                holder.setStyleSheet(set_card::style_sheet());
#include "route_chain_view.h"
                auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
                layout->setContentsMargins(12, 12, 12, 12);
#include "route_chain_view.h"
                auto* card = new found_card(*sketch, reference()->game, reference()->icons, std::vector<std::string>{}, weapon, blademaster, true, &exclusions, &nothing_owned);
#include "route_chain_view.h"
                layout->addWidget(card);
#include "route_chain_view.h"
                layout->addStretch(1);
#include "route_chain_view.h"
                open_weapon_section(*card);
#include "route_chain_view.h"
                if (!node.empty()) {
#include "route_chain_view.h"
                    click_node(*card, node);
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                if (name.endsWith("ways")) {
#include "route_chain_view.h"
                    click_change_start(*card);
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                const int width = name == "narrow-ways" ? 620 : 980;
#include "route_chain_view.h"
                holder.resize(width, 10);
#include "route_chain_view.h"
                holder.show();
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                holder.resize(width, std::max(holder.sizeHint().height(), holder.heightForWidth(width)));
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("weapon-%1-%2.png").arg(name, dark ? "dark" : "light"))));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        // Choose Weapon of a long sword, dual blades with two attributes, a hunting horn, a bow and a bowgun, with skills for each
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            for (const auto& [name, weapon, blademaster] : {std::tuple<QString, std::string, bool>("sword", "Knockout Dragonsword", true), {"dual", "Melting Wail+", true}, {"horn", "Bone Horn", true},
#include "route_chain_view.h"
                                                            {"bow", "Blango Fur Bow I", false}, {"bowgun", "Rajang Barrage", false}}) {
#include "route_chain_view.h"
                const user_data::loaded_game& all = *reference()->game;
#include "route_chain_view.h"
                const std::vector<std::string> skills = blademaster ? std::vector<std::string>{"Attack Up (Medium)", "Sharpness +1", "Element Attack Up", "Reckless Abandon+1"}
#include "route_chain_view.h"
                                                                    : std::vector<std::string>{"Attack Up (Medium)", "Capacity Up", "PelletS/ScattrBow Up", "Reloading Speed +1"};
#include "route_chain_view.h"
                monster_state monster;
#include "route_chain_view.h"
                monster.set_monsters(all.get_monster_list());
#include "route_chain_view.h"
                monster.choose(name == "dual" ? std::nullopt : std::optional<std::string>("Rathian"));
#include "route_chain_view.h"
                monster.choose_close_coating(name == "bow");
#include "route_chain_view.h"
                auto* dialog = new weapon_dialog(reference()->game, reference()->icons, user_data::swap_weapons(all.get_weapons(), !blademaster, 0),
#include "route_chain_view.h"
                                                 all.get_data().thresholds_of_names(skills), user_data::owned_list({}, {}, {}, {}), {}, &monster, all.get_weapons().find(weapon).value().get_id(),
#include "route_chain_view.h"
                                                 name == "sword", nullptr);
#include "route_chain_view.h"
                dialog->setPalette(picture_palette(dark));
#include "route_chain_view.h"
                QSignalSpy counted(dialog->findChild<weapon_table_model*>(), &weapon_table_model::damage_shown);
#include "route_chain_view.h"
                dialog->show();
#include "route_chain_view.h"
                QVERIFY(counted.wait());
#include "route_chain_view.h"
                QVERIFY(dialog->grab().save(QDir(pictures).filePath(QString("choose-%1-%2.png").arg(name, dark ? "dark" : "light"))));
#include "route_chain_view.h"
                if (name == "dual") {
#include "route_chain_view.h"
                    // over the whole screen, the list is a window of its own
#include "route_chain_view.h"
                    auto* monsters = child<QComboBox>(*dialog, "monster");
#include "route_chain_view.h"
                    monsters->showPopup();
#include "route_chain_view.h"
                    QTRY_VERIFY(monsters->view()->isVisible());
#include "route_chain_view.h"
                    QTest::qWait(200);
#include "route_chain_view.h"
                    QVERIFY(dialog->screen()->grabWindow(0).save(QDir(pictures).filePath(QString("choose-monster-%1.png").arg(dark ? "dark" : "light"))));
#include "route_chain_view.h"
                    monsters->hidePopup();
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                dialog->close();
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        // the saved sets page with a goal not started, one begun and one done, an open goal card and Save set before and after
#include "route_chain_view.h"
        QTemporaryDir goal_directory;
#include "route_chain_view.h"
        const std::filesystem::path goal_file = to_path(goal_directory.filePath("user-data.sqlite3"));
#include "route_chain_view.h"
        own_the_sketch_start(goal_directory);
#include "route_chain_view.h"
        const user_data::loaded_game& game = *found->game;
#include "route_chain_view.h"
        const data_structures::armor_set& finished = found->sets.at(1);
#include "route_chain_view.h"
        {
#include "route_chain_view.h"
            user_data::owned_records owned_rows = user_data::owned_records::open(goal_file);
#include "route_chain_view.h"
            user_data::goal_records goal_rows = user_data::goal_records::open(goal_file);
#include "route_chain_view.h"
            for (const auto& piece : {finished.get_helmet(), finished.get_plate(), finished.get_gauntlets(), finished.get_waist(), finished.get_leggings()}) {
#include "route_chain_view.h"
                owned_rows.set_armor(std::to_underlying(piece->get_type()) + 1, piece->get_name(), 0);
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            std::map<std::string, int> jewels;
#include "route_chain_view.h"
            for (const auto& placed : {finished.get_equipped_decorations(), finished.get_plate_decorations()}) {
#include "route_chain_view.h"
                for (const auto& [id, count] : placed) {
#include "route_chain_view.h"
                    jewels[game.get_decoration_lookup().at(id).get_name()] += count;
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            for (const auto& [jewel, count] : jewels) {
#include "route_chain_view.h"
                owned_rows.set_decoration(jewel, count, 0);
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            const std::vector<std::string> wanted = found->conditions.wanted_thresholds();
#include "route_chain_view.h"
            const auto content_of = [&](const data_structures::armor_set& set, const bool blademaster, const std::string& weapon) {
#include "route_chain_view.h"
                return user_data::goal_content_of(set, blademaster, true, weapon, wanted, {}, game.get_data(), game.get_decoration_costs(), game.get_weapons());
#include "route_chain_view.h"
            };
#include "route_chain_view.h"
            const bool blademaster = found->conditions.is_blademaster();
#include "route_chain_view.h"
            (void) goal_rows.add_goal("2026-11-21T10:00:00Z", user_data::goal_name(wanted, finished.get_reached_thresholds()), content_of(finished, blademaster, ""));
#include "route_chain_view.h"
            (void) goal_rows.add_goal("2026-11-21T11:00:00Z", user_data::goal_name(wanted, found->sets.front().get_reached_thresholds()),
#include "route_chain_view.h"
                                  content_of(found->sets.front(), blademaster, blademaster ? "Knockout Dragonsword" : "Bone Shooter"));
#include "route_chain_view.h"
            (void) goal_rows.add_goal("2026-11-21T12:00:00Z", "Fatalis farm", content_of(*sketch, true, "Knockout Dragonsword"));
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        owned_state goal_owned;
#include "route_chain_view.h"
        goal_owned.set_file(goal_file);
#include "route_chain_view.h"
        goal_state goals;
#include "route_chain_view.h"
        goals.set_file(goal_file);
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const QString tone = dark ? "dark" : "light";
#include "route_chain_view.h"
            // the scroll area with its style sheet takes the palette of the application, as in window_pictures
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                QWidget holder;
#include "route_chain_view.h"
                holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
                holder.setAutoFillBackground(true);
#include "route_chain_view.h"
                auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
                layout->setContentsMargins(12, 12, 12, 12);
#include "route_chain_view.h"
                auto* page = new saved_sets_page(&goals, &goal_owned);
#include "route_chain_view.h"
                page->set_game(found->game, found->icons);
#include "route_chain_view.h"
                layout->addWidget(page);
#include "route_chain_view.h"
                holder.resize(980, 320);
#include "route_chain_view.h"
                holder.show();
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("goals-page-%1.png").arg(tone))));
#include "route_chain_view.h"
                page->cards().front()->toggle();
#include "route_chain_view.h"
                holder.resize(980, 1100);
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("goals-open-%1.png").arg(tone))));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QTemporaryDir save_directory;
#include "route_chain_view.h"
            goal_state fresh;
#include "route_chain_view.h"
            fresh.set_file(to_path(save_directory.filePath("user-data.sqlite3")));
#include "route_chain_view.h"
            QWidget holder;
#include "route_chain_view.h"
            holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
            holder.setAutoFillBackground(true);
#include "route_chain_view.h"
            holder.setStyleSheet(set_card::style_sheet());
#include "route_chain_view.h"
            auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
            layout->setContentsMargins(12, 12, 12, 12);
#include "route_chain_view.h"
            auto* card = new found_card(*sketch, found->game, found->icons, std::vector<std::string>{}, "Knockout Dragonsword", true, true, &exclusions, &nothing_owned, &fresh);
#include "route_chain_view.h"
            layout->addWidget(card);
#include "route_chain_view.h"
            layout->addStretch(1);
#include "route_chain_view.h"
            card->toggle();
#include "route_chain_view.h"
            holder.resize(980, 10);
#include "route_chain_view.h"
            holder.show();
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            holder.resize(980, holder.sizeHint().height());
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            const QWidget* header = card->findChild<QWidget*>("card_header");
#include "route_chain_view.h"
            const QRect top(0, 0, 980, card->mapTo(&holder, header->geometry().bottomLeft()).y() + 20);
#include "route_chain_view.h"
            QVERIFY(holder.grab(top).save(QDir(pictures).filePath(QString("save-set-%1.png").arg(tone))));
#include "route_chain_view.h"
            save_set(*card)->click();
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            QVERIFY(holder.grab(top).save(QDir(pictures).filePath(QString("saved-%1.png").arg(tone))));
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    void window_pictures() {
#include "route_chain_view.h"
        const reference_search* found = reference();
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (found == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const user_data::search_conditions conditions = players_conditions();
#include "route_chain_view.h"
        const QPalette before = QApplication::palette();
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            // as on a desktop, the palette is there before the window is built
#include "route_chain_view.h"
            QApplication::setPalette(picture_palette(dark));
#include "route_chain_view.h"
            QTemporaryDir directory;
#include "route_chain_view.h"
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
            main_window window(copied_game_data(directory), settings);
#include "route_chain_view.h"
            window.resize(1400, 900);
#include "route_chain_view.h"
            window.show();
#include "route_chain_view.h"
            window.start_search(conditions);
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
#include "route_chain_view.h"
            const QList<QFrame*> cards = window.findChildren<QFrame*>("set_card");
#include "route_chain_view.h"
            QVERIFY(!cards.isEmpty());
#include "route_chain_view.h"
            auto* first = dynamic_cast<set_card*>(cards.front());
#include "route_chain_view.h"
            QVERIFY(first != nullptr);
#include "route_chain_view.h"
            first->toggle();
#include "route_chain_view.h"
            QTest::mouseClick(diagram_node(window, "0"), Qt::LeftButton);
#include "route_chain_view.h"
            QVERIFY(diagram_node(window, "0")->property("selected").toBool());
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            bool saved = window.grab().save(QDir(pictures).filePath(dark ? "window-dark.png" : "window-light.png"));
#include "route_chain_view.h"
            child<QPushButton>(window, "weapon_button")->click();
#include "route_chain_view.h"
            auto* weapons = window.findChild<weapon_dialog*>();
#include "route_chain_view.h"
            QVERIFY(weapons != nullptr);
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = weapons->grab().save(QDir(pictures).filePath(dark ? "choose-search-dark.png" : "choose-search-light.png")) && saved;
#include "route_chain_view.h"
            weapons->close();
#include "route_chain_view.h"
            auto* groups = child<name_picker>(window, "skill_picker")->findChild<QComboBox*>("group_filter");
#include "route_chain_view.h"
            QVERIFY(groups != nullptr);
#include "route_chain_view.h"
            groups->setCurrentIndex(groups->findText("Bow"));
#include "route_chain_view.h"
            QVERIFY(groups->currentIndex() > 0);
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(QDir(pictures).filePath(dark ? "skills-bow-dark.png" : "skills-bow-light.png")) && saved;
#include "route_chain_view.h"
            groups->setCurrentIndex(0);
#include "route_chain_view.h"
            child<QPushButton>(window, "extra_button")->click();
#include "route_chain_view.h"
            wait_for_extra(window);
#include "route_chain_view.h"
            auto* list = child<QTreeWidget>(window, "extra_list");
#include "route_chain_view.h"
            QVERIFY(list->topLevelItemCount() > 0);
#include "route_chain_view.h"
            QVERIFY(!list->isColumnHidden(2));
#include "route_chain_view.h"
            list->expandItem(list->topLevelItem(0));
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(list->findChild<found_card*>() != nullptr, 60000);
#include "route_chain_view.h"
            // the layout settles after the card is shown
#include "route_chain_view.h"
            QTest::qWait(300);
#include "route_chain_view.h"
            saved = window.grab().save(QDir(pictures).filePath(dark ? "extra-dark.png" : "extra-light.png")) && saved;
#include "route_chain_view.h"
            // a row every branch reaches, in a narrow window
#include "route_chain_view.h"
            list->collapseItem(list->topLevelItem(0));
#include "route_chain_view.h"
            const QTreeWidgetItem* all = nullptr;
#include "route_chain_view.h"
            for (int row = 0; row < list->topLevelItemCount() && all == nullptr; row++) {
#include "route_chain_view.h"
                const QStringList counts = list->topLevelItem(row)->text(2).split(" of ");
#include "route_chain_view.h"
                all = counts.first() == counts.last() ? list->topLevelItem(row) : nullptr;
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QVERIFY(all != nullptr);
#include "route_chain_view.h"
            window.resize(1280, 800);
#include "route_chain_view.h"
            list->expandItem(all);
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(list->itemWidget(all->child(0), 0)->findChild<found_card*>() != nullptr, 60000);
#include "route_chain_view.h"
            QTest::qWait(300);
#include "route_chain_view.h"
            list->scrollToItem(all, QAbstractItemView::PositionAtTop);
#include "route_chain_view.h"
            saved = window.grab().save(QDir(pictures).filePath(dark ? "extra-narrow-dark.png" : "extra-narrow-light.png")) && saved;
#include "route_chain_view.h"
            window.resize(1400, 900);
#include "route_chain_view.h"
            if (const QString save = qEnvironmentVariable("SETSMITH_SAVE"); !save.isEmpty()) {
#include "route_chain_view.h"
                auto* owned = child<owned_page>(window, "owned_page");
#include "route_chain_view.h"
                child<QTabWidget>(window, "right_tabs")->setCurrentWidget(owned);
#include "route_chain_view.h"
                owned->choose_save(save);
#include "route_chain_view.h"
                owned->read_save();
#include "route_chain_view.h"
                auto* kinds = child<QTabWidget>(*owned, "owned_kinds");
#include "route_chain_view.h"
                for (const auto& [kind, name] : {std::pair{0, "materials"}, std::pair{1, "decorations"}, std::pair{2, "armor"}, std::pair{3, "weapons"}}) {
#include "route_chain_view.h"
                    kinds->setCurrentIndex(kind);
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                    saved = window.grab().save(QDir(pictures).filePath(QString("owned-%1-%2.png").arg(name, dark ? "dark" : "light"))) && saved;
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                // the third hunter of the save copy is a woman: her row, her armor and the form locked to her
#include "route_chain_view.h"
                auto* hunters = child<QComboBox>(*owned, "hunter");
#include "route_chain_view.h"
                hunters->setCurrentIndex(hunters->findData(2));
#include "route_chain_view.h"
                QVERIFY(hunters->currentIndex() >= 0);
#include "route_chain_view.h"
                owned->read_save();
#include "route_chain_view.h"
                kinds->setCurrentIndex(2);
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                saved = window.grab().save(QDir(pictures).filePath(QString("owned-female-%1.png").arg(dark ? "dark" : "light"))) && saved;
#include "route_chain_view.h"
                auto* money = child<QLabel>(*owned, "owned_money");
#include "route_chain_view.h"
                QTest::mouseClick(money, Qt::LeftButton);
#include "route_chain_view.h"
                auto* money_box = owned->findChild<QSpinBox*>("money_box");
#include "route_chain_view.h"
                QVERIFY(money_box != nullptr && money_box->isVisible());
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                saved = window.grab().save(QDir(pictures).filePath(QString("owned-money-edit-%1.png").arg(dark ? "dark" : "light"))) && saved;
#include "route_chain_view.h"
                QTest::keyClick(money_box, Qt::Key_Escape);
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                child<QPushButton>(*owned, "owned_reset")->click();
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                saved = window.grab().save(QDir(pictures).filePath(QString("owned-reset-%1.png").arg(dark ? "dark" : "light"))) && saved;
#include "route_chain_view.h"
                child<QPushButton>(*child<notice_bar>(*owned, "owned_notice"), "notice_action")->click();
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QApplication::setPalette(before);
#include "route_chain_view.h"
            QVERIFY(saved);
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    // the Limits box before and after a save told what the hunter can get
#include "route_chain_view.h"
    void reach_pictures() {
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("SETSMITH_PICTURES names no folder");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            for (const bool known : {false, true}) {
#include "route_chain_view.h"
                QTemporaryDir directory;
#include "route_chain_view.h"
                QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
                const app_files files = copied_game_data(directory);
#include "route_chain_view.h"
                if (known) {
#include "route_chain_view.h"
                    write_new_hunter(files);
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                main_window window(files, settings);
#include "route_chain_view.h"
                window.resize(1280, 820);
#include "route_chain_view.h"
                window.show();
#include "route_chain_view.h"
                child<QCheckBox>(window, "only_reachable")->setChecked(known);
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(window.grab().save(QDir(pictures).filePath(QString("reach-%1-%2.png").arg(known ? "known" : "unknown", dark ? "dark" : "light"))));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    // the tree of a weapon with a stage clicked, for a hunter who has one of its weapons and some pieces out of reach
#include "route_chain_view.h"
    void tree_pictures() {
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (reference() == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const std::optional<data_structures::armor_set> set = sketch_set();
#include "route_chain_view.h"
        QVERIFY(set.has_value());
#include "route_chain_view.h"
        QTemporaryDir directory;
#include "route_chain_view.h"
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
#include "route_chain_view.h"
        user_data::owned_records::open(file).replace_owned(
#include "route_chain_view.h"
            user_data::save_source("/saves/MHP2NDG.BIN", 0, "New", "2026-12-25T10:00:00Z"),
#include "route_chain_view.h"
            user_data::owned_list({{"Majestic Horn", 2}}, {}, {user_data::owned_armor(1, "Fatalis Head Z", 0)}, {user_data::owned_weapon(false, "Diablo Destroyer", std::nullopt)}, 90000,
#include "route_chain_view.h"
                                  search_logic::hunter_sex::male, user_data::hunter_progress({"Majestic Horn"}, 6)));
#include "route_chain_view.h"
        owned_state owned;
#include "route_chain_view.h"
        owned.set_file(file);
#include "route_chain_view.h"
        exclusion_list exclusions;
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            for (const auto& [name, weapon, node] : {std::tuple<QString, std::string, std::string>("open", "King Atillart Sword", ""), {"owned", "King Atillart Sword", "Diablo Destroyer"},
#include "route_chain_view.h"
                                                     {"first", "King Atillart Sword", "Sword of the Diablos"}, {"drawn", "Ancient Blade", ""}, {"wide", "Knockout Dragonsword", "Fire Dragonsword"}}) {
#include "route_chain_view.h"
                QWidget holder;
#include "route_chain_view.h"
                holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
                holder.setAutoFillBackground(true);
#include "route_chain_view.h"
                holder.setStyleSheet(set_card::style_sheet());
#include "route_chain_view.h"
                auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
                auto* card = new found_card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, weapon, true, true, &exclusions, &owned);
#include "route_chain_view.h"
                layout->addWidget(card);
#include "route_chain_view.h"
                auto* closed = new found_card(*set, reference()->game, reference()->icons, std::vector<std::string>{}, weapon, true, true, &exclusions, &owned);
#include "route_chain_view.h"
                layout->addWidget(closed);
#include "route_chain_view.h"
                layout->addStretch(1);
#include "route_chain_view.h"
                open_weapon_section(*card);
#include "route_chain_view.h"
                if (!node.empty()) {
#include "route_chain_view.h"
                    click_node(*card, node);
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                holder.resize(980, 10);
#include "route_chain_view.h"
                holder.show();
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                holder.resize(980, std::max(holder.sizeHint().height(), holder.heightForWidth(980)));
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(holder.grab().save(QDir(pictures).filePath(QString("tree-%1-%2.png").arg(name, dark ? "dark" : "light"))));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    // the tips of the key materials for a hunter who has had some of them, and By piece with its keys
#include "route_chain_view.h"
    void key_pictures() {
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (reference() == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const user_data::loaded_game& game = *reference()->game;
#include "route_chain_view.h"
        const user_data::owned_list owned({{"Hard Ticket", 1}}, {}, {}, {}, 1000, search_logic::hunter_sex::male,
#include "route_chain_view.h"
                                          user_data::hunter_progress({"Commendation G", "Dragonite Ore"}, 6));
#include "route_chain_view.h"
        const auto jewel = std::ranges::find_if(game.get_decoration_lookup(), [&game](const auto& entry) {
#include "route_chain_view.h"
            const auto& recipes = game.get_smithy().recipes_of({user_data::gear_kind::decoration, entry.first});
#include "route_chain_view.h"
            return !recipes.empty() && recipes.front().get_keys().size() == 2;
#include "route_chain_view.h"
        });
#include "route_chain_view.h"
        const auto weapon = [&game](const char* name) { return user_data::gear_ref(user_data::gear_kind::weapon, game.get_weapons().find(name)->get_id()); };
#include "route_chain_view.h"
        const std::vector<std::tuple<QString, shown_thing, QString>> tips = {
#include "route_chain_view.h"
            {"two-recipes", piece_ref("Comrade Piercing"), "Rarity 8"},
#include "route_chain_view.h"
            {"two-keys", piece_ref("Chrome Metal Boots"), ""},
#include "route_chain_view.h"
            {"jewel", user_data::gear_ref(user_data::gear_kind::decoration, jewel->first), "In box 2, on gear 1"},
#include "route_chain_view.h"
            {"always", piece_ref("Mafumofu Hood"), ""},
#include "route_chain_view.h"
            {"last-quest", weapon("Buster Blade G"), ""},
#include "route_chain_view.h"
            {"stone", item_id_of("Flat Ruststone"), ""},
#include "route_chain_view.h"
            {"drawn", weapon("Buster Sword"), ""},
#include "route_chain_view.h"
            {"material", item_id_of("Dragonite Ore"), ""},
#include "route_chain_view.h"
            {"long-list", 911, "Click to put back"},
#include "route_chain_view.h"
            {"combinations", 93, ""},
#include "route_chain_view.h"
            {"potion", 7, ""},
#include "route_chain_view.h"
            {"armor", piece_ref("Fatalis Hide Z"), ""},
#include "route_chain_view.h"
            {"blade", weapon("Agito"), ""},
#include "route_chain_view.h"
            {"gunlance", weapon("Average Hitter"), ""},
#include "route_chain_view.h"
            {"horn", weapon("Bone Horn"), ""},
#include "route_chain_view.h"
            {"bow", weapon("Dragonhead Harp III"), ""},
#include "route_chain_view.h"
            {"bowgun", weapon("Rajang Barrage"), ""},
#include "route_chain_view.h"
        };
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            const QString tone = dark ? "dark" : "light";
#include "route_chain_view.h"
            for (const auto& [name, thing, note] : tips) {
#include "route_chain_view.h"
                thing_tip tip(reference()->game, reference()->icons, thing, owned, note, QSize(1366, 768), nullptr);
#include "route_chain_view.h"
                tip.show();
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                // on a ground of the same tone, the corners are see-through
#include "route_chain_view.h"
                QPixmap picture(tip.size() + QSize(16, 16));
#include "route_chain_view.h"
                picture.fill(picture_palette(dark).color(QPalette::Base));
#include "route_chain_view.h"
                tip.render(&picture, QPoint(8, 8), QRegion(), QWidget::DrawChildren);
#include "route_chain_view.h"
                QVERIFY(picture.save(QDir(pictures).filePath(QString("tip-%1-%2.png").arg(name, tone))));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            const auto save = [&](tip_window& tip, const char* name) {
#include "route_chain_view.h"
                tip.show();
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QPixmap picture((tip.size() + QSize(16, 16)) * tip.devicePixelRatioF());
#include "route_chain_view.h"
                picture.setDevicePixelRatio(tip.devicePixelRatioF());
#include "route_chain_view.h"
                picture.fill(picture_palette(dark).color(QPalette::Base));
#include "route_chain_view.h"
                tip.render(&picture, QPoint(8, 8), QRegion(), QWidget::DrawChildren);
#include "route_chain_view.h"
                QVERIFY(picture.save(QDir(pictures).filePath(QString("tip-%1-%2.png").arg(name, tone))));
#include "route_chain_view.h"
            };
#include "route_chain_view.h"
            for (const auto& [name, file] : {std::pair("Teostra del Sol", "damage-blade"), {"Dragonhead Harp III", "damage-bow"}, {"Raven Heirloom", "damage-bowgun"},
#include "route_chain_view.h"
                                             {"Ukanlos Slicer", "damage-negative"}, {"Dragonbreaker G", "damage-hammer"}, {"Shish Kabob Stick", "damage-lance"},
#include "route_chain_view.h"
                                             {"Princess Rapier", "damage-sword-and-shield"}, {"Shooter's Barrel", "damage-light-bowgun"}, {"Melting Wail+", "damage-dual-blades"},
#include "route_chain_view.h"
                                             {"Phantom Mirage", "damage-long-sword"}, {"Bone Horn", "damage-hunting-horn"}, {"Average Hitter", "damage-gunlance"}}) {
#include "route_chain_view.h"
                const user_data::target& monster = game.monster_named("Rathian");
#include "route_chain_view.h"
                const shown_damage damage =
#include "route_chain_view.h"
                    damage_of(user_data::damage_with_skills(game.weapon_stats_of(game.get_weapons().find(name)->get_id()), {29}, {}, monster, game.get_moves(), true).get_with_skills(), monster)
#include "route_chain_view.h"
                        .of_weapon(game.get_weapons().find(name)->get_id());
#include "route_chain_view.h"
                damage_tip tip(damage, reference()->game.get(), reference()->icons, nullptr);
#include "route_chain_view.h"
                save(tip, file);
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            song_tip songs(*songs_of(game, game.get_weapons().find("Bone Horn")->get_id()), reference()->game.get(), reference()->icons, nullptr);
#include "route_chain_view.h"
            save(songs, "songs");
#include "route_chain_view.h"
            thing_tip pinned(reference()->game, reference()->icons, piece_ref("Chrome Metal Boots"), owned, QString(), QSize(1366, 768), nullptr);
#include "route_chain_view.h"
            pinned.pin();
#include "route_chain_view.h"
            save(pinned, "pinned");
#include "route_chain_view.h"
            plain_tip plain("Available after the search", nullptr);
#include "route_chain_view.h"
            save(plain, "plain");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    // a bowgun of the middle column of Owned while it is edited
#include "route_chain_view.h"
    void bowgun_editor_pictures() {
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (reference() == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            QTemporaryDir directory;
#include "route_chain_view.h"
            owned_page page;
#include "route_chain_view.h"
            open_owned_page(page, directory);
#include "route_chain_view.h"
            page.resize(1000, 500);
#include "route_chain_view.h"
            page.show();
#include "route_chain_view.h"
            QVERIFY(QTest::qWaitForWindowExposed(&page));
#include "route_chain_view.h"
            QWidget* editor = open_owned_editor(page, 3, "Rajang Barrage");
#include "route_chain_view.h"
            child<QSpinBox>(*editor, "owned_stage")->setValue(3);
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            QVERIFY(page.grab().save(QDir(pictures).filePath(QString("bowgun-editor-%1.png").arg(dark ? "dark" : "light"))));
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    // the window built in the light palette, then switched to dark and back, as a desktop does when its theme changes
#include "route_chain_view.h"
    void palette_switch_pictures() {
#include "route_chain_view.h"
        const reference_search* found = reference();
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (found == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const QPalette before = QApplication::palette();
#include "route_chain_view.h"
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
#include "route_chain_view.h"
        QApplication::setPalette(picture_palette(false));
#include "route_chain_view.h"
        QTemporaryDir directory;
#include "route_chain_view.h"
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
        main_window window(copied_game_data(directory), settings);
#include "route_chain_view.h"
        window.resize(1400, 900);
#include "route_chain_view.h"
        window.show();
#include "route_chain_view.h"
        window.start_search(players_conditions());
#include "route_chain_view.h"
        QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "save_button")->isEnabled(), 300000);
#include "route_chain_view.h"
        auto* first = dynamic_cast<set_card*>(window.findChildren<QFrame*>("set_card").front());
#include "route_chain_view.h"
        QVERIFY(first != nullptr);
#include "route_chain_view.h"
        first->toggle();
#include "route_chain_view.h"
        QTest::mouseClick(diagram_node(window, "0"), Qt::LeftButton);
#include "route_chain_view.h"
        bool saved = true;
#include "route_chain_view.h"
        for (const bool dark : {true, false}) {
#include "route_chain_view.h"
            QApplication::setPalette(picture_palette(dark));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(QDir(pictures).filePath(dark ? "window-switched-dark.png" : "window-switched-light.png")) && saved;
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        QVERIFY(saved);
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    // the histories of Skills and Leave out, the saved searches, Undo of a delete and the question before Open
#include "route_chain_view.h"
    // the strip and the grid in every state, at the usual width and in a small window
#include "route_chain_view.h"
    void fight_pictures() {
#include "route_chain_view.h"
        const reference_search* found = reference();
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (found == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const QPalette before = QApplication::palette();
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            QApplication::setPalette(picture_palette(dark));
#include "route_chain_view.h"
            const auto restore = qScopeGuard([before] { QApplication::setPalette(before); });
#include "route_chain_view.h"
            const auto save = [&pictures, dark](QWidget& shown, const QString& name) {
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                return shown.grab().save(QDir(pictures).filePath(name + (dark ? "-dark.png" : "-light.png")));
#include "route_chain_view.h"
            };
#include "route_chain_view.h"
            QTemporaryDir directory;
#include "route_chain_view.h"
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
            const app_files files = app_files::in(directory.filePath("data"));
#include "route_chain_view.h"
            test_support::copy_without_fights(to_path(qEnvironmentVariable("SETSMITH_DB")), files.get_game_data());
#include "route_chain_view.h"
            iso_file::of(directory.filePath("game.iso")).remember(settings);
#include "route_chain_view.h"
            // Hypnocatrice breaks, Rathian stands still
#include "route_chain_view.h"
            const auto held = std::make_shared<std::atomic<bool>>(true);
#include "route_chain_view.h"
            const auto no_iso = std::make_shared<std::atomic<bool>>(false);
#include "route_chain_view.h"
            const fight_source work = quick_fights(1ms, [held, no_iso](const std::string& monster, const int piece) {
#include "route_chain_view.h"
                if (*no_iso) {
#include "route_chain_view.h"
                    throw no_iso_error("no ISO");
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                if (monster == "Hypnocatrice") {
#include "route_chain_view.h"
                    throw std::runtime_error("an unknown instruction");
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                while (monster == "Rathian" && piece == 3 && *held) {
#include "route_chain_view.h"
                    std::this_thread::sleep_for(1ms);
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            });
#include "route_chain_view.h"
            main_window window(files, settings, nullptr, quick_import(), work);
#include "route_chain_view.h"
            const auto let_go = qScopeGuard([held] { *held = false; });
#include "route_chain_view.h"
            window.resize(1400, 900);
#include "route_chain_view.h"
            window.show();
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(label_text(window, "fight_line").contains("Rathian"), 60000);
#include "route_chain_view.h"
            QTRY_VERIFY(child<QProgressBar>(window, "fight_progress")->value() > 0);
#include "route_chain_view.h"
            bool saved = save(window, "fights-running");
#include "route_chain_view.h"
            auto* details = child<QPushButton>(window, "fight_details");
#include "route_chain_view.h"
            details->click();
#include "route_chain_view.h"
            saved = save(window, "fights-grid") && saved;
#include "route_chain_view.h"
            window.resize(1024, 640);
#include "route_chain_view.h"
            saved = save(window, "fights-grid-small") && saved;
#include "route_chain_view.h"
            window.resize(1400, 900);
#include "route_chain_view.h"
            window.findChild<owned_state*>()->get_monster()->choose("Rathian");
#include "route_chain_view.h"
            auto* weapons = new weapon_dialog(reference()->game, reference()->icons, user_data::swap_weapons(found->game->get_weapons(), false, 0), {}, user_data::owned_list({}, {}, {}, {}), {},
#include "route_chain_view.h"
                                  window.findChild<owned_state*>()->get_monster(), std::nullopt, true, nullptr);
#include "route_chain_view.h"
            weapons->show();
#include "route_chain_view.h"
            saved = save(*weapons, "fights-choose") && saved;
#include "route_chain_view.h"
            weapons->close();
#include "route_chain_view.h"
            auto* action = child<QPushButton>(window, "fight_action");
#include "route_chain_view.h"
            action->click();
#include "route_chain_view.h"
            *held = false;
#include "route_chain_view.h"
            QTest::qWait(300);
#include "route_chain_view.h"
            saved = save(window, "fights-paused") && saved;
#include "route_chain_view.h"
            action->click();
#include "route_chain_view.h"
            QTRY_COMPARE_WITH_TIMEOUT(action->text(), QString("Try Again"), 60000);
#include "route_chain_view.h"
            saved = save(window, "fights-failed") && saved;
#include "route_chain_view.h"
            *no_iso = true;
#include "route_chain_view.h"
            action->click();
#include "route_chain_view.h"
            QTRY_COMPARE(action->text(), QString("Choose ISO…"));
#include "route_chain_view.h"
            saved = save(window, "fights-no-iso") && saved;
#include "route_chain_view.h"
            QVERIFY(saved);
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    void history_pictures() {
#include "route_chain_view.h"
        const reference_search* found = reference();
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (found == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const QPalette before = QApplication::palette();
#include "route_chain_view.h"
        const std::vector<std::pair<QString, QPalette>> palettes = {{"light", picture_palette(false)}, {"dark", picture_palette(true)}, {"sweet", low_contrast_dark_palette()},
#include "route_chain_view.h"
                                                                   {"mixed", mixed_palette(true)}};
#include "route_chain_view.h"
        for (const auto& [tone, palette] : palettes) {
#include "route_chain_view.h"
            QApplication::setPalette(palette);
#include "route_chain_view.h"
            const auto restore = qScopeGuard([before] { QApplication::setPalette(before); });
#include "route_chain_view.h"
            const auto path = [&pictures, &tone](const QString& name) { return QDir(pictures).filePath(name + "-" + tone + ".png"); };
#include "route_chain_view.h"
            QTemporaryDir directory;
#include "route_chain_view.h"
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
            const app_files files = copied_game_data(directory);
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                user_data::saved_searches store = user_data::saved_searches::open(files.get_user_data());
#include "route_chain_view.h"
                (void) store.save("2026-11-26T18:30:00Z", "Sharp blademaster", players_conditions(), std::vector<user_data::saved_set>(3, sketch_saved()));
#include "route_chain_view.h"
                (void) store.save("2026-11-27T09:10:00Z", "Attack", attack_search(), {});
#include "route_chain_view.h"
                (void) store.save("2026-11-28T08:00:00Z", "Guts gunner", user_data::search_conditions({"Guts"}, false, true, 3, "", data_structures::exclusions(), 1000, 100),
#include "route_chain_view.h"
                                  {sketch_saved()});
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            main_window window(files, settings);
#include "route_chain_view.h"
            window.resize(1400, 900);
#include "route_chain_view.h"
            window.show();
#include "route_chain_view.h"
            QVERIFY(QTest::qWaitForWindowExposed(&window));
#include "route_chain_view.h"
            bool saved = true;
#include "route_chain_view.h"
            auto* form = child<search_form>(window, "search_form");
#include "route_chain_view.h"
            for (const char* skill : {"Attack Up (Medium)", "Guts", "Sharpness +1", "Sharp Sword", "Sharpening Skl Inc"}) {
#include "route_chain_view.h"
                form->add_skills({skill});
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            form->skills_history()->undo();
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            auto* undo = child<history_button>(*child<history_buttons>(window, "skills_history"), "history_undo");
#include "route_chain_view.h"
            // the splitter lays out the wider buttons a moment later
#include "route_chain_view.h"
            QTest::qWait(200);
#include "route_chain_view.h"
            saved = window.grab().save(path("skills-history")) && saved;
#include "route_chain_view.h"
            QTimer::singleShot(500, &window, [&saved, &window, &path, undo] {
#include "route_chain_view.h"
                auto* action = qobject_cast<QWidgetAction*>(undo->menu()->actions().value(0));
#include "route_chain_view.h"
                auto* list = action == nullptr ? nullptr : qobject_cast<QListWidget*>(action->defaultWidget());
#include "route_chain_view.h"
                if (list == nullptr || list->count() < 3) {
#include "route_chain_view.h"
                    saved = false;
#include "route_chain_view.h"
                    undo->menu()->hide();
#include "route_chain_view.h"
                    return;
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                // the pointer on the third row
#include "route_chain_view.h"
                Q_EMIT list->itemEntered(list->item(2));
#include "route_chain_view.h"
                saved = save_screen(window, undo->menu(), path("skills-undo-list")) && saved;
#include "route_chain_view.h"
                undo->menu()->hide();
#include "route_chain_view.h"
            });
#include "route_chain_view.h"
            undo->showMenu();
#include "route_chain_view.h"
            auto* tabs = child<QTabWidget>(window, "right_tabs");
#include "route_chain_view.h"
            tabs->setCurrentWidget(child<leave_out_page>(window, "leave_out_page"));
#include "route_chain_view.h"
            auto* exclusions = child<exclusion_list>(window, "exclusions");
#include "route_chain_view.h"
            const std::vector<std::string> pieces = exclusions->names(exclusion_kind::piece);
#include "route_chain_view.h"
            QVERIFY(pieces.size() >= 2);
#include "route_chain_view.h"
            exclusions->toggle(exclusion_kind::piece, pieces.at(0));
#include "route_chain_view.h"
            exclusions->toggle(exclusion_kind::piece, pieces.at(1));
#include "route_chain_view.h"
            exclusions->toggle(exclusion_kind::piece, pieces.at(0));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            // the corner takes the wider buttons a moment later
#include "route_chain_view.h"
            QTest::qWait(300);
#include "route_chain_view.h"
            saved = window.grab().save(path("leave-out-history")) && saved;
#include "route_chain_view.h"
            auto* page = child<saved_searches_page>(window, "saved_searches_page");
#include "route_chain_view.h"
            show_saved(window, "saved_searches_page");
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("saved-searches")) && saved;
#include "route_chain_view.h"
            page->cards().at(2)->toggle();
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("saved-search-open")) && saved;
#include "route_chain_view.h"
            page->cards().at(2)->toggle();
#include "route_chain_view.h"
            search_card* attack = page->cards().at(1);
#include "route_chain_view.h"
            attack->toggle();
#include "route_chain_view.h"
            child<QPushButton>(*attack, "search_delete")->click();
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            saved = window.grab().save(path("saved-search-deleted")) && saved;
#include "route_chain_view.h"
            // the form has skills of no saved search
#include "route_chain_view.h"
            click_open(window, 0);
#include "route_chain_view.h"
            auto* question = window.findChild<QMessageBox*>("open_question");
#include "route_chain_view.h"
            QVERIFY(question != nullptr);
#include "route_chain_view.h"
            QTRY_VERIFY(question->isVisible());
#include "route_chain_view.h"
            saved = save_screen(window, question, path("open-question")) && saved;
#include "route_chain_view.h"
            question->button(QMessageBox::Cancel)->click();
#include "route_chain_view.h"
            QTRY_VERIFY(question->isHidden());
#include "route_chain_view.h"
            while (!page->cards().empty()) {
#include "route_chain_view.h"
                search_card* card = page->cards().front();
#include "route_chain_view.h"
                card->toggle();
#include "route_chain_view.h"
                child<QPushButton>(*card, "search_delete")->click();
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            child<QToolButton>(*child<notice_bar>(window, "searches_undo"), "notice_close")->click();
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            saved = window.grab().save(path("saved-searches-empty")) && saved;
#include "route_chain_view.h"
            // two groups without a name, the second chosen to add to
#include "route_chain_view.h"
            const user_data::condition_group groups = user_data::with_group_added(user_data::with_group_added(user_data::condition_group::all_of({"Guts"}), {}), {});
#include "route_chain_view.h"
            (void) form->set_conditions(user_data::search_conditions(groups, true, true, 0, "", data_structures::exclusions(), 1000, 100));
#include "route_chain_view.h"
            diagram_node(*form->findChild<condition_diagram*>(), "1")->findChild<QToolButton*>("diagram_add")->click();
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            saved = form->grab().save(path("unnamed-groups")) && saved;
#include "route_chain_view.h"
            QVERIFY(saved);
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    // the screens window_pictures does not show: start, import, errors, Leave out, the saved sets, menus, About
#include "route_chain_view.h"
    void screen_pictures() {
#include "route_chain_view.h"
        const reference_search* found = reference();
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (found == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        const QString missing_iso = "/srv/FUComplete.iso";
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            const QString suffix = dark ? "-dark.png" : "-light.png";
#include "route_chain_view.h"
            const auto path = [&pictures, &suffix](const QString& name) { return QDir(pictures).filePath(name + suffix); };
#include "route_chain_view.h"
            bool saved = true;
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                QTemporaryDir directory;
#include "route_chain_view.h"
                QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
                main_window window(app_files::in(directory.filePath("data")), settings);
#include "route_chain_view.h"
                window.resize(1000, 600);
#include "route_chain_view.h"
                window.show();
#include "route_chain_view.h"
                QVERIFY(QTest::qWaitForWindowExposed(&window));
#include "route_chain_view.h"
                QCOMPARE(window.current_page(), QString("welcome"));
#include "route_chain_view.h"
                saved = window.grab().save(path("start-empty")) && saved;
#include "route_chain_view.h"
                window.start_import(missing_iso);
#include "route_chain_view.h"
                saved = window.grab().save(path("importing")) && saved;
#include "route_chain_view.h"
                QTRY_VERIFY_WITH_TIMEOUT(!notice_sentence(window, "welcome_notice").isEmpty(), 60000);
#include "route_chain_view.h"
                saved = window.grab().save(path("import-failed")) && saved;
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                QTemporaryDir directory;
#include "route_chain_view.h"
                QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
                const app_files files = app_files::in(directory.filePath("data"));
#include "route_chain_view.h"
                write_text(to_qstring(files.get_game_data()), "not a database");
#include "route_chain_view.h"
                main_window window(files, settings);
#include "route_chain_view.h"
                window.resize(1000, 600);
#include "route_chain_view.h"
                window.show();
#include "route_chain_view.h"
                QVERIFY(QTest::qWaitForWindowExposed(&window));
#include "route_chain_view.h"
                saved = window.grab().save(path("start-unreadable")) && saved;
#include "route_chain_view.h"
                child<QToolButton>(*shown_notice(window, "welcome_notice"), "notice_toggle")->click();
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                saved = window.grab().save(path("details-open")) && saved;
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                // the reason under a card whose set could not be saved
#include "route_chain_view.h"
                goal_state goals;
#include "route_chain_view.h"
                goals.set_file(std::filesystem::path("/nonexistent-setsmith/user-data.sqlite3"));
#include "route_chain_view.h"
                owned_state owned;
#include "route_chain_view.h"
                exclusion_list exclusions;
#include "route_chain_view.h"
                const std::optional<data_structures::armor_set> set = sketch_set();
#include "route_chain_view.h"
                QVERIFY(set.has_value());
#include "route_chain_view.h"
                QWidget holder;
#include "route_chain_view.h"
                holder.setPalette(picture_palette(dark));
#include "route_chain_view.h"
                holder.setAutoFillBackground(true);
#include "route_chain_view.h"
                holder.setStyleSheet(set_card::style_sheet());
#include "route_chain_view.h"
                auto* layout = new QVBoxLayout(&holder);
#include "route_chain_view.h"
                layout->setContentsMargins(12, 12, 12, 12);
#include "route_chain_view.h"
                auto* card = new found_card(*set, found->game, found->icons, {}, "Knockout Dragonsword", true, true, &exclusions, &owned, &goals);
#include "route_chain_view.h"
                layout->addWidget(card);
#include "route_chain_view.h"
                card->toggle();
#include "route_chain_view.h"
                holder.resize(720, 10);
#include "route_chain_view.h"
                holder.show();
#include "route_chain_view.h"
                save_set(*card)->click();
#include "route_chain_view.h"
                holder.resize(720, holder.sizeHint().height());
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                saved = holder.grab().save(path("card-not-saved")) && saved;
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QTemporaryDir directory;
#include "route_chain_view.h"
            QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
#include "route_chain_view.h"
            main_window window(copied_game_data(directory), settings);
#include "route_chain_view.h"
            window.resize(1400, 900);
#include "route_chain_view.h"
            window.show();
#include "route_chain_view.h"
            QVERIFY(QTest::qWaitForWindowExposed(&window));
#include "route_chain_view.h"
            saved = window.grab().save(path("search-start")) && saved;
#include "route_chain_view.h"
            auto* tabs = child<QTabWidget>(window, "right_tabs");
#include "route_chain_view.h"
            tabs->setCurrentWidget(child<extra_skills_page>(window, "extra_skills_page"));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("extra-empty")) && saved;
#include "route_chain_view.h"
            tabs->setCurrentWidget(child<owned_page>(window, "owned_page"));
#include "route_chain_view.h"
            child<QTabWidget>(window, "owned_kinds")->setCurrentIndex(2);
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("owned-empty")) && saved;
#include "route_chain_view.h"
            // Add… of armor, then found with a filter and two pieces ticked
#include "route_chain_view.h"
            child<QPushButton>(*child<QTabWidget>(window, "owned_kinds")->widget(2), "owned_add")->click();
#include "route_chain_view.h"
            auto* adding = child<QDialog>(window, "owned_add_dialog");
#include "route_chain_view.h"
            QVERIFY(QTest::qWaitForWindowExposed(adding));
#include "route_chain_view.h"
            QTest::qWait(300);
#include "route_chain_view.h"
            saved = adding->grab().save(path("owned-add")) && saved;
#include "route_chain_view.h"
            QTest::keyClicks(child<QLineEdit>(*adding, "filter"), "Rathalos");
#include "route_chain_view.h"
            tick_to_add(*adding, {"Rathalos Helm", "Rathalos Mail"});
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = adding->grab().save(path("owned-add-found")) && saved;
#include "route_chain_view.h"
            child<QPushButton>(*adding, "add_chosen")->click();
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            saved = window.grab().save(path("owned-added")) && saved;
#include "route_chain_view.h"
            child<QTabWidget>(window, "owned_kinds")->setCurrentIndex(0);
#include "route_chain_view.h"
            tabs->setCurrentIndex(0);
#include "route_chain_view.h"
            tabs->setCurrentWidget(child<leave_out_page>(window, "leave_out_page"));
#include "route_chain_view.h"
            auto* kinds = child<QTabWidget>(window, "leave_out_kinds");
#include "route_chain_view.h"
            for (int kind = 0; kind < kinds->count(); kind++) {
#include "route_chain_view.h"
                kinds->setCurrentIndex(kind);
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                saved = window.grab().save(path(QString("leave-out-%1").arg(kind))) && saved;
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            // nothing left out of decorations
#include "route_chain_view.h"
            kinds->setCurrentIndex(1);
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("left-out-empty")) && saved;
#include "route_chain_view.h"
            kinds->setCurrentIndex(0);
#include "route_chain_view.h"
            tabs->setCurrentIndex(0);
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                // a group of three with one skill, after Leave out: the form takes these exclusions
#include "route_chain_view.h"
                const user_data::condition_group three_of_one("A", 3, true, {user_data::condition_leaf("Attack Up (Large)")}, {});
#include "route_chain_view.h"
                const user_data::condition_group tree("", std::nullopt, true, {user_data::condition_leaf("Guts")}, {three_of_one});
#include "route_chain_view.h"
                (void) child<search_form>(window, "search_form")->set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                saved = window.grab().save(path("search-reason")) && saved;
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            // a weak cut runs long enough to show the running search
#include "route_chain_view.h"
            window.start_search(user_data::search_conditions({"Attack Up (Large)"}, true, true, 3, "", data_structures::exclusions(), 1000, 1000000));
#include "route_chain_view.h"
            QTest::qWait(1500);
#include "route_chain_view.h"
            saved = window.grab().save(path("searching")) && saved;
#include "route_chain_view.h"
            QElapsedTimer stopping;
#include "route_chain_view.h"
            stopping.start();
#include "route_chain_view.h"
            child<QPushButton>(window, "stop_button")->click();
#include "route_chain_view.h"
            saved = window.grab().save(path("stopping")) && saved;
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden(), 300000);
#include "route_chain_view.h"
            qInfo("stopping took %lld ms", stopping.elapsed());
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("stopped")) && saved;
#include "route_chain_view.h"
            window.start_search({{"Guts"}, true, true, 0, "", data_structures::exclusions({"Chain Helm", "Hunter's Cap", "Hunter's Helm", "Leather Helm", "Mafumofu Hood"}, {}, {}, 1, 1),
#include "route_chain_view.h"
                                 1000, 100});
#include "route_chain_view.h"
            QTRY_COMPARE_WITH_TIMEOUT(empty_title(window, "results_empty"), QString("No sets found"), 300000);
#include "route_chain_view.h"
            saved = window.grab().save(path("no-sets")) && saved;
#include "route_chain_view.h"
            window.start_search(players_conditions());
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(child<QPushButton>(window, "stop_button")->isHidden() && label_text(window, "results_state").isEmpty(), 300000);
#include "route_chain_view.h"
            child<QPushButton>(window, "save_button")->click();
#include "route_chain_view.h"
            const auto shown_card = [&window]() -> set_card* {
#include "route_chain_view.h"
                for (QFrame* card : window.findChildren<QFrame*>("set_card")) {
#include "route_chain_view.h"
                    if (card->isVisible()) {
#include "route_chain_view.h"
                        return dynamic_cast<set_card*>(card);
#include "route_chain_view.h"
                    }
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                return nullptr;
#include "route_chain_view.h"
            };
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(shown_card() != nullptr, 300000);
#include "route_chain_view.h"
            set_card* first = shown_card();
#include "route_chain_view.h"
            if (!first->is_open()) {
#include "route_chain_view.h"
                first->toggle();
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QVERIFY(save_set(*first)->isVisible());
#include "route_chain_view.h"
            save_set(*first)->click();
#include "route_chain_view.h"
            show_saved(window, "saved_sets_page");
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("saved-sets")) && saved;
#include "route_chain_view.h"
            tabs->setCurrentIndex(0);
#include "route_chain_view.h"
            window.start_import(missing_iso);
#include "route_chain_view.h"
            QTRY_VERIFY_WITH_TIMEOUT(window.current_page() == "search", 60000);
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            saved = window.grab().save(path("import-failed-with-data")) && saved;
#include "route_chain_view.h"
            window.activateWindow();
#include "route_chain_view.h"
            for (QAction* action : window.menuBar()->actions()) {
#include "route_chain_view.h"
                QMenu* menu = action->menu();
#include "route_chain_view.h"
                window.menuBar()->setActiveAction(action);
#include "route_chain_view.h"
                QTRY_VERIFY(menu->isVisible());
#include "route_chain_view.h"
                const QString name = "menu-" + action->text().remove('&').toLower();
#include "route_chain_view.h"
                saved = save_screen(window, menu, path(name)) && saved;
#include "route_chain_view.h"
                menu->hide();
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QAction* about = nullptr;
#include "route_chain_view.h"
            for (QAction* action : window.menuBar()->actions()) {
#include "route_chain_view.h"
                for (QAction* item : action->menu()->actions()) {
#include "route_chain_view.h"
                    if (item->text() == "About MH Setsmith") {
#include "route_chain_view.h"
                        about = item;
#include "route_chain_view.h"
                    }
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QVERIFY(about != nullptr);
#include "route_chain_view.h"
            QTimer::singleShot(500, &window, [this, &saved, &window, &path] {
#include "route_chain_view.h"
                QWidget* box = QApplication::activeModalWidget();
#include "route_chain_view.h"
                if (box == nullptr) {
#include "route_chain_view.h"
                    saved = false;
#include "route_chain_view.h"
                    return;
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                saved = save_screen(window, box, path("about")) && saved;
#include "route_chain_view.h"
                box->close();
#include "route_chain_view.h"
            });
#include "route_chain_view.h"
            about->trigger();
#include "route_chain_view.h"
            QVERIFY(saved);
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"

#include "route_chain_view.h"
    void reference_pictures() {
#include "route_chain_view.h"
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
#include "route_chain_view.h"
        if (reference() == nullptr || pictures.isEmpty()) {
#include "route_chain_view.h"
            QSKIP("needs SETSMITH_DB and SETSMITH_PICTURES");
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
        for (const bool dark : {false, true}) {
#include "route_chain_view.h"
            const auto palette = picture_palette_scope(dark);
#include "route_chain_view.h"
            const auto save = [&](QWidget& widget, const QString& name) {
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                return widget.grab().save(QDir(pictures).filePath(QString("reference-%1-%2.png").arg(name, dark ? "dark" : "light")));
#include "route_chain_view.h"
            };
#include "route_chain_view.h"
            reference_page page;
#include "route_chain_view.h"
            open_reference_page(page);
#include "route_chain_view.h"
            click_reference_tab(page, 4);
#include "route_chain_view.h"
            QVERIFY(save(page, "quests"));
#include "route_chain_view.h"
            for (const auto& [name, tab, search] : {std::tuple<QString, int, QString>("Iron Ore", 0, ""), {"Guts Jewel", 1, ""}, {"Rathalos Mail", 2, ""}, {"Buster Blade", 3, ""}, {"Bone Blade", 3, ""}, {"Azure Ogre Sword", 3, ""}, {"Bone Katana \"Wolf\"", 3, ""}, {"Rathalos Plate", 0, "rathalos"}, {"Rathalos Plate", 0, ""}, {"Hvy Armor Sphere", 0, ""}, {"The Carnivorous Leader", 4, ""}, {"A Horde of Congalalas", 4, ""}, {"Eliminate the Rathalos!", 4, "rathalos"}, {"Rathalos", 5, ""}, {"Fatalis", 5, ""}, {"Velociprey", 6, ""}, {"Rathalos", 5, "rathalos"}}) {
#include "route_chain_view.h"
                click_reference_tab(page, tab);
#include "route_chain_view.h"
                child<QLineEdit>(page, "reference_find")->setText(search);
#include "route_chain_view.h"
                click_reference_row(page, name);
#include "route_chain_view.h"
                QVERIFY(save(page, QString(name).remove(' ').toLower() + (search.isEmpty() ? "" : "-found")));
#include "route_chain_view.h"
                if (name == "Bone Blade") {
#include "route_chain_view.h"
                    QVERIFY(save(*child<weapon_tree_view>(page, "weapon_tree"), "whole-tree"));
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            child<QLineEdit>(page, "reference_find")->setText("xyzzy");
#include "route_chain_view.h"
            QVERIFY(save(page, "nothing"));
#include "route_chain_view.h"

#include "route_chain_view.h"
            QTemporaryDir directory;
#include "route_chain_view.h"
            owned_page owned;
#include "route_chain_view.h"
            open_owned_page(owned, directory);
#include "route_chain_view.h"
            owned.show();
#include "route_chain_view.h"
            child<QPushButton>(*child<QTabWidget>(owned, "owned_kinds")->widget(0), "owned_add")->click();
#include "route_chain_view.h"
            auto* dialog = child<QDialog>(owned, "owned_add_dialog");
#include "route_chain_view.h"
            auto* names = child<QListWidget>(*dialog, "names");
#include "route_chain_view.h"
            for (const int row : {1, 3}) {
#include "route_chain_view.h"
                QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, names->visualItemRect(names->item(row)).center());
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QVERIFY(save(*dialog, "add-materials"));
#include "route_chain_view.h"
            dialog->reject();
#include "route_chain_view.h"

#include "route_chain_view.h"
            child<QLineEdit>(page, "reference_find")->clear();
#include "route_chain_view.h"
            page.resize(552, 700);
#include "route_chain_view.h"
            for (const auto& [name, tab] : {std::pair<QString, int>("Ice Crystal", 0), {"Rathalos Mail", 2}, {"Buster Blade", 3}, {"The Carnivorous Leader", 4}, {"Rathalos", 5}}) {
#include "route_chain_view.h"
                click_reference_tab(page, tab);
#include "route_chain_view.h"
                click_reference_row(page, name);
#include "route_chain_view.h"
                QVERIFY(save(page, "narrow-" + QString(name).remove(' ').toLower()));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            for (const auto& [name, width] : {std::pair<QString, int>("Frst&Hills(Day)", 1400), {"SnwyMntains(Day)", 1000}, {"Desert(Day)", 552}, {"Tower 2", 1400}, {"Arena", 1400}}) {
#include "route_chain_view.h"
                page.resize(width, 1600);
#include "route_chain_view.h"
                click_reference_tab(page, 7);
#include "route_chain_view.h"
                click_reference_row(page, name);
#include "route_chain_view.h"
                auto* map = child<zone_map>(page, "zone_map");
#include "route_chain_view.h"
                if (map->shown_marks() > 0) {
#include "route_chain_view.h"
                    QTest::mouseClick(map, Qt::LeftButton, {}, map->place_of(map_layer::gathering, reference_book_of_game().zone(zone_called(name.toStdString())).get_points().front().get_id())->center().toPoint());
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                QVERIFY(save(page, "zone-" + QString(name).remove(' ').remove('&').toLower()));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            // the ways of the monsters
#include "route_chain_view.h"
            const user_data::reference_book book = reference_book_of_game();
#include "route_chain_view.h"
            for (const auto& [zone, monsters] : {std::pair<QString, std::vector<int>>("SnwyMntains(Day)", {15}), {"Frst&Hills(Day)", {11, 49, 1}}, {"Desert(Day)", {75}}, {"Jungle(Night)", {1}}, {"Tower 2", {}}}) {
#include "route_chain_view.h"
                page.resize(1100, 1100);
#include "route_chain_view.h"
                for (const int monster : monsters) {
#include "route_chain_view.h"
                    page.open(book.subject_of_creature(monster));
#include "route_chain_view.h"
                    Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called(zone.toStdString())});
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                    QVERIFY(save(page, QString("route-%1-%2").arg(monster).arg(QString(zone).remove(' ').remove('&').remove('(').remove(')').toLower())));
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            for (const int width : {552, 1100}) {
#include "route_chain_view.h"
                page.resize(width, 4400);
#include "route_chain_view.h"
                for (const int monster : {1, 49}) {
#include "route_chain_view.h"
                    page.open(book.subject_of_creature(monster));
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                    QVERIFY(save(page, QString("route-monster-%1-%2").arg(monster).arg(width)));
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.open(book.subject_of_creature(49));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            for (const int step : {1, 2}) {
#include "route_chain_view.h"
                child<QToolButton>(*page.findChildren<route_chain_view*>("route_chain").front(), "zoom_in")->click();
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                QVERIFY(save(*child<QWidget>(page, "route_cards"), QString("route-chain-nearer-%1").arg(step)));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.resize(1100, 1500);
#include "route_chain_view.h"
            for (const auto& [id, quest] : book.get_quests()) {
#include "route_chain_view.h"
                if (id == 101 || id == 1201 || id == 2234) {
#include "route_chain_view.h"
                    page.open(user_data::reference_subject(user_data::reference_kind::quest, id));
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                    QVERIFY(save(page, QString("route-quest-%1").arg(id)));
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            for (const int width : {552, 1400}) {
#include "route_chain_view.h"
                page.resize(width, 1100);
#include "route_chain_view.h"
                for (const user_data::vendor seller : user_data::VENDORS) {
#include "route_chain_view.h"
                    page.open(user_data::reference_subject(user_data::reference_kind::vendor, static_cast<int>(seller)));
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                    QVERIFY(save(page, QString("vendor-%1-%2").arg(static_cast<int>(seller)).arg(width)));
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.open(shown_thing(*reference()->game->find_item("Armor Sphere")));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            QVERIFY(save(page, "vendor-sources"));
#include "route_chain_view.h"
            page.open(shown_thing(*reference()->game->find_item("Paralysis Jewel")));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            QVERIFY(save(page, "decoration-sources"));
#include "route_chain_view.h"
            page.resize(552, 1100);
#include "route_chain_view.h"
            page.open(shown_thing(*reference()->game->find_item("Armor Stone")));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            QVERIFY(save(page, "vendor-sources-552"));
#include "route_chain_view.h"
            page.set_cleared({287});
#include "route_chain_view.h"
            for (const int width : {552, 1000, 1400}) {
#include "route_chain_view.h"
                page.resize(width, 900);
#include "route_chain_view.h"
                page.open(user_data::reference_subject(user_data::reference_kind::quest, 10104));
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                QVERIFY(save(page, QString("quest-10104-%1").arg(width)));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.set_cleared({});
#include "route_chain_view.h"
            for (const int width : {552, 1400}) {
#include "route_chain_view.h"
                page.resize(width, 1100);
#include "route_chain_view.h"
                page.open(user_data::reference_subject(user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")));
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(save(*child<link_table>(page, "veggie_trades"), QString("veggie-%1").arg(width)));
#include "route_chain_view.h"
                page.open(user_data::reference_subject(user_data::reference_kind::quest, 3009));
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(save(page, QString("quest-3009-%1").arg(width)));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            window_tips tips(&page);
#include "route_chain_view.h"
            tips.set_game(reference()->game, reference()->icons);
#include "route_chain_view.h"
            const auto save_tip = [&](QWidget& over, const QPoint& at, const QString& name) {
#include "route_chain_view.h"
                return !tip_at(over, at).isEmpty() && save(*shown_tip(), "tip-" + name);
#include "route_chain_view.h"
            };
#include "route_chain_view.h"
            page.open(user_data::reference_subject(user_data::reference_kind::vendor, static_cast<int>(user_data::vendor::kitchen)));
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            auto* chart = child<meal_chart>(page, "kitchen_meals");
#include "route_chain_view.h"
            std::set<QString> kinds;
#include "route_chain_view.h"
            for (int y = 0; y < chart->height(); y += 6) {
#include "route_chain_view.h"
                for (int x = 0; x < chart->width(); x += 6) {
#include "route_chain_view.h"
                    const auto sheet = chart->sheet_at({x, y});
#include "route_chain_view.h"
                    if (const QString kind = sheet && sheet->first.get_heads().size() == 2 ? "meal" : "food"; sheet && kinds.insert(kind).second) {
#include "route_chain_view.h"
                        QVERIFY(save_tip(*chart, {x, y}, kind));
#include "route_chain_view.h"
                    }
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.open(user_data::reference_subject(user_data::reference_kind::vendor, static_cast<int>(user_data::vendor::hire)));
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            auto* card = child<card_grid>(page, "felyne_skills")->findChildren<info_card*>().front();
#include "route_chain_view.h"
            QVERIFY(save_tip(*card, card->rect().center(), "skill"));
#include "route_chain_view.h"
            for (const int quest : {60019, 60009}) {
#include "route_chain_view.h"
                page.open(user_data::reference_subject(user_data::reference_kind::quest, quest));
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                QVERIFY(save(page, QString("quest-%1").arg(quest)));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            click_reference_tab(page, 5);
#include "route_chain_view.h"
            click_reference_row(page, "Rajang");
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            QVERIFY(save(page, "breaks"));
#include "route_chain_view.h"
            page.open(shown_thing(*reference()->game->find_item("Farcaster")));
#include "route_chain_view.h"
            settle();
#include "route_chain_view.h"
            QVERIFY(save(page, "offer-sources"));
#include "route_chain_view.h"
            for (const int width : {552, 1400}) {
#include "route_chain_view.h"
                page.resize(width, 1000);
#include "route_chain_view.h"
                for (const auto& [item, name] : {std::pair<std::string, QString>("Machalite Ore", "ore"), {"Honey", "honey"}, {"Dragonite Ore", "dragonite"}}) {
#include "route_chain_view.h"
                    for (const std::string zone : {"SnwyMntains(Day)", "Frst&Hills(Day)"}) {
#include "route_chain_view.h"
                        page.open(shown_thing(*reference()->game->find_item(item)));
#include "route_chain_view.h"
                        Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called(zone)});
#include "route_chain_view.h"
                        settle();
#include "route_chain_view.h"
                        QVERIFY(save(page, QString("sought-%1-%2-%3").arg(name).arg(zone_called(zone)).arg(width)));
#include "route_chain_view.h"
                    }
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                page.open(reference_book_of_game().subject_of_creature(11));
#include "route_chain_view.h"
                Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")});
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                QVERIFY(save(page, QString("sought-rathalos-%1").arg(width)));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            for (const int width : {552, 860, 1400}) {
#include "route_chain_view.h"
                page.resize(width, 1100);
#include "route_chain_view.h"
                const std::vector<user_data::reference_subject> many{{user_data::reference_kind::material, *reference()->game->find_item("Machalite Ore")}, {user_data::reference_kind::material, *reference()->game->find_item("Honey")}, reference_book_of_game().subject_of_creature(75)};
#include "route_chain_view.h"
                Q_EMIT child<reference_panel>(page, "reference_panel")->sought_changed({user_data::reference_kind::zone, zone_called("SnwyMntains(Day)")}, many);
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                QVERIFY(save(page, QString("many-%1").arg(width)));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                page.open(shown_thing(*reference()->game->find_item("Honey")));
#include "route_chain_view.h"
                Q_EMIT child<reference_panel>(page, "reference_panel")->link_clicked({user_data::reference_kind::zone, zone_called("Frst&Hills(Day)")});
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                auto* map = child<zone_map>(page, "zone_map");
#include "route_chain_view.h"
                page.resize(1850, 1200);
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                for (int step = 0; step < 3; step++) {
#include "route_chain_view.h"
                    child<QToolButton>(page, "zoom_in")->click();
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                QVERIFY(save(page, "near"));
#include "route_chain_view.h"
                page.resize(552, 900);
#include "route_chain_view.h"
                settle();
#include "route_chain_view.h"
                QVERIFY(save(page, "near-552"));
#include "route_chain_view.h"
                for (int step = 0; step < 3; step++) {
#include "route_chain_view.h"
                    child<QToolButton>(page, "zoom_out")->click();
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                QVERIFY(save_tip(*map, map->sought_places().front().center().toPoint(), "point"));
#include "route_chain_view.h"
                QVERIFY(save_tip(*map, map->place_of(map_layer::veggie_elder, 0)->center().toPoint(), "elder"));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.resize(1400, 1400);
#include "route_chain_view.h"
            for (const auto& [id, zone] : reference_book_of_game().get_zones()) {
#include "route_chain_view.h"
                page.open(user_data::reference_subject(user_data::reference_kind::zone, id));
#include "route_chain_view.h"
                if (id == 1) {
#include "route_chain_view.h"
                    child<QCheckBox>(page, "zone_layer_1")->setChecked(true);
#include "route_chain_view.h"
                    child<QCheckBox>(page, "zone_layer_2")->setChecked(true);
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                QCoreApplication::processEvents();
#include "route_chain_view.h"
                QVERIFY(child<zone_map>(page, "zone_map")->grab().save(QDir(pictures).filePath(QString("map-%1-%2.png").arg(id).arg(dark ? "dark" : "light"))));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.resize(1400, 900);
#include "route_chain_view.h"
            child<QLineEdit>(page, "reference_find")->clear();
#include "route_chain_view.h"
            for (const auto& [name, tab] : {std::pair<QString, int>("Machalite Ore", 0), {"Rathalos Mail", 2}, {"Buster Blade", 3}, {"Rathalos", 5}}) {
#include "route_chain_view.h"
                click_reference_tab(page, tab);
#include "route_chain_view.h"
                click_reference_row(page, name);
#include "route_chain_view.h"
                QVERIFY(save(page, "wide-" + QString(name).remove(' ').toLower()));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            // every kind in a large window, one rank chosen
#include "route_chain_view.h"
            page.resize(1850, 1000);
#include "route_chain_view.h"
            child<QComboBox>(page, "reference_rank")->setCurrentText("High rank");
#include "route_chain_view.h"
            for (const auto& [name, tab] : {std::pair<QString, int>("Machalite Ore", 0), {"Guts Jewel", 1}, {"Rathalos Mail", 2}, {"Buster Blade", 3}, {"Rathalos", 5}, {"Congalala", 5}, {"Ash Lao-Shan Lung", 5}, {"Velociprey", 6}, {"SnwyMntains(Day)", 7}, {"Pokke Farm", 8}}) {
#include "route_chain_view.h"
                click_reference_tab(page, tab);
#include "route_chain_view.h"
                click_reference_row(page, name);
#include "route_chain_view.h"
                if (tab == 7) {
#include "route_chain_view.h"
                    child<QCheckBox>(page, "zone_layer_1")->setChecked(true);
#include "route_chain_view.h"
                    child<QCheckBox>(page, "zone_layer_2")->setChecked(true);
#include "route_chain_view.h"
                    auto* map = child<zone_map>(page, "zone_map");
#include "route_chain_view.h"
                    QTest::mouseClick(map, Qt::LeftButton, {}, map->place_of(map_layer::gathering, reference_book_of_game().zone(zone_called(name.toStdString())).get_points().front().get_id())->center().toPoint());
#include "route_chain_view.h"
                    QCoreApplication::processEvents();
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
                QVERIFY(save(page, QString("large-%1-%2").arg(tab).arg(QString(name).remove(' ').toLower())));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            page.open(user_data::reference_subject(user_data::reference_kind::quest, 2120));
#include "route_chain_view.h"
            QCoreApplication::processEvents();
#include "route_chain_view.h"
            QVERIFY(save(page, "large-4-quest"));
#include "route_chain_view.h"
            {
#include "route_chain_view.h"
                user_data::owned_records store = user_data::owned_records::open(to_path(directory.filePath("user-data.sqlite3")));
#include "route_chain_view.h"
                store.set_material("Firestone", 3);
#include "route_chain_view.h"
                store.set_material("Machalite Ore", 27);
#include "route_chain_view.h"
                store.set_decoration("Fierce Jewel", 2, 1);
#include "route_chain_view.h"
                store.set_armor(1, "Fatalis Head Z", 3);
#include "route_chain_view.h"
                store.set_weapon(false, "Ancient Blade", std::optional<std::optional<data_structures::bowgun_state>>(std::in_place));
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            owned_page full;
#include "route_chain_view.h"
            open_owned_page(full, directory);
#include "route_chain_view.h"
            for (const int width : {1000, 1400}) {
#include "route_chain_view.h"
                full.resize(width, 700);
#include "route_chain_view.h"
                full.show();
#include "route_chain_view.h"
                for (int kind = 0; kind < 4; kind++) {
#include "route_chain_view.h"
                    child<QTabWidget>(full, "owned_kinds")->setCurrentIndex(kind);
#include "route_chain_view.h"
                    QVERIFY(save(full, QString("owned-%1-%2").arg(kind).arg(width)));
#include "route_chain_view.h"
                }
#include "route_chain_view.h"
            }
#include "route_chain_view.h"
            QTemporaryDir fresh;
#include "route_chain_view.h"
            owned_page empty;
#include "route_chain_view.h"
            open_owned_page(empty, fresh);
#include "route_chain_view.h"
            empty.resize(1000, 700);
#include "route_chain_view.h"
            empty.show();
#include "route_chain_view.h"
            QVERIFY(save(empty, "owned-empty"));
#include "route_chain_view.h"
        }
#include "route_chain_view.h"
    }
#include "route_chain_view.h"
};
#include "route_chain_view.h"

#include "route_chain_view.h"
QTEST_MAIN(pictures)
#include "route_chain_view.h"
#include "pictures.moc"
#include "route_chain_view.h"
