//
// The window tests that need no game data.
//

#include <system_error>

#include <QStringDecoder>

#include "chain_places.h"
#include "cost_text.h"
#include "desktop_palette.h"
#include "notices/limits_line.h"
#include "fight_words.h"
#include "notices/progress_line.h"
#include "notices/text_of.h"
#include "program_icon.h"
#include "save_game/save_error.h"
#include "search_card.h"
#include "table_order.h"
#include "user_data/newer_file_error.h"
#include "test_support.h"
#include "way_words.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

using namespace gui_test;

namespace {
    // counts the times it was asked to set its colours again
    class counting_widget : public QWidget, public recolourable {
    public:
        int refreshed = 0;

        explicit counting_widget(QWidget* parent) : QWidget(parent) {
        }

        void refresh_colours() override {
            refreshed++;
        }
    };

    // the one set the made-up game finds for Attack Up (Small)
    struct made_up_found {
        QTemporaryDir directory;
        std::shared_ptr<const user_data::loaded_game> game;
        std::vector<data_structures::armor_set> sets;
        std::vector<std::string> wanted;
    };

    std::unique_ptr<made_up_found> made_up_search() {
        auto found = std::make_unique<made_up_found>();
        const std::filesystem::path file = to_path(found->directory.filePath("game.sqlite3"));
        test_support::write_made_up_game(file);
        found->game = std::make_shared<const user_data::loaded_game>(user_data::loaded_game::load(file));
        const user_data::search_conditions conditions({"Attack Up (Small)"}, false, true, 0, "", data_structures::exclusions(), 1000, 100);
        user_data::live_results live(100);
        found->sets = user_data::run_search(conditions, *found->game, live).get_sets();
        found->wanted = conditions.wanted_thresholds();
        return found;
    }

    found_card* add_made_up_card(card_column& column, const made_up_found& found, exclusion_list* exclusions) {
        auto* card = new found_card(found.sets.at(0), found.game, std::make_shared<const game_icons>(found.game->get_icons()), found.wanted, "", false, true, exclusions,
                                    nullptr, nullptr, std::vector<std::string>(), &column);
        column.layout()->addWidget(card);
        return card;
    }

    // a column of cards as a page has it, with open made-up cards
    std::unique_ptr<card_column> made_up_column(const made_up_found& found, exclusion_list* exclusions, const int count) {
        auto column = std::make_unique<card_column>();
        auto* layout = new QVBoxLayout(column.get());
        layout->setAlignment(Qt::AlignTop);
        for (int at = 0; at < count; at++) {
            add_made_up_card(*column, found, exclusions)->toggle();
        }
        return column;
    }

    QImage picture_of(QWidget& widget) {
        widget.resize(700, 900);
        QCoreApplication::processEvents();
        return widget.grab().toImage();
    }
}

class gui_tests : public QObject {
    Q_OBJECT

    const window_texts built_in;

    // Qt Test takes a function whose name ends in _data for the data of another one and never runs it
private Q_SLOTS:
    void clicks_order_a_table() {
        using keys = std::vector<sort_key>;
        table_order order;
        // one click after the other: this way, the other way, as it was
        order.click("High", true, false);
        QCOMPARE(order.get_keys(), keys({{"High", true}}));
        order.click("High", true, false);
        QCOMPARE(order.get_keys(), keys({{"High", false}}));
        order.click("High", true, false);
        QVERIFY(order.get_keys().empty());
        // the further ones come after it and turn in their place
        order.click("High", true, true);
        order.click("Low", true, true);
        order.click("Item", false, true);
        order.click("High", true, true);
        QCOMPARE(order.get_keys(), keys({{"High", false}, {"Low", true}, {"Item", false}}));
        order.click("High", true, true);
        QCOMPARE(order.get_keys(), keys({{"Low", true}, {"Item", false}}));
        // alone again
        order.click("Low", true, false);
        QCOMPARE(order.get_keys(), keys({{"Low", true}}));
    }

    void spread_keeps_icons_apart() {
        const QRectF frame(0, 0, 480, 480);
        std::vector<QRectF> wanted(10, QRectF(100, 100, 18, 18));
        wanted.emplace_back(300, 300, 26, 26);
        wanted.emplace_back(310, 305, 18, 18);
        const std::vector<QRectF> placed = spread(wanted, frame);
        QCOMPARE(placed.size(), wanted.size());
        for (std::size_t one = 0; one < placed.size(); one++) {
            QCOMPARE(placed[one].size(), wanted[one].size());
            for (std::size_t other = 0; other < one; other++) {
                QVERIFY(!placed[one].intersects(placed[other]));
            }
            // none goes farther than ten icons need
            QVERIFY(QLineF(placed[one].center(), wanted[one].center()).length() < 60);
        }
        // the first of a place and one that is alone stay
        QCOMPARE(placed[0], wanted[0]);
        QCOMPARE(placed[10], wanted[10]);
        QVERIFY(spread(wanted, frame) == placed);
    }

    void spread_stays_inside() {
        const QRectF frame(0, 0, 160, 160);
        std::vector<QRectF> wanted;
        for (const QPointF& corner : {QPointF(-10, -10), QPointF(155, -3), QPointF(158, 158), QPointF(-20, 400)}) {
            for (int number = 0; number < 5; number++) {
                wanted.emplace_back(corner, QSizeF(18, 18));
            }
        }
        const std::vector<QRectF> placed = spread(wanted, frame);
        for (std::size_t one = 0; one < placed.size(); one++) {
            QVERIFY(frame.contains(placed[one]));
            for (std::size_t other = 0; other < one; other++) {
                QVERIFY(!placed[one].intersects(placed[other]));
            }
        }
        // more than there is room for
        for (const QRectF& one : spread(std::vector<QRectF>(200, QRectF(0, 0, 18, 18)), frame)) {
            QVERIFY(frame.contains(one));
        }
        QVERIFY(spread({}, frame).empty());
    }

    void layout_puts_a_group_beside_its_children() {
        using kind = diagram_place::kind;
        const std::vector<diagram_place> expected = {
            {kind::group, {}, 0, 0, 0}, {kind::leaf, {}, 0, 1, 0}, {kind::group, {0}, 0, 1, 1}, {kind::leaf, {0}, 0, 2, 1}, {kind::leaf, {0}, 1, 2, 2},
            {kind::group, {1}, 0, 1, 3}, {kind::leaf, {1}, 0, 2, 3}, {kind::add_group, {}, 0, 1, 4},
        };
        QVERIFY(layout_of(sample_tree()) == expected);
        // an empty group takes a row of its own
        const std::vector<diagram_place> empty = layout_of(user_data::with_group_added(user_data::condition_group::all_of({}), {}));
        QVERIFY(empty == std::vector<diagram_place>({{kind::group, {}, 0, 0, 0}, {kind::group, {0}, 0, 1, 0}, {kind::add_group, {}, 0, 1, 1}}));
    }

    void tip_stands_right_of_the_cursor() {
        const QRect screen(100, 50, 1366, 768);
        const QSize size(300, 200);
        QCOMPARE(tip_window::place(QPoint(500, 300), size, screen), QPoint(516, 300));
        // no room on the right, or below
        QCOMPARE(tip_window::place(QPoint(1400, 300), size, screen), QPoint(1084, 300));
        QCOMPARE(tip_window::place(QPoint(500, 800), size, screen), QPoint(516, 618));
        // the last place that fits, and one more
        QCOMPARE(tip_window::place(QPoint(1150, 300), size, screen).x(), 1166);
        QCOMPARE(tip_window::place(QPoint(1151, 300), size, screen).x(), 835);
    }

    static std::vector<user_data::damage_part> made_up_damage() {
        using enum user_data::damage_source;
        return {{attack, 1400}, {sharpness, 340}, {critical_hits, -175}, {element, 2125}};
    }

    void damage_tip_tells_every_part() {
        const damage_tip plain(shown_damage(made_up_damage(), "About"), nullptr, game_icons::none(), nullptr);
        QCOMPARE(plain.text_lines(), QStringList({"Simulated DPM 3690", "About", "Attack | 1400", "Sharpness | +340", "Critical hits | −175", "Element | +2125"}));
        const damage_tip whole(shown_damage({{user_data::damage_source::ammo, 300, "Pierce S Lv1", 60}}, "About", "Head", "Shot → Shot", {"Reloaded ×10", "Bounces off"}), nullptr, game_icons::none(), nullptr);
        QCOMPARE(whole.text_lines(), QStringList({"Simulated DPM 300", "About", "Head", "Shot → Shot", "Pierce S Lv1 | ×60 | 300", "Reloaded ×10", "Bounces off"}));
        // what was shot only for its status has no number
        using enum user_data::damage_source;
        const damage_tip coated(shown_damage({{arrows, 200}, {coatings, 0, "Paralysis Coating", 12}, {coatings, 60, "Power Coating", 50}, {sleep, 9}}, "About"), nullptr, game_icons::none(), nullptr);
        QCOMPARE(coated.text_lines(), QStringList({"Simulated DPM 269", "About", "Arrows | 200", "Paralysis Coating | ×12", "Power Coating | ×50 | +60", "Sleeping monster | +9"}));
        QCOMPARE(coated.findChildren<QLabel*>("damage_amount").size(), 3);
    }

    void songs_tell_their_notes() {
        const shown_songs songs({Qt::white, Qt::blue, Qt::red}, {{"Movement Speed Up", {Qt::white, Qt::white}}, {"Attack Up [Lo]", {Qt::white, Qt::red}}});
        const song_tip tip(songs, nullptr, game_icons::none(), nullptr);
        QCOMPARE(tip.text_lines(), QStringList({"Songs", "Movement Speed Up | #ffffff #ffffff", "Attack Up [Lo] | #ffffff #ff0000"}));
        QVERIFY(tip.can_pin());
        QCOMPARE(tip.findChildren<notes_label*>().size(), 2);
    }

    // a made-up note with a black left edge, the rest takes the colour, whole pixels at both ratios
    void notes_are_the_note_of_the_game() {
        std::string pixels;
        for (int at = 0; at < 12 * 16; at++) {
            pixels += at % 12 == 0 ? std::string("\x00\x00\x00\xff", 4) : std::string("\xff\xff\xff\xff", 4);
        }
        const game_icons icons({user_data::icon_image("note", 16, 12, 16, pixels)});
        const std::vector<QColor> notes = {Qt::white, Qt::blue, Qt::red};
        const QSize size = notes_size(notes.size());
        for (const int ratio : {1, 2}) {
            QImage image(size * ratio, QImage::Format_ARGB32_Premultiplied);
            image.setDevicePixelRatio(ratio);
            image.fill(Qt::green);
            QPainter painter(&image);
            draw_notes(painter, QRect(QPoint(), size), notes, icons);
            painter.end();
            for (std::size_t at = 0; at < notes.size(); at++) {
                const QRect place(notes_size(at + 1).width() - 12, 0, 12, 16);
                QCOMPARE(image.pixelColor(place.topLeft() * ratio), QColor(Qt::black));
                QCOMPARE(image.pixelColor((place.left() + 1) * ratio, place.top()), notes.at(at));
                QCOMPARE(image.pixelColor((place.right() + 1) * ratio - 1, (place.bottom() + 1) * ratio - 1), notes.at(at));
            }
            QCOMPARE(image.pixelColor(12 * ratio, 0), QColor(Qt::green));
        }
        QCOMPARE(notes_size(0).width(), 0);
        QCOMPARE(notes_size(3).height(), 16);
    }

    static QString chain(const std::vector<std::string>& moves) {
        return chain_text(moves).replace(QChar::Nbsp, ' ');
    }

    void chain_tells_repeats_once() {
        QCOMPARE(chain({}), QString());
        QCOMPARE(chain({"Charged Slash III", "Side Slash"}), QString("Charged Slash III → Side Slash"));
        QCOMPARE(chain({"Thrust", "Thrust", "Last Thrust", "Hop"}), QString("Thrust ×2 → Last Thrust → Hop"));
        QCOMPARE(chain({"Demon Mode", "First", "Spin", "Rush", "First", "Spin", "Rush", "First"}), QString("Demon Mode → (First → Spin → Rush) ×2 → First"));
        QCOMPARE(chain({"Thrust", "Thrust", "Last Thrust", "Shell", "Thrust", "Thrust", "Last Thrust", "Shell", "Thrust", "Thrust", "Last Thrust", "Hop", "Reload"}),
                 QString("(Thrust ×2 → Last Thrust → Shell) ×2 → Thrust ×2 → Last Thrust → Hop → Reload"));
        QCOMPARE(chain({"Pound", "Pound", "Pound", "Pound"}), QString("Pound ×4"));
        // only the arrows let the line wrap
        QCOMPARE(chain_text({"Side Slash", "Upswing"}).count(' '), 2);
    }

    static shown_damage told(const user_data::damage_split& split, const std::vector<std::string>& moves, const int sharpenings, const bool bounces, const int recitals,
                             const std::vector<user_data::fired_shots>& shots = {}, const int reloads = 0) {
        const user_data::target two_parts("Rathian", {{100, 100, 100, 0, 0, 0, 0, 0}, {50, 50, 50, 0, 0, 0, 0, 0}}, std::nullopt);
        return damage_of({split, moves, 1, sharpenings, bounces, recitals, shots, reloads}, two_parts);
    }

    void damage_tells_how_it_is_done() {
        user_data::damage_split blade;
        blade.add(user_data::damage_source::attack, 100);
        const shown_damage plain = told(blade, {"Pound"}, 0, false, 0);
        QCOMPARE(plain.get_about(), QString("5 min of attacks on Rathian"));
        // the monster of the tests has no names for its parts
        QCOMPARE(plain.get_part(), QString("Part 2"));
        const user_data::target named = user_data::target("Rathian", {{100, 100, 100, 0, 0, 0, 0, 0}, {50, 50, 50, 0, 0, 0, 0, 0}}, std::nullopt).with_body_parts({user_data::body_part::head, user_data::body_part::front_legs});
        QCOMPARE(damage_of({blade, {}, 1, 0, false}, named).get_part(), QString("Front legs"));
        QCOMPARE(plain.get_chain(), QString("Pound"));
        QVERIFY(plain.get_notes().isEmpty());
        QCOMPARE(told(blade, {"Pound"}, 3, true, 0).get_notes(), QStringList({"Sharpened ×3", "Bounces off"}));
        // one part, nothing to choose
        QVERIFY(damage_of({blade, {}, 0, 0, false}, user_data::target::none()).get_part().isEmpty());
        user_data::damage_split horn = blade;
        horn.add(user_data::damage_source::songs, 20);
        QCOMPARE(told(horn, {"Pound"}, 1, false, 2).get_notes(), QStringList({"Sharpened ×1", "Songs played again ×2"}));
        QCOMPARE(told(horn, {"Pound"}, 0, false, 0).get_notes(), QStringList({"Songs played once"}));

        QCOMPARE(told(blade, {}, 0, false, 0, {{"Pierce S Lv1", 0, 60, blade}}, 12).get_notes(), QStringList({"Reloaded ×12"}));
        QVERIFY(told(blade, {}, 0, false, 0, {{"Pierce S Lv1", 0, 60, blade}}, 12).get_chain().isEmpty());
        user_data::damage_split bow;
        bow.add(user_data::damage_source::arrows, 100);
        const shown_damage arrows = told(bow, {}, 0, false, 0, {{"Poison Coating", 1, 14, bow}, {"Power Coating", 1, 50, bow}, {"", 2, 112.6, bow}, {"", 0, 0.2, bow}});
        QCOMPARE(QString(arrows.get_chain()).replace(QChar::Nbsp, ' '), QString("Charge 2 with Poison Coating ×14 → Charge 2 with Power Coating ×50 → Charge 3 ×113"));
    }

    static shown_damage after_fight(const double seconds, const std::array<int, user_data::status_count>& counts, const double enraged, const double monsters, const double lost = 0) {
        user_data::damage_split blade;
        blade.add(user_data::damage_source::attack, 100);
        const user_data::damage_result result(blade, {}, 0, 2, false);
        return damage_of(result.with_course({seconds * 30, {}, 100, 0, 0, counts, enraged, monsters, lost}), user_data::target("Rathian", {{100, 100, 100, 0, 0, 0, 0, 0}}, std::nullopt));
    }

    void damage_tells_what_happened_to_the_monster() {
        QCOMPARE(after_fight(300, {2, 3, 1}, 0.376, 4.9).get_notes(),
                 QStringList({"Sharpened ×2", "Paralysed ×2", "Stunned ×3", "Asleep ×1", "Enraged 38% of the time", "Slain ×4"}));
        QCOMPARE(after_fight(300, {}, 0, 0).get_notes(), QStringList({"Sharpened ×2"}));
        // not a whole one, and too short to tell
        QCOMPARE(after_fight(300, {0, 1, 0}, 0.004, 0.99).get_notes(), QStringList({"Sharpened ×2", "Stunned ×1"}));
        QCOMPARE(after_fight(300, {}, 0.005, 1).get_notes(), QStringList({"Sharpened ×2", "Enraged 1% of the time", "Slain ×1"}));
        QCOMPARE(after_fight(300, {}, 0.376, 1, 0.214).get_notes(), QStringList({"Sharpened ×2", "Enraged 38% of the time", "Dodging or blocking 21% of the time", "Slain ×1"}));
        QCOMPARE(after_fight(300, {}, 0, 0, 0.004).get_notes(), QStringList({"Sharpened ×2"}));
    }

    void damage_tells_how_long_the_fight_is() {
        const auto about = [](const double seconds) { return after_fight(seconds, {}, 0, 0).get_about(); };
        QCOMPARE(about(300), QString("5 min of attacks on Rathian"));
        QCOMPARE(about(500.4), QString("8 min 20 s of attacks on Rathian"));
        QCOMPARE(about(359.7), QString("6 min of attacks on Rathian"));
        QCOMPARE(about(3000), QString("50 min of attacks on Rathian"));
        QCOMPARE(damage_header(user_data::target::none()), QString("Damage per minute, no monster chosen"));
        QCOMPARE(damage_of(user_data::damage_result({}, {}, 0, 0, false), user_data::target::none(), true).get_about(), QString("5 min of attacks at 40% of your health, no monster chosen"));
    }

    void pinned_tip_moves_and_closes() {
        QWidget window;
        window.show();
        QPointer<damage_tip> tip = new damage_tip(shown_damage(made_up_damage(), "About"), nullptr, game_icons::none(), &window);
        tip->move(200, 150);
        tip->show();
        auto* pin = tip->findChild<QAbstractButton*>("tip_pin");
        auto* close = tip->findChild<QAbstractButton*>("tip_close");
        const auto drag = [&](const QPoint& way) {
            QTest::mousePress(tip, Qt::LeftButton, Qt::NoModifier, QPoint(5, 40));
            QMouseEvent move(QEvent::MouseMove, QPointF(5, 40) + way, tip->mapToGlobal(QPointF(5, 40) + way), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(tip, &move);
            QTest::mouseRelease(tip, Qt::LeftButton, Qt::NoModifier, QPoint(5, 40));
        };
        auto* key = tip->findChild<QWidget*>("tip_key");
        QVERIFY(!pin->isVisible() && key->isVisible() && close->isHidden() && !tip->is_pinned());
        // the last line tells of the key too
        auto* hint = tip->findChild<QLabel*>("tip_hint");
        QVERIFY(hint != nullptr && hint->isVisible());
        QCOMPARE(hint->text(), QString("Hold Alt to keep open"));
        for (const QLabel* each : tip->findChildren<QLabel*>()) {
            QVERIFY(each == hint || each->mapTo(tip, QPoint(0, each->height())).y() <= hint->mapTo(tip, QPoint()).y());
        }
        const QSize before = tip->size();
        tip->hold(true);
        QVERIFY(pin->isVisible() && !key->isVisible());
        QCOMPARE(tip->size(), before);
        // it does not move before it is pinned
        drag(QPoint(40, 25));
        QCOMPARE(tip->pos(), QPoint(200, 150));
        QTest::mouseClick(pin, Qt::LeftButton);
        QVERIFY(tip->is_pinned() && tip->isVisible() && !pin->isVisible() && !key->isVisible() && !hint->isVisible() && close->isVisible());
        QCOMPARE(tip->pos(), QPoint(200, 150));
        // behind other programs together with its window
        QCOMPARE(tip->windowType(), Qt::Tool);
        // places tell of themselves only while their window is active
        QVERIFY(tip->windowFlags().testFlag(Qt::WindowDoesNotAcceptFocus));
        drag(QPoint(40, 25));
        QCOMPARE(tip->pos(), QPoint(240, 175));
        // let go, another button does not take it along
        QMouseEvent after(QEvent::MouseMove, QPointF(90, 90), tip->mapToGlobal(QPointF(90, 90)), Qt::NoButton, Qt::RightButton, Qt::NoModifier);
        QApplication::sendEvent(tip, &after);
        QCOMPARE(tip->pos(), QPoint(240, 175));
        QTest::mouseClick(close, Qt::LeftButton);
        QVERIFY(tip->isHidden());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(tip.isNull());
    }

    void plain_tip_has_no_pin() {
        plain_tip tip("One\nTwo", nullptr);
        QCOMPARE(tip.text_lines(), QStringList({"One", "Two"}));
        QVERIFY(!tip.can_pin() && tip.findChildren<QAbstractButton*>().isEmpty());
        QVERIFY(tip.windowFlags().testFlag(Qt::WindowTransparentForInput));
        // a long text breaks
        QVERIFY(plain_tip(QString("word ").repeated(100), nullptr).sizeHint().width() < 520);
    }

    // the money is green when it pays for the set, red when it does not, without a tone when it pays only the known part of the price
    // as many columns as fit, each as wide as its widest item
    void flow_layout_fills_columns() {
        QWidget area;
        auto* flow = new flow_layout(10, &area, flow_layout::order::by_columns);
        QList<QWidget*> items;
        for (const int width : {50, 80, 40, 70, 30, 60, 20}) {
            auto* item = new QWidget(&area);
            item->setFixedSize(width, 20);
            flow->addWidget(item);
            items.append(item);
        }
        const auto places = [&](const int width) {
            area.resize(width, flow->heightForWidth(width));
            flow->setGeometry(area.rect());
            QList<QPoint> out;
            for (const QWidget* item : items) {
                out << item->pos();
            }
            return out;
        };
        // down the first column, then the next; 80 + 70 + 20 and two gaps
        const QList<QPoint> three = {{0, 0}, {0, 30}, {0, 60}, {90, 0}, {90, 30}, {90, 60}, {170, 0}};
        QCOMPARE(places(190), three);
        QCOMPARE(flow->heightForWidth(190), 80);
        // one point less takes a fourth row, columns of 80 and 60
        const QList<QPoint> two = {{0, 0}, {0, 30}, {0, 60}, {0, 90}, {90, 0}, {90, 30}, {90, 60}};
        QCOMPARE(places(189), two);
        QCOMPARE(places(10).last(), QPoint(0, 180));
        QCOMPARE(flow->heightForWidth(flow->sizeHint().width()), 20);
        // a hidden item takes no place in the columns
        items.at(1)->hide();
        QCOMPARE(places(1000).at(2), QPoint(60, 0));
    }

    void money_tone_compares_with_the_cost() {
        QCOMPARE(money_tone(1000, 1000, false), QString("good"));
        QCOMPARE(money_tone(999, 1000, false), QString("bad"));
        QCOMPARE(money_tone(9999999, 1000, true), QString());
        QCOMPARE(money_tone(999, 1000, true), QString("bad"));
    }

    // a dotted line under the count says it can be changed, the rest reads as plain text
    void have_label_marks_only_the_count() {
        for (const auto& [prefix, text] : {std::pair<QString, QString>("Firestone ", "Firestone 12/18"), {"", "12/18"}}) {
            have_label count(text, prefix, 12, 18, 0);
            QLabel plain(text);
            const QSize size(count.sizeHint().width() + 20, count.sizeHint().height() + 6);
            count.resize(size);
            plain.resize(size);
            const QImage marked = count.grab().toImage().convertToFormat(QImage::Format_ARGB32);
            const QImage unmarked = plain.grab().toImage().convertToFormat(QImage::Format_ARGB32);
            QCOMPARE(marked.size(), unmarked.size());
            const QFontMetrics metrics = count.fontMetrics();
            const int start = metrics.horizontalAdvance(prefix);
            const int end = start + metrics.horizontalAdvance("12");
            int changed = 0;
            for (int y = 0; y < marked.height(); y++) {
                for (int x = 0; x < marked.width(); x++) {
                    if (marked.pixel(x, y) != unmarked.pixel(x, y)) {
                        QVERIFY2(x >= start && x < end, qPrintable(QString("%1 at %2,%3").arg(text).arg(x).arg(y)));
                        changed++;
                    }
                }
            }
            QVERIFY2(changed >= 3, qPrintable(text));
        }
    }

    void empty_state_action_button() {
        empty_state state;
        state.show_state({}, "Title", "Line");
        auto* action = state.findChild<QPushButton*>("empty_action");
        QVERIFY(action != nullptr && action->isHidden());
        state.show_state({}, "Title", "Line", "Search");
        QVERIFY(!action->isHidden());
        QCOMPARE(action->text(), QString("Search"));
        QSignalSpy clicked(&state, &empty_state::action_clicked);
        action->click();
        QCOMPARE(clicked.count(), 1);
    }

    void refresh_reaches_widgets_under_a_style_sheet() {
        QWidget window;
        auto* plain = new counting_widget(&window);
        auto* sheet = new QWidget(&window);
        sheet->setStyleSheet("QLabel { }");
        auto* under = new counting_widget(sheet);
        recolour_tree(&window);
        QCOMPARE(plain->refreshed, 1);
        QCOMPARE(under->refreshed, 1);
    }

    // a style sheet keeps the palette a widget had, even one that sets no colour
    void refresh_repolishes_a_widget_with_a_style_sheet() {
        const auto restore = picture_palette_scope(false);
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* button = new QPushButton("Leave Out", &window);
        button->setStyleSheet("text-align: left;");
        layout->addWidget(button);
        window.show();
        QCoreApplication::processEvents();
        QApplication::setPalette(picture_palette(true));
        QCoreApplication::processEvents();
        recolour_tree(&window);
        QCOMPARE(button->palette().color(QPalette::ButtonText), picture_palette(true).color(QPalette::ButtonText));
    }

    void tinted_label_follows_the_palette() {
        const auto restore = picture_palette_scope(false);
        tinted_label label("x", muted_colour, nullptr);
        QCOMPARE(label.palette().color(QPalette::WindowText), muted_colour(picture_palette(false)));
        QApplication::setPalette(picture_palette(true));
        recolour_tree(&label);
        QCOMPARE(label.palette().color(QPalette::WindowText), muted_colour(picture_palette(true)));
        label.set_colour(bad_colour);
        QCOMPARE(label.palette().color(QPalette::WindowText), bad_colour(picture_palette(true)));
    }

    // the window refreshes itself, nobody calls recolour_tree for it
    void window_follows_a_palette_change() {
        const auto restore = picture_palette_scope(false);
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const main_window window(app_files::in(directory.filePath("data")), settings);
        QApplication::setPalette(picture_palette(true));
        QCoreApplication::processEvents();
        const QColor muted = muted_colour(picture_palette(true));
        QCOMPARE(child<QLabel>(window, "result_summary")->palette().color(QPalette::WindowText), muted);
        QCOMPARE(child<QLabel>(window, "progress_text")->palette().color(QPalette::WindowText), muted);
    }

    // the desktop turns to the other scheme and back, the theme of Qt keeps its palette
    void palette_follows_the_scheme_of_the_desktop() {
        const QPalette of_theme = QApplication::palette();
        const auto restore = qScopeGuard([] { QApplication::setPalette(QPalette()); });
        const bool dark = of_theme.color(QPalette::Window).lightness() < of_theme.color(QPalette::WindowText).lightness();
        desktop_palette palette;
        palette.match(dark ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark, picture_palette(!dark));
        QCOMPARE(QApplication::palette().color(QPalette::Window), picture_palette(!dark).color(QPalette::Window));
        QCOMPARE(QApplication::palette().color(QPalette::Text), picture_palette(!dark).color(QPalette::Text));
        // the palette of the theme again, not another one of the style
        palette.match(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light, picture_palette(dark));
        QCOMPARE(QApplication::palette(), of_theme);
    }

    void palette_of_the_theme_stays_without_a_better_one() {
        const QPalette of_theme = QApplication::palette();
        const auto restore = qScopeGuard([] { QApplication::setPalette(QPalette()); });
        const bool dark = of_theme.color(QPalette::Window).lightness() < of_theme.color(QPalette::WindowText).lightness();
        desktop_palette palette;
        // the style has no palette in the scheme
        palette.match(dark ? Qt::ColorScheme::Light : Qt::ColorScheme::Dark, picture_palette(dark));
        QCOMPARE(QApplication::palette(), of_theme);
        // the desktop names no scheme
        for (const bool theme_dark : {false, true}) {
            QApplication::setPalette(picture_palette(theme_dark));
            palette.match(Qt::ColorScheme::Unknown, picture_palette(!theme_dark));
            QCOMPARE(QApplication::palette().color(QPalette::Window), picture_palette(theme_dark).color(QPalette::Window));
        }
    }

    void empty_state_and_reason_follow_a_palette_change() {
        const auto [empty_switched, empty_fresh] = switched_and_fresh(
            [] {
                auto state = std::make_unique<empty_state>();
                state->show_state({}, "No search yet", "Pick skills, then Search.");
                return state;
            },
            picture_palette(false), picture_palette(true));
        QCOMPARE(empty_switched, empty_fresh);
        const auto [reason_switched, reason_fresh] = switched_and_fresh(
            [] {
                auto reason = std::make_unique<reason_line>();
                reason->show_reason(notices::notice_text("Pick a skill.", "no skill"), notice_kind::warning);
                return reason;
            },
            picture_palette(false), picture_palette(true), QSize(400, 80));
        QCOMPARE(reason_switched, reason_fresh);
    }

    void empty_state_redraws_its_icon_on_refresh() {
        const auto restore = picture_palette_scope(false);
        std::vector<QColor> colours;
        std::vector<int> sizes;
        empty_state state;
        state.show_state(
            [&](const QColor& colour, const int size, const qreal) {
                colours.push_back(colour);
                sizes.push_back(size);
                return QPixmap(size, size);
            },
            "No search yet");
        QApplication::setPalette(picture_palette(true));
        recolour_tree(&state);
        QVERIFY(colours.size() >= 2);
        QCOMPARE(colours.back(), muted_colour(picture_palette(true)));
        QCOMPARE(sizes.back(), empty_state::ICON_SIZE);
    }

    void empty_state_without_icons_stays_blank() {
        const auto restore = picture_palette_scope(false);
        empty_state state;
        state.show_state({}, "Nothing left out");
        QApplication::setPalette(picture_palette(true));
        recolour_tree(&state);
        QVERIFY(state.findChild<QLabel*>("empty_icon")->isHidden());
    }

    void snapshot_push_does_not_apply() {
        int state = 1;
        int applied = 0;
        QUndoStack stack;
        stack.push(new snapshot_command<int>("a", 0, 1, [&](const int value) {
            state = value;
            applied++;
        }));
        QCOMPARE(applied, 0);
        QCOMPARE(state, 1);
    }

    void snapshot_undo_redo_apply() {
        int state = 1;
        QUndoStack stack;
        stack.push(new snapshot_command<int>("a", 0, 1, [&](const int value) { state = value; }));
        stack.undo();
        QCOMPARE(state, 0);
        stack.redo();
        QCOMPARE(state, 1);
    }

    void history_button_texts() {
        const test_icon_theme theme({"edit-undo", "edit-redo"});
        int state = 0;
        QUndoStack stack;
        history_button undo(&stack, history_direction::undo);
        history_button redo(&stack, history_direction::redo);
        QCOMPARE(undo.text(), QString("Undo"));
        QCOMPARE(undo.icon().name(), QString("edit-undo"));
        QCOMPARE(redo.icon().name(), QString("edit-redo"));
        QVERIFY(!undo.isEnabled());
        push_five(stack, state);
        QCOMPARE(undo.text(), QString("Undo e"));
        QVERIFY(undo.isEnabled());
        QCOMPARE(redo.text(), QString("Redo"));
        QVERIFY(!redo.isEnabled());
        stack.undo();
        QCOMPARE(undo.text(), QString("Undo d"));
        QCOMPARE(redo.text(), QString("Redo e"));
        QVERIFY(redo.isEnabled());
    }

    void history_list_lists_newest_first() {
        int state = 0;
        QUndoStack stack;
        history_button undo(&stack, history_direction::undo);
        history_button redo(&stack, history_direction::redo);
        push_five(stack, state);
        QCOMPARE(history_texts(undo), QStringList({"e", "d", "c", "b", "a"}));
        stack.undo();
        stack.undo();
        stack.undo();
        QCOMPARE(history_texts(redo), QStringList({"c", "d", "e"}));
    }

    void history_list_hover_selects_up_to_row() {
        int state = 0;
        QUndoStack stack;
        history_button undo(&stack, history_direction::undo);
        push_five(stack, state);
        QListWidget* list = history_list(undo);
        Q_EMIT list->itemEntered(list->item(2));
        QCOMPARE(selected_rows(*list), std::vector<int>({0, 1, 2}));
        Q_EMIT list->itemEntered(list->item(0));
        QCOMPARE(selected_rows(*list), std::vector<int>({0}));
    }

    void history_list_click_steps_many() {
        int state = 0;
        QUndoStack stack;
        history_button undo(&stack, history_direction::undo);
        history_button redo(&stack, history_direction::redo);
        push_five(stack, state);
        QListWidget* undo_list = history_list(undo);
        Q_EMIT undo_list->itemClicked(undo_list->item(2));
        QCOMPARE(stack.index(), 2);
        QCOMPARE(state, 2);
        QListWidget* redo_list = history_list(redo);
        Q_EMIT redo_list->itemClicked(redo_list->item(1));
        QCOMPARE(stack.index(), 4);
        QCOMPARE(state, 4);
    }

    void history_button_is_split() {
        QUndoStack stack;
        history_button undo(&stack, history_direction::undo);
        QCOMPARE(undo.popupMode(), QToolButton::MenuButtonPopup);
        history_buttons both(&stack);
        QVERIFY(both.findChild<history_button*>("history_undo") != nullptr);
        QVERIFY(both.findChild<history_button*>("history_redo") != nullptr);
    }

    // the open list stands apart from the skill list under it
    void history_list_has_a_frame() {
        QUndoStack stack;
        int state = 0;
        push_five(stack, state);
        history_button undo(&stack, history_direction::undo);
        QListWidget* list = history_list(undo);
        QVERIFY(list != nullptr);
        QCOMPARE(list->frameShape(), QFrame::StyledPanel);
        QVERIFY(list->frameWidth() > 0);
    }

    void diagram_steps_have_texts() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        form.show();
        QUndoStack* history = form.skills_history();
        auto* diagram = form.findChild<condition_diagram*>();
        auto* picker = form.findChild<name_picker*>("skill_picker");
        Q_EMIT picker->toggled("Focus", true);
        QCOMPARE(history->undoText(), QString("add Focus"));
        Q_EMIT picker->toggled("Focus", false);
        QCOMPARE(history->undoText(), QString("remove Focus"));
        child<QCheckBox>(*diagram_node(*diagram, "1"), "node_enabled")->click();
        QCOMPARE(history->undoText(), QString("switch on group 2"));
        child<QCheckBox>(*diagram_node(*diagram, "0", 1), "node_enabled")->click();
        QCOMPARE(history->undoText(), QString("switch on Attack Up (Small)"));
        child<QComboBox>(*diagram_node(*diagram, "0"), "node_at_least")->setCurrentIndex(0);
        QCOMPARE(history->undoText(), QString("all in Sharp"));
        child<QComboBox>(*diagram_node(*diagram, "0"), "node_at_least")->setCurrentIndex(1);
        QCOMPARE(history->undoText(), QString("≥1 in Sharp"));
        child<QToolButton>(*diagram_node(*diagram, "", 0), "node_remove")->click();
        QCOMPARE(history->undoText(), QString("remove Guts"));
        auto* name = child<QLineEdit>(*diagram_node(*diagram, "0"), "node_name");
        name->setText("Edge");
        QTest::keyClick(name, Qt::Key_Return);
        QCOMPARE(history->undoText(), QString("rename Edge"));
        child<QPushButton>(*diagram, "diagram_add_group")->click();
        QCOMPARE(history->undoText(), QString("add group"));
        child<QToolButton>(*diagram_node(*diagram, "1"), "node_remove")->click();
        QCOMPARE(history->undoText(), QString("remove group 2"));
    }

    void selection_is_not_a_step() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        form.show();
        auto* diagram = form.findChild<condition_diagram*>();
        QTest::mouseClick(diagram_node(*diagram, "0"), Qt::LeftButton);
        std::vector<std::string> chosen = form.findChild<name_picker*>("skill_picker")->chosen();
        std::ranges::sort(chosen);
        QCOMPARE(chosen, std::vector<std::string>({"Attack Up (Small)", "Focus"}));
        QCOMPARE(form.skills_history()->count(), 0);
    }

    void undo_restores_selection_and_checks() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        form.show();
        auto* diagram = form.findChild<condition_diagram*>();
        auto* picker = form.findChild<name_picker*>("skill_picker");
        QTest::mouseClick(diagram_node(*diagram, "0"), Qt::LeftButton);
        const std::vector<std::string> sharp = picker->chosen();
        child<QToolButton>(*diagram_node(*diagram, "0"), "node_remove")->click();
        QVERIFY(picker->chosen() != sharp);
        form.skills_history()->undo();
        QVERIFY(form_tree(form) == history_tree());
        QCOMPARE(picker->chosen(), sharp);
        QVERIFY(diagram_node(*diagram, "0")->property("selected").toBool());
    }

    void undo_after_typing_a_name_restores_the_tree() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        form.show();
        auto* diagram = form.findChild<condition_diagram*>();
        auto* name = child<QLineEdit>(*diagram_node(*diagram, "0"), "node_name");
        QTest::keyClicks(name, "X");
        child<QComboBox>(*diagram_node(*diagram, "0"), "node_at_least")->setCurrentIndex(0);
        QCOMPARE(form_tree(form).get_groups().at(0).get_name(), std::string("SharpX"));
        form.skills_history()->undo();
        QVERIFY(form_tree(form) == history_tree());
        QCOMPARE(child<QLineEdit>(*diagram_node(*diagram, "0"), "node_name")->text(), QString("Sharp"));
    }

    // opening the list takes the focus from a name field, the name it commits is in the list
    void history_list_has_the_typed_name() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        form.show();
        form.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&form));
        auto* diagram = form.findChild<condition_diagram*>();
        auto* name = child<QLineEdit>(*diagram_node(*diagram, "0"), "node_name");
        name->setFocus();
        QVERIFY(name->hasFocus());
        QTest::keyClicks(name, "X");
        auto* undo = child<history_button>(*child<history_buttons>(form, "skills_history"), "history_undo");
        const QStringList texts = history_texts(*undo);
        QVERIFY(!texts.isEmpty());
        QCOMPARE(texts.front(), QString("rename SharpX"));
        QCOMPARE(form.skills_history()->undoText(), QString("rename SharpX"));
    }

    // a long step is cut short on the button, the whole of it is in the tip
    void history_button_shortens_long_steps() {
        QUndoStack stack;
        const QString step = "add Attack Up (Large), Elemental Atk Up, Evasion +2, Sharpness +1, Sharp Sword";
        int state = 0;
        stack.push(new snapshot_command<int>(step, 0, 1, [&state](const int value) { state = value; }));
        history_button undo(&stack, history_direction::undo);
        QVERIFY2(undo.text().length() < QString("Undo " + step).length(), qPrintable(undo.text()));
        QVERIFY(undo.text().startsWith("Undo add Attack Up"));
        QCOMPARE(undo.toolTip(), QString("Undo " + step));
        stack.push(new snapshot_command<int>("add Guts", 1, 2, [&state](const int value) { state = value; }));
        QCOMPARE(undo.text(), QString("Undo add Guts"));
        QVERIFY(undo.toolTip().isEmpty());
    }

    void redo_after_undo() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        Q_EMIT form.findChild<name_picker*>("skill_picker")->toggled("Attack Up (Medium)", true);
        const user_data::condition_group after = form_tree(form);
        form.skills_history()->undo();
        QVERIFY(form_tree(form) == history_tree());
        form.skills_history()->redo();
        QVERIFY(form_tree(form) == after);
    }

    void skills_history_has_100_steps() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        auto* picker = form.findChild<name_picker*>("skill_picker");
        for (int step = 0; step < 105; step++) {
            Q_EMIT picker->toggled("Attack Up (Medium)", step % 2 == 0);
        }
        QCOMPARE(form.skills_history()->count(), 100);
    }

    void set_choices_clears_skills_history() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        fill_history_form(form);
        Q_EMIT form.findChild<name_picker*>("skill_picker")->toggled("Attack Up (Medium)", true);
        QCOMPARE(form.skills_history()->count(), 1);
        form.set_choices(made_up_choices());
        QCOMPARE(form.skills_history()->count(), 0);
    }

    void add_skills_is_one_step() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.add_skills({"Focus", "Guts"});
        QCOMPARE(form.skills_history()->count(), 1);
        QCOMPARE(form.skills_history()->undoText(), QString("add Focus, Guts"));
        (void) form.set_conditions(user_data::search_conditions({"Attack Up (Small)"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QCOMPARE(form.skills_history()->undoText(), QString("set skills"));
    }

    void diagram_removes_a_leaf() {
        condition_diagram diagram;
        diagram_edits edits(diagram);
        diagram.show_tree(sample_tree(), {}, {});
        diagram.show();
        QFrame* earplug = diagram_node(diagram, "0", 1);
        QVERIFY(earplug != nullptr);
        QTest::mouseClick(child<QToolButton>(*earplug, "node_remove"), Qt::LeftButton);
        QCOMPARE(edits.count, 1);
        QVERIFY(edits.tree == user_data::with_leaf(sample_tree(), {0}, "Earplug", false));
        QVERIFY(edits.selected.empty());
    }

    void diagram_selects_and_adds_a_group() {
        condition_diagram diagram;
        diagram_edits edits(diagram);
        diagram.show_tree(sample_tree(), {}, {});
        diagram.show();
        QFrame* sharp = diagram_node(diagram, "0");
        QVERIFY(sharp != nullptr);
        QTest::mouseClick(sharp, Qt::LeftButton);
        QVERIFY(edits.tree == sample_tree());
        QVERIFY(edits.selected == user_data::group_path({0}));
        diagram.show_tree(sample_tree(), {0}, {});
        QTest::mouseClick(child<QPushButton>(diagram, "diagram_add_group"), Qt::LeftButton);
        QVERIFY(edits.tree == user_data::with_group_added(sample_tree(), {0}));
        QVERIFY(edits.selected == user_data::group_path({0, 0}));
    }

    void diagram_marks_state() {
        condition_diagram diagram;
        diagram.show_tree(sample_tree(), {0}, {{1}});
        QVERIFY(diagram_node(diagram, "0")->property("selected").toBool());
        QVERIFY(!diagram_node(diagram, "")->property("selected").toBool());
        QVERIFY(diagram_node(diagram, "1")->property("invalid").toBool());
        QVERIFY(diagram_node(diagram, "1")->property("dimmed").toBool());
        QVERIFY(diagram_node(diagram, "1", 0)->property("dimmed").toBool());
        QVERIFY(diagram_node(diagram, "0", 1)->property("dimmed").toBool());
        QVERIFY(!diagram_node(diagram, "0", 0)->property("dimmed").toBool());
        QFrame* top = diagram_node(diagram, "");
        QVERIFY(top->findChild<QToolButton*>("node_remove") == nullptr);
        QVERIFY(top->findChild<QCheckBox*>("node_enabled") == nullptr);
        // all and one entry per child
        auto* count = child<QComboBox>(*diagram_node(diagram, "0"), "node_at_least");
        QCOMPARE(count->count(), 3);
        QCOMPARE(count->currentText(), QString::fromUtf8("\u22651"));
        QCOMPARE(count->itemText(0), QString("All"));
    }

    // the icon colours of the game, words at 0x08938414 picked by the bytes at 0x08938454
    void rarity_colors_follow_the_game() {
        const std::vector<QColor> game = {
            {239, 239, 233}, {239, 239, 233}, {239, 239, 233}, {115, 203, 141}, {237, 147, 164},
            {150, 181, 253}, {255, 152, 93}, {255, 93, 93}, {255, 211, 93}, {172, 92, 192},
        };
        for (int rarity = 1; rarity <= 10; rarity++) {
            QCOMPARE(rarity_color(rarity), game.at(rarity - 1));
        }
        QCOMPARE(rarity_color(0), game.at(0));
        QCOMPARE(rarity_color(11), game.at(0));
    }

    // a made-up icon, white at 0, 0, grey at 1, 0 and clear elsewhere; the game's pixels stay out of the tests
    void game_icons_tint_and_scale() {
        std::string pixels(24 * 24 * 4, '\0');
        pixels.replace(0, 4, std::string("\xff\xff\xff\xff", 4));
        pixels.replace(4, 4, std::string("\x80\x80\x80\xff", 4));
        const game_icons icons({user_data::icon_image("helmet", 24, 24, 24, pixels)});
        const QImage plain = icons.piece(data_structures::armor_piece_type::HELMET, QColor(200, 100, 50), 24, 1).toImage().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(plain.size(), QSize(24, 24));
        QCOMPARE(QColor::fromRgba(plain.pixel(0, 0)), QColor(200, 100, 50));
        QCOMPARE(QColor::fromRgba(plain.pixel(1, 0)), QColor(100, 50, 25));
        QCOMPARE(qAlpha(plain.pixel(5, 5)), 0);
        const QPixmap sharp = icons.piece(data_structures::armor_piece_type::HELMET, QColor(200, 100, 50), 24, 2);
        QCOMPARE(sharp.devicePixelRatio(), 2.0);
        const QImage doubled = sharp.toImage().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(doubled.size(), QSize(48, 48));
        QCOMPARE(doubled.pixel(1, 1), doubled.pixel(0, 0));
        QCOMPARE(QColor::fromRgba(doubled.pixel(2, 0)), QColor(100, 50, 25));
        // the colour's alpha carries over, the missing-set card draws its icons half see-through
        const QImage faint = icons.piece(data_structures::armor_piece_type::HELMET, QColor(200, 100, 50, 128), 24, 1).toImage().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(qAlpha(faint.pixel(0, 0)), 128);
        // an icon the data does not have is clear, not a crash
        QCOMPARE(qAlpha(icons.decoration(QColor(255, 0, 0), 16, 1).toImage().pixel(0, 0)), 0);
    }

    // the game draws the 16 pixel icons below 21 pixels, here made-up icons white at 24 and red at 16
    void game_icons_small_below_21() {
        std::string red;
        for (int pixel = 0; pixel < 16 * 16; pixel++) {
            red += std::string("\xff\x00\x00\xff", 4);
        }
        const game_icons icons({user_data::icon_image("helmet", 24, 24, 24, std::string(24 * 24 * 4, '\xff')), user_data::icon_image("helmet", 16, 16, 16, red)});
        const auto middle = [&](const int size) {
            const QImage image = icons.piece(data_structures::armor_piece_type::HELMET, Qt::white, size, 1).toImage().convertToFormat(QImage::Format_ARGB32);
            return QColor::fromRgba(image.pixel(size / 2, size / 2));
        };
        QCOMPARE(middle(16), QColor(Qt::red));
        QCOMPARE(middle(20), QColor(Qt::red));
        QCOMPARE(middle(21), QColor(Qt::white));
        QCOMPARE(middle(24), QColor(Qt::white));
    }

    // an icon is tinted once per colour, size and ratio, later asks get the same pixmap
    void game_icons_keep_what_they_drew() {
        const game_icons icons({user_data::icon_image("decoration", 16, 16, 16, std::string(16 * 16 * 4, '\xff'))});
        const qint64 first = icons.decoration(QColor(255, 93, 93), 16, 1).cacheKey();
        QCOMPARE(icons.decoration(QColor(255, 93, 93), 16, 1).cacheKey(), first);
        QVERIFY(icons.decoration(QColor(115, 203, 141), 16, 1).cacheKey() != first);
        QVERIFY(icons.decoration(QColor(255, 93, 93), 16, 2).cacheKey() != first);
    }

    // the label draws its pixmap again when the window moves to a screen of another ratio
    void game_icons_draw_items() {
        const std::string white(16 * 16 * 4, '\xff');
        const game_icons icons({user_data::icon_image("item_7", 16, 16, 16, white)});
        const QImage drawn = icons.item(7, QColor(10, 20, 30), 16, 1).toImage().convertToFormat(QImage::Format_ARGB32);
        QCOMPARE(drawn.size(), QSize(16, 16));
        QCOMPARE(QColor::fromRgba(drawn.pixel(3, 3)), QColor(10, 20, 30));
        QCOMPARE(qAlpha(icons.item(8, QColor(10, 20, 30), 16, 1).toImage().pixel(3, 3)), 0);
    }

    void ratio_label_redraws_on_refresh() {
        QWidget window;
        int asked = 0;
        (void) new ratio_label(
            [&](const qreal) {
                asked++;
                return QPixmap(4, 4);
            },
            4, &window);
        recolour_tree(&window);
        QCOMPARE(asked, 2);
    }

    void ratio_label_redraws_on_ratio_change() {
        QWidget window;
        std::vector<qreal> asked;
        auto* label = new ratio_label(
            [&](const qreal ratio) {
                asked.push_back(ratio);
                return QPixmap(4, 4);
            },
            4, &window);
        QCOMPARE(asked, std::vector<qreal>{window.devicePixelRatioF()});
        QEvent change(QEvent::DevicePixelRatioChange);
        QCoreApplication::sendEvent(label, &change);
        QCOMPARE(asked.size(), size_t{2});
        QCOMPARE(label->size(), QSize(4, 4));
    }

    void elements_keep_their_drawn_icons() {
        using user_data::weapon_attribute;
        const std::map<weapon_attribute, element> kinds = {{weapon_attribute::fire, element::fire}, {weapon_attribute::water, element::water},
                                                           {weapon_attribute::thunder, element::thunder}, {weapon_attribute::dragon, element::dragon},
                                                           {weapon_attribute::ice, element::ice}};
        std::vector<QImage> images;
        for (const auto& [attribute, kind] : kinds) {
            const QImage image = attribute_icon(attribute, *game_icons::none()).pixmap(QSize(20, 20), 1.0).toImage();
            QCOMPARE(image, element_icon(kind).pixmap(QSize(20, 20), 1.0).toImage());
            QVERIFY(!std::ranges::contains(images, image));
            images.push_back(image);
        }
        QCOMPARE(images.size(), size_t{5});
    }

    // like the marks of the statuses: whole pixels of 12 by 16 in the middle of the square, black around, nothing half transparent
    void elements_are_drawn_like_the_marks_of_the_game() {
        for (const element kind : {element::fire, element::water, element::thunder, element::ice, element::dragon}) {
            const QImage image = element_icon(kind).pixmap(QSize(20, 20), 1.0).toImage().convertToFormat(QImage::Format_ARGB32);
            QImage twice = element_icon(kind).pixmap(QSize(20, 20), 2.0).toImage().convertToFormat(QImage::Format_ARGB32);
            twice.setDevicePixelRatio(1.0);
            QCOMPARE(image.size(), QSize(20, 20));
            QCOMPARE(twice, image.scaled(40, 40));
            const QRect mark(4, 2, 12, 16);
            for (int y = 0; y < image.height(); y++) {
                for (int x = 0; x < image.width(); x++) {
                    const QColor here = image.pixelColor(x, y);
                    QVERIFY(here.alpha() == 0 || here.alpha() == 255);
                    QVERIFY(here.alpha() == 0 || mark.contains(x, y));
                    if (here.alpha() == 0 || here == QColor(Qt::black)) {
                        continue;
                    }
                    for (const QPoint& step : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)}) {
                        QCOMPARE(image.pixelColor(QPoint(x, y) + step).alpha(), 255);
                    }
                }
            }
        }
    }

    // made-up marks of 12 by 16 in one colour each, whole pixels in the middle of the square
    void statuses_are_the_marks_of_the_game() {
        using user_data::weapon_attribute;
        const std::string marks[] = {std::string("\x10\x20\x30\xff", 4), std::string("\x40\x50\x60\xff", 4), std::string("\x70\x80\x90\xff", 4)};
        std::vector<user_data::icon_image> made;
        for (const auto& [name, pixel] : std::views::zip(std::array{"poison", "sleep", "paralysis"}, marks)) {
            std::string pixels;
            for (int count = 0; count < 12 * 16; count++) {
                pixels += pixel;
            }
            made.emplace_back(name, 16, 12, 16, pixels);
        }
        const game_icons icons(made);
        const std::map<weapon_attribute, QColor> colours = {{weapon_attribute::poison, QColor(0x10, 0x20, 0x30)}, {weapon_attribute::sleep, QColor(0x40, 0x50, 0x60)},
                                                            {weapon_attribute::paralysis, QColor(0x70, 0x80, 0x90)}};
        for (const auto& [kind, colour] : colours) {
            for (const int ratio : {1, 2}) {
                const QImage image = attribute_icon(kind, icons).pixmap(QSize(20, 20), ratio).toImage().convertToFormat(QImage::Format_ARGB32);
                QCOMPARE(image.size(), QSize(20, 20) * ratio);
                const QRect mark(4 * ratio, 2 * ratio, 12 * ratio, 16 * ratio);
                for (int y = 0; y < image.height(); y++) {
                    for (int x = 0; x < image.width(); x++) {
                        QCOMPARE(image.pixelColor(x, y), mark.contains(x, y) ? colour : QColor(0, 0, 0, 0));
                    }
                }
            }
            // no game, no mark, but the place stays
            const QImage blank = attribute_icon(kind, *game_icons::none()).pixmap(QSize(20, 20), 1.0).toImage();
            QCOMPARE(blank.size(), QSize(20, 20));
            QCOMPARE(qAlpha(blank.pixel(10, 10)), 0);
        }
    }

    // the bar in the middle of an even ground, the colours start at x 21 and take half a pixel per unit
    static QImage drawn_sharpness(const std::array<int, 7>& lengths, const int change, const QColor& ground, const bool dark) {
        QImage image(267, 51, QImage::Format_RGB32);
        image.fill(ground);
        QPainter painter(&image);
        draw_sharpness(painter, QRect(20, 20, 227, 11), lengths, change, dark);
        return image;
    }

    void sharpness_bar_marks_the_change() {
        const QColor ground(43, 43, 47);
        const std::array<int, 7> longer = {160, 30, 20, 90, 70, 60, 20};
        const QImage plain = drawn_sharpness(longer, 0, ground, true);
        QCOMPARE(plain.pixelColor(30, 25), QColor("#c8283c"));
        QCOMPARE(plain.pixelColor(21 + 200, 25), QColor("#f4f4f4"));
        QCOMPARE(plain.pixelColor(21 + 220, 25), QColor("#b450e6"));
        QCOMPARE(plain.pixelColor(100, 20), QColor("#8a7a50"));
        for (int y = 0; y < plain.height(); y++) {
            for (int x = 0; x < plain.width(); x++) {
                if (!QRect(20, 20, 227, 11).contains(x, y)) {
                    QCOMPARE(plain.pixelColor(x, y), ground);
                }
            }
        }
        // the brightest pixel above the bar, and the reddest one
        const auto above = [](const QImage& image, const int from, const int to) {
            QColor lightest(Qt::black);
            for (int y = 14; y < 20; y++) {
                for (int x = 21 + from / 2 + 3; x < 21 + to / 2 - 3; x++) {
                    lightest = image.pixelColor(x, y).lightness() > lightest.lightness() ? image.pixelColor(x, y) : lightest;
                }
            }
            return lightest;
        };
        const QImage gained = drawn_sharpness(longer, 50, ground, true);
        QVERIFY(above(gained, 400, 450).lightness() > 230);
        QCOMPARE(above(gained, 0, 360), ground);
        // the colours themselves stay as they are
        QCOMPARE(gained.pixelColor(21 + 220, 25), QColor("#b450e6"));
        // the lost part is empty, the frame stands where it was
        const QImage lost = drawn_sharpness({160, 30, 20, 90, 50, 0, 0}, -50, ground, true);
        const QColor red = above(lost, 350, 400);
        QVERIFY(red.red() > 230 && red.green() < 110);
        QCOMPARE(lost.pixelColor(21 + 187, 25), QColor("#111111"));
        QCOMPARE(above(lost, 0, 310), ground);
    }

    // the bars to look at, on a dark and a light ground
    void sharpness_pictures() {
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (pictures.isEmpty()) {
            QSKIP("only with SETSMITH_PICTURES");
        }
        QImage strip(2 * 280, 4 * 40, QImage::Format_ARGB32);
        QPainter painter(&strip);
        for (const bool dark : {true, false}) {
            const int left = dark ? 0 : 280;
            painter.fillRect(left, 0, 280, strip.height(), dark ? QColor(43, 43, 47) : QColor(247, 247, 248));
            const std::vector<std::pair<std::array<int, 7>, int>> bars = {
                {{160, 30, 20, 90, 70, 30, 0}, 0}, {{160, 30, 20, 90, 70, 60, 20}, 50}, {{160, 30, 20, 90, 50, 0, 0}, -50}, {{80, 30, 110, 80, 0, 0, 0}, 50}};
            for (size_t row = 0; row < bars.size(); row++) {
                draw_sharpness(painter, QRect(left + 26, static_cast<int>(row) * 40 + 15, 227, 11), bars.at(row).first, bars.at(row).second, dark);
            }
        }
        painter.end();
        QVERIFY(strip.save(QDir(pictures).filePath("sharpness.png")));
    }

    void sharpness_frame_shows_on_light() {
        const QImage image = drawn_sharpness({160, 30, 20, 90, 70, 60, 20}, 50, Qt::white, false);
        bool dark = false;
        for (int y = 12; y < 20; y++) {
            dark = dark || image.pixelColor(21 + 212, y).lightness() < 0x80;
        }
        QVERIFY(dark);
    }

    void sharpness_bar_has_a_name_and_room() {
        sharpness_bar bar(nullptr);
        QCOMPARE(bar.accessibleName(), QString("Sharpness"));
        QCOMPARE(bar.size(), sharpness_size());
        QVERIFY(sharpness_size().width() > 227 && sharpness_size().height() > 11 && sharpness_size().height() <= 30);
        bar.set_sharpness({160, 30, 20, 90, 70, 60, 20}, 50);
        const QImage image = bar.grab().toImage();
        // the edge of the bar stands where the texts of the other rows start
        QCOMPARE(image.pixelColor(0, image.height() / 2), QColor("#8a7a50"));
        // the glow ends inside the widget
        const QColor ground = image.pixelColor(0, 0);
        for (int x = 0; x < image.width(); x++) {
            QCOMPARE(image.pixelColor(x, 0), ground);
            QCOMPARE(image.pixelColor(x, image.height() - 1), ground);
        }
        for (int y = 0; y < image.height(); y++) {
            QCOMPARE(image.pixelColor(image.width() - 1, y), ground);
        }
    }

    void icons_are_drawn() {
        std::vector<QIcon> icons;
        for (const element kind : {element::fire, element::water, element::thunder, element::ice, element::dragon}) {
            icons.push_back(element_icon(kind));
        }
        for (const QIcon& icon : icons) {
            QVERIFY(!icon.isNull());
            QVERIFY(icon.availableSizes().contains(QSize(20, 20)));
            // something is drawn, not an empty square
            const QImage image = icon.pixmap(QSize(20, 20), 1.0).toImage();
            int painted = 0;
            for (int y = 0; y < image.height(); y++) {
                for (int x = 0; x < image.width(); x++) {
                    painted += qAlpha(image.pixel(x, y)) > 0 ? 1 : 0;
                }
            }
            QVERIFY(painted > 20);
        }
        // a strip to look at, on a light and a dark ground
        const QString pictures = qEnvironmentVariable("SETSMITH_PICTURES");
        if (!pictures.isEmpty()) {
            QImage strip(static_cast<int>(icons.size()) * 44 + 4, 92, QImage::Format_ARGB32);
            QPainter painter(&strip);
            painter.fillRect(0, 0, strip.width(), 46, QColor(245, 245, 245));
            painter.fillRect(0, 46, strip.width(), 46, QColor(40, 40, 44));
            for (size_t index = 0; index < icons.size(); index++) {
                for (const int top : {3, 49}) {
                    painter.drawPixmap(4 + static_cast<int>(index) * 44, top, icons.at(index).pixmap(QSize(40, 40), 1.0));
                }
            }
            painter.end();
            QVERIFY(strip.save(QDir(pictures).filePath("icons.png")));
        }
    }

    // why Search does not work stands under it
    // nothing is wrong yet on an empty form, the line only tells what to do
    void empty_form_reason_is_muted() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const QLabel* sentence = form.findChild<reason_line*>("search_reason")->findChild<QLabel*>("reason_sentence");
        QCOMPARE(sentence->palette().color(QPalette::WindowText), muted_colour(form.palette()));
    }

    void invalid_group_reason_is_red() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::condition_group three_of_one("A", 3, true, {user_data::condition_leaf("Focus")}, {});
        const user_data::condition_group tree("", std::nullopt, true, {user_data::condition_leaf("Guts")}, {three_of_one});
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        const QLabel* sentence = form.findChild<reason_line*>("search_reason")->findChild<QLabel*>("reason_sentence");
        QCOMPARE(sentence->palette().color(QPalette::WindowText), bad_colour(form.palette()));
    }

    void diagram_height_follows_the_tree() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.resize(500, 900);
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        auto* splitter = child<QSplitter>(form, "skills_splitter");
        const int empty_height = splitter->sizes().at(0);
        user_data::condition_group tree = user_data::condition_group::all_of({});
        for (int group = 0; group < 6; group++) {
            tree = user_data::with_group_added(tree, {});
        }
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        const int full_height = splitter->sizes().at(0);
        const int buttons = child<QWidget>(form, "skills_history")->sizeHint().height();
        QVERIFY(empty_height < full_height);
        QVERIFY(empty_height < search_form::DIAGRAM_HEIGHT);
        QVERIFY(full_height <= search_form::DIAGRAM_HEIGHT + buttons + 12);
    }

    // an empty tree has room for a second row, the first added group does not scroll
    void diagram_keeps_two_rows() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.resize(500, 900);
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        auto* diagram = form.findChild<condition_diagram*>();
        child<QPushButton>(*diagram, "diagram_add_group")->click();
        QApplication::processEvents();
        QVERIFY(diagram->height() <= child<QScrollArea>(form, "diagram_scroll")->viewport()->height());
    }

    // a size the player never chose is not kept, the next window fits its own tree
    void unmoved_diagram_is_not_remembered() {
        exclusion_list exclusions;
        QByteArray kept;
        {
            search_form first(&exclusions);
            first.set_choices(made_up_choices());
            first.resize(500, 900);
            first.show();
            QVERIFY(QTest::qWaitForWindowExposed(&first));
            kept = first.skills_layout();
        }
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.resize(500, 900);
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        form.restore_skills_layout(kept);
        auto* splitter = child<QSplitter>(form, "skills_splitter");
        const int empty_height = splitter->sizes().at(0);
        user_data::condition_group tree = user_data::condition_group::all_of({});
        for (int group = 0; group < 6; group++) {
            tree = user_data::with_group_added(tree, {});
        }
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(empty_height < splitter->sizes().at(0));
    }

    void moved_splitter_stays() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.resize(500, 900);
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        auto* splitter = child<QSplitter>(form, "skills_splitter");
        splitter->setSizes({300, 400});
        const QList<int> moved = splitter->sizes();
        Q_EMIT splitter->splitterMoved(moved.at(0), 1);
        user_data::condition_group tree = user_data::with_group_added(user_data::condition_group::all_of({}), {});
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QCOMPARE(splitter->sizes(), moved);
    }

    void search_reason_for_empty_condition() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const reason_line* reason = form.findChild<reason_line*>("search_reason");
        QVERIFY(reason != nullptr && !reason->isHidden());
        QCOMPARE(reason->findChild<QLabel*>("reason_sentence")->text(), QString("Pick at least one skill."));
    }

    void search_reason_for_invalid_group() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::condition_group three_of_one("A", 3, true, {user_data::condition_leaf("Focus")}, {});
        const user_data::condition_group tree("", std::nullopt, true, {user_data::condition_leaf("Guts")}, {three_of_one});
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        const reason_line* reason = form.findChild<reason_line*>("search_reason");
        QVERIFY(!reason->isHidden());
        QCOMPARE(reason->findChild<QLabel*>("reason_sentence")->text(), QString("A group asks for more skills than it has."));
        QVERIFY(!form.findChild<QPushButton*>("search_button")->isEnabled());
    }

    void search_reason_hidden_when_ready() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        (void) form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(form.findChild<QPushButton*>("search_button")->isEnabled());
        QVERIFY(form.findChild<reason_line*>("search_reason")->isHidden());
    }

    void form_round_trip() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::search_conditions conditions({"Guts", "Focus"}, false, false, 3, "", data_structures::exclusions({"Helm A"}, {"Attack Jewel"}, {"Bone"}, 3, 8), 2, 50);
        QVERIFY(form.set_conditions(conditions).empty());
        QVERIFY(form.conditions() == conditions);
    }

    // without game data the button names the weapon, it opens nothing
    void real_weapon_sets_style_and_slots() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const auto* weapon = form.findChild<QPushButton*>("weapon_button");
        const auto* slots = form.findChild<QSpinBox*>("weapon_slots");
        const auto fill = [&form](const bool blademaster, const std::string& name) {
            return form.set_conditions(user_data::search_conditions({"Guts"}, blademaster, true, 1, name, data_structures::exclusions(), 1000, 100));
        };
        QVERIFY(weapon != nullptr && !weapon->isEnabled());
        QCOMPARE(weapon->text(), QString("Blademaster"));
        QVERIFY(fill(false, "Hunter's Bow").empty());
        const user_data::search_conditions conditions = form.conditions();
        QVERIFY(!conditions.is_blademaster());
        QCOMPARE(conditions.get_weapon_decoration_slots(), 2);
        QCOMPARE(conditions.get_weapon_name(), std::string("Hunter's Bow"));
        QCOMPARE(weapon->text(), QString("Hunter's Bow"));
        QVERIFY(!slots->isEnabled());
        QVERIFY(fill(true, "").empty());
        QCOMPARE(weapon->text(), QString("Blademaster"));
        QVERIFY(slots->isEnabled() && form.conditions().is_blademaster() && form.conditions().get_weapon_name().empty());
        QCOMPARE(form.conditions().get_weapon_decoration_slots(), 1);
        // a weapon of other game data leaves its kind
        QCOMPARE(fill(false, "Gone").size(), std::size_t{1});
        QCOMPARE(weapon->text(), QString("Gunner"));
        QVERIFY(slots->isEnabled() && !form.conditions().is_blademaster());
        form.set_choices(made_up_choices());
        QCOMPARE(weapon->text(), QString("Blademaster"));
    }

    void unknown_names_are_returned() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::search_conditions conditions({"Guts", "Nope"}, true, true, 0, "Gone", data_structures::exclusions({"Helm A", "Nope Helm"}, {}, {"No Ore"}, 1, 10), 1000, 100);
        const std::vector<user_data::missing_name> expected = {{"skill threshold", "Nope"}, {"weapon", "Gone"}, {"armor piece", "Nope Helm"}, {"item", "No Ore"}};
        QVERIFY(form.set_conditions(conditions) == expected);
        QVERIFY(form.conditions().wanted_thresholds() == std::vector<std::string>({"Guts"}));
        QVERIFY(exclusions.names(exclusion_kind::piece) == std::vector<std::string>({"Helm A"}));
        QVERIFY(exclusions.names(exclusion_kind::material).empty());
    }

    void form_keeps_its_place_when_leaving_out() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.resize(420, 800);
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        const QRect skills_at = child<name_picker>(form, "skill_picker")->geometry();
        const int summary_height = child<QPushButton>(form, "leave_out_summary")->height();
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        exclusions.toggle(exclusion_kind::decoration, "Guts Jewel");
        QApplication::processEvents();
        QCOMPARE(child<name_picker>(form, "skill_picker")->geometry(), skills_at);
        QCOMPARE(child<QPushButton>(form, "leave_out_summary")->height(), summary_height);
    }

    void toggle_steps_have_texts() {
        exclusion_list exclusions;
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        QCOMPARE(exclusions.history()->undoText(), QString("leave out Helm A"));
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        QCOMPARE(exclusions.history()->undoText(), QString("put back Helm A"));
        exclusions.history()->undo();
        QVERIFY(exclusions.names(exclusion_kind::piece) == std::vector<std::string>({"Helm A"}));
        exclusions.history()->redo();
        QVERIFY(exclusions.names(exclusion_kind::piece).empty());
    }

    void reset_is_one_step_and_undone() {
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(made_up_choices());
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        exclusions.toggle(exclusion_kind::piece, "Mail A");
        exclusions.toggle(exclusion_kind::decoration, "Guts Jewel");
        const int before = exclusions.history()->count();
        child<QPushButton>(page, "reset_leave_out")->click();
        QCOMPARE(exclusions.history()->count(), before + 1);
        QCOMPARE(exclusions.history()->undoText(), QString("reset"));
        QVERIFY(exclusions.names(exclusion_kind::decoration).empty());
        exclusions.history()->undo();
        QVERIFY(exclusions.names(exclusion_kind::piece) == std::vector<std::string>({"Helm A", "Mail A"}));
        QVERIFY(exclusions.names(exclusion_kind::decoration) == std::vector<std::string>({"Guts Jewel"}));
    }

    void replace_that_changes_clears_history() {
        exclusion_list exclusions;
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        exclusions.replace(exclusion_kind::material, {"Bone"});
        QCOMPARE(exclusions.history()->count(), 0);
    }

    void replace_with_same_list_keeps_history() {
        exclusion_list exclusions;
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        exclusions.replace(exclusion_kind::piece, {"Helm A"});
        QCOMPARE(exclusions.history()->count(), 1);
    }

    void leave_out_history_has_100_steps() {
        exclusion_list exclusions;
        for (int step = 0; step < 105; step++) {
            exclusions.toggle(exclusion_kind::piece, "Helm A");
        }
        QCOMPARE(exclusions.history()->count(), 100);
    }

    void leave_out_history_in_the_corner() {
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(made_up_choices());
        page.resize(800, 500);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        const auto* history = child<history_buttons>(page, "leave_out_history");
        const auto* reset = child<QPushButton>(page, "reset_leave_out");
        QVERIFY(history->isVisible());
        QVERIFY(history->mapTo(&page, QPoint()).x() + history->width() <= reset->mapTo(&page, QPoint()).x());
    }

    // new conditions in the form are one step of Leave out, the steps before stay
    void set_conditions_is_a_leave_out_step() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        const exclusion_lists before = {exclusions.names(exclusion_kind::piece), exclusions.names(exclusion_kind::decoration), exclusions.names(exclusion_kind::material)};
        (void) form.set_conditions({{"Guts"}, true, true, 0, "", data_structures::exclusions({"Mail A", "Gone Mail"}, {"Guts Jewel"}, {}, 1, 10), 1000, 100});
        QCOMPARE(exclusions.history()->count(), 2);
        QCOMPARE(exclusions.history()->undoText(), QString("set leave out"));
        QVERIFY(exclusions.names(exclusion_kind::piece) == std::vector<std::string>({"Mail A"}));
        QVERIFY(exclusions.names(exclusion_kind::decoration) == std::vector<std::string>({"Guts Jewel"}));
        exclusions.history()->undo();
        QVERIFY(exclusions.names(exclusion_kind::piece) == before.at(0));
        QVERIFY(exclusions.names(exclusion_kind::decoration) == before.at(1));
        // the same lists again are no step
        exclusions.history()->redo();
        (void) form.set_conditions({{"Guts"}, true, true, 0, "", data_structures::exclusions({"Mail A"}, {"Guts Jewel"}, {}, 1, 10), 1000, 100});
        QCOMPARE(exclusions.history()->count(), 2);
    }

    void form_clear_history_clears_leave_out() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        form.clear_history();
        QCOMPARE(exclusions.history()->count(), 0);
    }

    void left_out_is_sorted() {
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(made_up_choices());
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        exclusions.toggle(exclusion_kind::piece, "Mail A");
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        const auto* left_out = child<QListWidget>(*child<exclusion_picker>(page, "excluded_pieces"), "left_out");
        QCOMPARE(left_out->count(), 2);
        QCOMPARE(left_out->item(0)->text(), QString::fromUtf8("Helm A \u2715"));
        QCOMPARE(left_out->item(1)->text(), QString::fromUtf8("Mail A \u2715"));
        QCOMPARE(child<QTabWidget>(page, "leave_out_kinds")->tabText(0), QString("Pieces (2)"));
        QCOMPARE(child<QPushButton>(form, "leave_out_summary")->text(), QString("2 pieces, 0 decorations, 0 materials"));
        QVERIFY(form.conditions().get_excluded().get_piece_names() == std::vector<std::string>({"Mail A", "Helm A"}));
    }

    // a card leaves a name out while the filter hides it
    void card_toggle_reaches_a_filtered_list() {
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(made_up_choices());
        const auto* picker = child<exclusion_picker>(page, "excluded_pieces");
        child<QLineEdit>(*picker, "filter")->setText("Mail");
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        child<QLineEdit>(*picker, "filter")->clear();
        const QList<QListWidgetItem*> found = child<QListWidget>(*picker, "names")->findItems("Helm A", Qt::MatchExactly);
        QCOMPARE(found.size(), 1);
        QCOMPARE(found.front()->checkState(), Qt::Checked);
    }

    void leave_out_summary_counts_in_words() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const auto* summary = child<QPushButton>(form, "leave_out_summary");
        QCOMPARE(summary->text(), QString("0 pieces, 0 decorations, 0 materials"));
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        exclusions.toggle(exclusion_kind::decoration, "Guts Jewel");
        exclusions.toggle(exclusion_kind::material, "Bone");
        QCOMPARE(summary->text(), QString("1 piece, 1 decoration, 1 material"));
        exclusions.toggle(exclusion_kind::piece, "Mail A");
        QCOMPARE(summary->text(), QString("2 pieces, 1 decoration, 1 material"));
    }

    void rarity_bounds_stay_in_order() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.findChild<QSpinBox*>("max_rarity")->setValue(5);
        form.findChild<QSpinBox*>("min_rarity")->setValue(9);
        QCOMPARE(form.findChild<QSpinBox*>("max_rarity")->value(), 9);
        form.findChild<QSpinBox*>("max_rarity")->setValue(2);
        QCOMPARE(form.findChild<QSpinBox*>("min_rarity")->value(), 2);
    }

    // the name under the pointer stays the same while choosing, also when the diagram grows past its area
    void skill_list_keeps_its_place_when_choosing() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        std::vector<data_structures::skill_threshold> thresholds;
        for (int index = 0; index < 30; index++) {
            thresholds.emplace_back(index + 1, index + 100, "Skill threshold number " + std::to_string(index), 10);
        }
        form.set_choices(user_data::form_choices(thresholds, {}, {}, {}, {}, {}));
        form.resize(420, 800);
        form.show();
        QVERIFY(QTest::qWaitForWindowExposed(&form));
        auto* names = child<QListWidget>(form, "names");
        const auto* scroll = child<QScrollArea>(form, "diagram_scroll");
        const auto names_place = [&form, names] { return QRect(names->mapTo(&form, QPoint()), names->size()); };
        const QRect names_at = names_place();
        const int scroll_height = scroll->height();
        const auto check_rows = [&](const int first, const int last, const Qt::CheckState state) {
            for (int row = first; row < last; row++) {
                names->item(row)->setCheckState(state);
                QApplication::processEvents();
                QCOMPARE(names_place(), names_at);
                QCOMPARE(scroll->height(), scroll_height);
            }
        };
        check_rows(0, 20, Qt::Checked);
        QTest::mouseClick(child<QPushButton>(form, "diagram_add_group"), Qt::LeftButton);
        QApplication::processEvents();
        check_rows(20, 30, Qt::Checked);
        const user_data::condition_group tree = form.conditions().get_condition();
        QCOMPARE(tree.get_leaves().size(), std::size_t(20));
        QCOMPARE(tree.get_groups().at(0).get_leaves().size(), std::size_t(10));
        check_rows(20, 30, Qt::Unchecked);
        QCOMPARE(names_place(), names_at);
    }

    void add_button_selects_group_and_focuses_find() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.show();
        (void) form.set_conditions(user_data::search_conditions(sample_tree(), true, true, 0, "", data_structures::exclusions(), 1000, 100));
        auto* diagram = form.findChild<condition_diagram*>();
        diagram_node(*diagram, "0")->findChild<QToolButton*>("diagram_add")->click();
        QCOMPARE(child<QLabel>(form, "add_target")->text(), QString("Add to Sharp"));
        QCOMPARE(form.focusWidget(), child<name_picker>(form, "skill_picker")->findChild<QLineEdit*>("filter"));
        // a checked name goes to the group the button chose
        auto* names = child<QListWidget>(form, "names");
        const std::size_t before = form.conditions().get_condition().get_groups().at(0).get_leaves().size();
        row_named(names, "Attack Up (Small)")->setCheckState(Qt::Checked);
        QCOMPARE(form.conditions().get_condition().get_groups().at(0).get_leaves().size(), before + 1);
    }

    void add_target_shows_all_for_root() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        QCOMPARE(child<QLabel>(form, "add_target")->text(), QString("Add to all"));
        (void) form.set_conditions(user_data::search_conditions(sample_tree(), true, true, 0, "", data_structures::exclusions(), 1000, 100));
        auto* diagram = form.findChild<condition_diagram*>();
        diagram_node(*diagram, "0")->findChild<QToolButton*>("diagram_add")->click();
        diagram_node(*diagram, "")->findChild<QToolButton*>("diagram_add")->click();
        QCOMPARE(child<QLabel>(form, "add_target")->text(), QString("Add to all"));
    }

    void add_target_follows_removed_group() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        (void) form.set_conditions(user_data::search_conditions(sample_tree(), true, true, 0, "", data_structures::exclusions(), 1000, 100));
        auto* diagram = form.findChild<condition_diagram*>();
        diagram_node(*diagram, "0")->findChild<QToolButton*>("diagram_add")->click();
        diagram_node(*diagram, "0")->findChild<QToolButton*>("node_remove")->click();
        QCOMPARE(child<QLabel>(form, "add_target")->text(), QString("Add to all"));
    }

    void unnamed_groups_take_their_place() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        (void) form.set_conditions(user_data::search_conditions(user_data::with_group_added(sample_tree(), {1}), true, true, 0, "", data_structures::exclusions(), 1000, 100));
        auto* diagram = form.findChild<condition_diagram*>();
        diagram_node(*diagram, "1")->findChild<QToolButton*>("diagram_add")->click();
        QCOMPARE(child<QLabel>(form, "add_target")->text(), QString("Add to group 2"));
        diagram_node(*diagram, "1/0")->findChild<QToolButton*>("diagram_add")->click();
        QCOMPARE(child<QLabel>(form, "add_target")->text(), QString("Add to group 2.1"));
        // the diagram shows the same name where the group has none
        QCOMPARE(child<QLineEdit>(*diagram_node(*diagram, "1/0"), "node_name")->placeholderText(), QString("group 2.1"));
        QCOMPARE(child<QLineEdit>(*diagram_node(*diagram, "0"), "node_name")->placeholderText(), QString("group 1"));
    }

    void add_button_is_not_a_history_step() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        (void) form.set_conditions(user_data::search_conditions(sample_tree(), true, true, 0, "", data_structures::exclusions(), 1000, 100));
        const int steps = form.skills_history()->count();
        auto* diagram = form.findChild<condition_diagram*>();
        diagram_node(*diagram, "0")->findChild<QToolButton*>("diagram_add")->click();
        QCOMPARE(form.skills_history()->count(), steps);
    }

    void chosen_names_go_to_the_selected_group() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.show();
        const QListWidget* names = child<QListWidget>(form, "names");
        row_named(names, "Guts")->setCheckState(Qt::Checked);
        QTest::mouseClick(child<QPushButton>(form, "diagram_add_group"), Qt::LeftButton);
        QCOMPARE(row_named(names, "Guts")->checkState(), Qt::Unchecked);
        row_named(names, "Focus")->setCheckState(Qt::Checked);
        const user_data::condition_group tree = form.conditions().get_condition();
        QVERIFY(tree.get_leaves() == std::vector<user_data::condition_leaf>({user_data::condition_leaf("Guts")}));
        QVERIFY(tree.get_groups().at(0).get_leaves() == std::vector<user_data::condition_leaf>({user_data::condition_leaf("Focus")}));
        QTest::mouseClick(diagram_node(form, ""), Qt::LeftButton);
        QCOMPARE(row_named(names, "Guts")->checkState(), Qt::Checked);
        QCOMPARE(row_named(names, "Focus")->checkState(), Qt::Unchecked);
        QVERIFY(diagram_node(form, "")->property("selected").toBool());
    }

    void form_marks_a_group_left_invalid() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::condition_group tree("", std::nullopt, true, {{"Focus"}}, {{"", 2, true, {{"Guts"}, {"No Such Skill"}}, {}}});
        const std::vector<user_data::missing_name> missing =
            form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QCOMPARE(missing.size(), std::size_t(1));
        QCOMPARE(missing.front().get_kind(), std::string("skill threshold"));
        QCOMPARE(missing.front().get_name(), std::string("No Such Skill"));
        QVERIFY(form.conditions().get_condition().get_groups().at(0).get_leaves() == std::vector<user_data::condition_leaf>({user_data::condition_leaf("Guts")}));
        QVERIFY(diagram_node(form, "0")->property("invalid").toBool());
        QVERIFY(!child<QPushButton>(form, "search_button")->isEnabled());
        QVERIFY(!child<QPushButton>(form, "extra_button")->isEnabled());
        child<QComboBox>(*diagram_node(form, "0"), "node_at_least")->setCurrentIndex(0);
        QVERIFY(!diagram_node(form, "0")->property("invalid").toBool());
        QVERIFY(child<QPushButton>(form, "search_button")->isEnabled());
        QVERIFY(child<QPushButton>(form, "extra_button")->isEnabled());
    }

    void clicking_inside_a_group_selects_it() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        show_form_with_a_group(form);
        const QPointer<QLineEdit> name = child<QLineEdit>(*diagram_node(form, "0"), "node_name");
        click_in_window(form, name);
        QVERIFY(diagram_node(form, "0")->property("selected").toBool());
        QVERIFY(!name.isNull() && name->isVisible());
        const QListWidget* names = child<QListWidget>(form, "names");
        QCOMPARE(row_named(names, "Focus")->checkState(), Qt::Checked);
        QCOMPARE(row_named(names, "Guts")->checkState(), Qt::Unchecked);
    }

    void typed_group_name_survives_the_next_click() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        show_form_with_a_group(form);
        auto* name = child<QLineEdit>(*diagram_node(form, "0"), "node_name");
        name->setFocus();
        QTest::keyClicks(name, "Sharp");
        QTest::mouseClick(child<QToolButton>(*diagram_node(form, "0", 1), "node_remove"), Qt::LeftButton);
        user_data::condition_group group = form.conditions().get_condition().get_groups().at(0);
        QCOMPARE(group.get_name(), std::string("Sharp"));
        QCOMPARE(group.get_leaves().size(), std::size_t(1));
        name = child<QLineEdit>(*diagram_node(form, "0"), "node_name");
        name->setFocus();
        QTest::keyClicks(name, "ening");
        click_in_window(form, child<QCheckBox>(*diagram_node(form, "0", 0), "node_enabled"));
        group = form.conditions().get_condition().get_groups().at(0);
        QCOMPARE(group.get_name(), std::string("Sharpening"));
        QVERIFY(!group.get_leaves().at(0).is_enabled());
    }

    void wheel_over_a_count_leaves_it() {
        condition_diagram diagram;
        diagram_edits edits(diagram);
        diagram.show_tree(sample_tree(), {}, {});
        diagram.show();
        auto* count = child<QComboBox>(*diagram_node(diagram, "0"), "node_at_least");
        const int before = count->currentIndex();
        const QPointF at = count->rect().center();
        QWheelEvent wheel(at, count->mapToGlobal(at), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(count, &wheel);
        QCOMPARE(count->currentIndex(), before);
        QCOMPARE(edits.count, 0);
    }

    void lower_threshold_left_off_can_be_unchecked() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::condition_group tree("", std::nullopt, true, {{"Attack Up (Small)", false}}, {});
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        const QListWidget* names = child<QListWidget>(form, "names");
        row_named(names, "Attack Up (Medium)")->setCheckState(Qt::Checked);
        QVERIFY(form.conditions().get_condition().get_leaves() ==
                std::vector<user_data::condition_leaf>({user_data::condition_leaf("Attack Up (Small)", false), user_data::condition_leaf("Attack Up (Medium)")}));
        QVERIFY(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled);
        row_named(names, "Attack Up (Small)")->setCheckState(Qt::Unchecked);
        QVERIFY(form.conditions().get_condition().get_leaves() == std::vector<user_data::condition_leaf>({user_data::condition_leaf("Attack Up (Medium)")}));
        QVERIFY(!(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled));
    }

    void diagram_lines_stand_out_in_both_palettes() {
        for (const QPalette& palette : contrast_palettes()) {
            const QColor line = line_colour(palette);
            QVERIFY2(std::abs(line.lightness() - palette.color(QPalette::Window).lightness()) >= 60, qPrintable(line.name()));
            QVERIFY2(std::abs(line.lightness() - palette.color(QPalette::Base).lightness()) >= 60, qPrintable(line.name()));
        }
    }

    void extra_row_turns_on_a_threshold_left_off() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::condition_group tree("", std::nullopt, true, {{"Focus"}, {"Guts", false}}, {});
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        form.add_skills({"Guts"});
        QVERIFY(form.conditions().get_condition().get_leaves() ==
                std::vector<user_data::condition_leaf>({user_data::condition_leaf("Focus"), user_data::condition_leaf("Guts")}));
    }

    void higher_threshold_replaces_within_the_group() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.show();
        const QListWidget* names = child<QListWidget>(form, "names");
        row_named(names, "Attack Up (Small)")->setCheckState(Qt::Checked);
        QTest::mouseClick(child<QPushButton>(form, "diagram_add_group"), Qt::LeftButton);
        QVERIFY(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled);
        row_named(names, "Attack Up (Small)")->setCheckState(Qt::Checked);
        row_named(names, "Attack Up (Medium)")->setCheckState(Qt::Checked);
        const user_data::condition_group tree = form.conditions().get_condition();
        QVERIFY(tree.get_leaves() == std::vector<user_data::condition_leaf>({user_data::condition_leaf("Attack Up (Small)")}));
        QVERIFY(tree.get_groups().at(0).get_leaves() == std::vector<user_data::condition_leaf>({user_data::condition_leaf("Attack Up (Medium)")}));
        QVERIFY(!(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled));
    }

    void picker_filters_by_part_of_the_name() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        name_picker* skills = form.findChild<name_picker*>("skill_picker");
        QVERIFY(skills != nullptr);
        skills->findChild<QLineEdit*>()->setText("atk");
        const QListWidget* list = skills->findChild<QListWidget*>("names");
        QStringList shown;
        for (int row = 0; row < list->count(); row++) {
            if (!list->item(row)->isHidden()) {
                shown << list->item(row)->text();
            }
        }
        QCOMPARE(shown, QStringList({"Abnormal Sts Atk Up"}));
    }

    void picking_a_higher_threshold_drops_the_lower() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const QListWidget* names = child<name_picker>(form, "skill_picker")->findChild<QListWidget*>("names");
        row_named(names, "Attack Up (Small)")->setCheckState(Qt::Checked);
        row_named(names, "Attack Up (Medium)")->setCheckState(Qt::Checked);
        QCOMPARE(form.conditions().wanted_thresholds(), std::vector<std::string>({"Attack Up (Medium)"}));
        QVERIFY(!(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled));
        QVERIFY(row_named(names, "Guts")->flags() & Qt::ItemIsEnabled);
        row_named(names, "Attack Up (Medium)")->setCheckState(Qt::Unchecked);
        QVERIFY(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled);
    }

    void form_replaces_the_lower_threshold() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const QListWidget* names = child<name_picker>(form, "skill_picker")->findChild<QListWidget*>("names");
        row_named(names, "Attack Up (Small)")->setCheckState(Qt::Checked);
        row_named(names, "Guts")->setCheckState(Qt::Checked);
        const QSignalSpy changes(&form, &search_form::changed);
        form.add_skills({"Attack Up (Medium)", "Focus"});
        QCOMPARE(form.conditions().wanted_thresholds(), std::vector<std::string>({"Guts", "Attack Up (Medium)", "Focus"}));
        QVERIFY(changes.count() >= 1);
    }

    void clicking_a_name_toggles_once() {
        name_picker picker("Find a skill");
        picker.set_names({"Focus", "Guts"});
        picker.resize(300, 400);
        picker.show();
        QVERIFY(QTest::qWaitForWindowExposed(&picker));
        auto* names = child<QListWidget>(picker, "names");
        QSignalSpy toggles(&picker, &name_picker::toggled);
        QListWidgetItem* guts = row_named(names, "Guts");
        const QRect text = part_of_row(names, guts, QStyle::SE_ItemViewItemText);
        const QRect box = part_of_row(names, guts, QStyle::SE_ItemViewItemCheckIndicator);
        QVERIFY(!text.intersects(box));
        const QPoint on_text(text.left() + names->fontMetrics().horizontalAdvance("Gu"), text.center().y());
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, on_text);
        QCOMPARE(picker.chosen(), std::vector<std::string>({"Guts"}));
        QCOMPARE(toggles.count(), 1);
        QCOMPARE(toggles.at(0).at(0).value<std::string>(), std::string("Guts"));
        QVERIFY(toggles.at(0).at(1).toBool());
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, on_text);
        QVERIFY(picker.chosen().empty());
        QCOMPARE(toggles.count(), 2);
        QVERIFY(!toggles.at(1).at(1).toBool());
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, box.center());
        QCOMPARE(picker.chosen(), std::vector<std::string>({"Guts"}));
        names->setCurrentItem(guts);
        names->setFocus();
        QTest::keyClick(names, Qt::Key_Space);
        QVERIFY(picker.chosen().empty());
        QCOMPARE(toggles.count(), 4);
        QVERIFY(picker.set_chosen({"Focus", "Nothing"}) == std::vector<std::string>({"Nothing"}));
        QCOMPARE(picker.chosen(), std::vector<std::string>({"Focus"}));
        QCOMPARE(toggles.count(), 4);
    }

    // a point on the text of a row, away from its check box
    QPoint on_row_text(const QListWidget* names, const QListWidgetItem* item) {
        const QRect text = part_of_row(names, item, QStyle::SE_ItemViewItemText);
        return {text.left() + names->fontMetrics().horizontalAdvance("He"), text.center().y()};
    }

    void checked_list_click_on_row_text_toggles() {
        checked_list list("Find");
        list.set_names({"Focus", "Guts"});
        list.resize(300, 400);
        list.show();
        QVERIFY(QTest::qWaitForWindowExposed(&list));
        auto* names = child<QListWidget>(list, "names");
        QSignalSpy toggles(&list, &checked_list::toggled);
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, on_row_text(names, row_named(names, "Guts")));
        QCOMPARE(list.checked(), std::vector<std::string>({"Guts"}));
        QCOMPARE(toggles.count(), 1);
        QCOMPARE(toggles.at(0).at(0).value<std::string>(), std::string("Guts"));
        QVERIFY(toggles.at(0).at(1).toBool());
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, on_row_text(names, row_named(names, "Guts")));
        QVERIFY(list.checked().empty());
        QCOMPARE(toggles.count(), 2);
        QVERIFY(!toggles.at(1).at(1).toBool());
    }

    void checked_list_space_skips_hidden_row() {
        checked_list list("Find");
        list.set_names({"Focus", "Guts"});
        auto* names = child<QListWidget>(list, "names");
        names->setCurrentItem(row_named(names, "Guts"));
        child<QLineEdit>(list, "filter")->setText("Foc");
        QSignalSpy toggles(&list, &checked_list::toggled);
        QTest::keyClick(names, Qt::Key_Space);
        QCOMPARE(toggles.count(), 0);
        QVERIFY(list.checked().empty());
    }

    void checked_list_set_checked_is_quiet() {
        checked_list list("Find");
        list.set_names({"Focus", "Guts"});
        QSignalSpy toggles(&list, &checked_list::toggled);
        list.set_checked({"Guts"});
        list.set_blocked({"Focus"});
        QCOMPARE(list.checked(), std::vector<std::string>({"Guts"}));
        QVERIFY(!(row_named(child<QListWidget>(list, "names"), "Focus")->flags() & Qt::ItemIsEnabled));
        QCOMPARE(toggles.count(), 0);
    }

    void exclusion_row_click_toggles_like_skills() {
        exclusion_list exclusions;
        exclusion_picker picker(exclusion_kind::piece, &exclusions, "Find a piece");
        picker.set_names({"Helm A", "Mail A"});
        picker.resize(500, 400);
        picker.show();
        QVERIFY(QTest::qWaitForWindowExposed(&picker));
        auto* names = child<QListWidget>(picker, "names");
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, on_row_text(names, row_named(names, "Helm A")));
        QVERIFY(exclusions.contains(exclusion_kind::piece, "Helm A"));
        QCOMPARE(row_named(names, "Helm A")->checkState(), Qt::Checked);
        names->setCurrentItem(row_named(names, "Mail A"));
        names->setFocus();
        QTest::keyClick(names, Qt::Key_Space);
        QVERIFY(exclusions.contains(exclusion_kind::piece, "Mail A"));
    }

    void exclusion_row_click_while_locked_changes_nothing() {
        exclusion_list exclusions;
        exclusion_picker picker(exclusion_kind::piece, &exclusions, "Find a piece");
        picker.set_names({"Helm A", "Mail A"});
        picker.resize(500, 400);
        picker.show();
        QVERIFY(QTest::qWaitForWindowExposed(&picker));
        exclusions.set_locked(true);
        auto* names = child<QListWidget>(picker, "names");
        QTest::mouseClick(names->viewport(), Qt::LeftButton, {}, on_row_text(names, row_named(names, "Helm A")));
        QVERIFY(!exclusions.contains(exclusion_kind::piece, "Helm A"));
        QCOMPARE(row_named(names, "Helm A")->checkState(), Qt::Unchecked);
    }

    void picker_filters_by_group_and_text() {
        name_picker picker("Find a skill");
        picker.set_names({"Alpha", "Beta", "Delta", "Gamma"});
        picker.set_groups("Letters", {{"First", {"Alpha", "Beta"}}, {"Second", {"Beta", "Delta"}}});
        auto* groups = child<QComboBox>(picker, "group_filter");
        const QListWidget* list = child<QListWidget>(picker, "names");
        QCOMPARE(groups->count(), 3);
        QCOMPARE(groups->itemText(0), QString("All"));
        QCOMPARE(groups->itemText(2), QString("Second"));
        QCOMPARE(groups->currentIndex(), 0);
        QCOMPARE(groups->accessibleName(), QString("Letters"));
        QCOMPARE(shown_names(list), QStringList({"Alpha", "Beta", "Delta", "Gamma"}));
        groups->setCurrentIndex(2);
        QCOMPARE(shown_names(list), QStringList({"Beta", "Delta"}));
        picker.findChild<QLineEdit*>()->setText("del");
        QCOMPARE(shown_names(list), QStringList({"Delta"}));
        groups->setCurrentIndex(0);
        QCOMPARE(shown_names(list), QStringList({"Delta"}));
        picker.findChild<QLineEdit*>()->setText("");
        groups->setCurrentIndex(1);
        picker.set_groups("Letters", {{"First", {"Alpha", "Beta"}}});
        QCOMPARE(groups->currentIndex(), 0);
        QCOMPARE(shown_names(list).size(), 4);
    }

    void group_change_keeps_checks() {
        name_picker picker("Find a skill");
        picker.set_names({"Alpha", "Beta"});
        picker.set_groups("Letters", {{"First", {"Alpha"}}, {"Second", {"Beta"}}});
        QVERIFY(picker.set_chosen({"Alpha"}).empty());
        const QSignalSpy toggles(&picker, &name_picker::toggled);
        child<QComboBox>(picker, "group_filter")->setCurrentIndex(2);
        QCOMPARE(picker.chosen(), std::vector<std::string>({"Alpha"}));
        QCOMPARE(toggles.count(), 0);
    }

    void tab_goes_from_group_to_search_to_list() {
        name_picker picker("Find a skill");
        picker.set_names({"Alpha", "Beta"});
        picker.set_groups("Letters", {{"First", {"Alpha"}}});
        picker.resize(300, 400);
        picker.show();
        picker.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&picker));
        auto* groups = child<QComboBox>(picker, "group_filter");
        groups->setFocus();
        QCOMPARE(QApplication::focusWidget(), groups);
        QTest::keyClick(groups, Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), picker.findChild<QLineEdit*>());
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
        QCOMPARE(QApplication::focusWidget(), child<QListWidget>(picker, "names"));
    }

    void narrow_picker_keeps_the_search_readable() {
        name_picker picker("Find a skill");
        picker.set_names({"Alpha"});
        picker.set_groups("Letters", {{"A rather long group name", {"Alpha"}}});
        picker.show();
        picker.resize(1, 300);
        QVERIFY(QTest::qWaitForWindowExposed(&picker));
        const QLineEdit* search = picker.findChild<QLineEdit*>();
        QVERIFY(search->width() >= search->fontMetrics().averageCharWidth() * 12);
    }

    void space_skips_a_hidden_row() {
        name_picker picker("Find a skill");
        picker.set_names({"Alpha", "Beta"});
        picker.set_groups("Letters", {{"First", {"Beta"}}});
        picker.show();
        picker.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&picker));
        auto* names = child<QListWidget>(picker, "names");
        names->setCurrentItem(row_named(names, "Alpha"));
        child<QComboBox>(picker, "group_filter")->setCurrentIndex(1);
        QVERIFY(row_named(names, "Alpha")->isHidden());
        names->setFocus();
        QTest::keyClick(names, Qt::Key_Space);
        QVERIFY(picker.chosen().empty());
    }

    void group_change_keeps_blocks() {
        name_picker picker("Find a skill");
        picker.set_names({"Alpha", "Beta", "Gamma"});
        picker.set_groups("Letters", {{"First", {"Gamma"}}});
        picker.set_blocked({"Beta"});
        QVERIFY(picker.set_chosen({"Alpha"}).empty());
        auto* groups = child<QComboBox>(picker, "group_filter");
        groups->setCurrentIndex(1);
        groups->setCurrentIndex(0);
        const QListWidget* names = child<QListWidget>(picker, "names");
        QVERIFY(!(row_named(names, "Beta")->flags() & Qt::ItemIsEnabled));
        QVERIFY(row_named(names, "Alpha")->flags() & Qt::ItemIsEnabled);
        QCOMPARE(picker.chosen(), std::vector<std::string>({"Alpha"}));
    }

    void group_turns_with_the_wheel_only_with_focus() {
        name_picker picker("Find a skill");
        picker.set_names({"Alpha", "Beta"});
        picker.set_groups("Letters", {{"First", {"Alpha"}}, {"Second", {"Beta"}}});
        picker.show();
        QVERIFY(QTest::qWaitForWindowExposed(&picker));
        auto* groups = child<QComboBox>(picker, "group_filter");
        child<QListWidget>(picker, "names")->setFocus();
        QVERIFY(!groups->hasFocus());
        const QPointF inside(groups->rect().center());
        QWheelEvent wheel(inside, groups->mapToGlobal(inside), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(groups, &wheel);
        QCOMPARE(groups->currentIndex(), 0);
        QCOMPARE(groups->focusPolicy(), Qt::StrongFocus);
    }

    void form_offers_skill_groups() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        const auto* groups = child<name_picker>(form, "skill_picker")->findChild<QComboBox*>("group_filter");
        QVERIFY(groups != nullptr);
        QVERIFY(groups->isHidden());
        form.set_choices(user_data::form_choices({{35, 1, "Alpha", 10}, {52, 2, "Delta", 10}}, {}, {}, {}, {}, {}));
        QVERIFY(!groups->isHidden());
        QCOMPARE(groups->count(), 3);
        QCOMPARE(groups->itemText(1), QString("Attack"));
        QCOMPARE(groups->itemText(2), QString("Gathering"));
        QCOMPARE(groups->accessibleName(), QString("Skill group"));
    }

    void blocking_keeps_the_filter() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        auto* skills = child<name_picker>(form, "skill_picker");
        skills->findChild<QLineEdit*>()->setText("Guts");
        form.add_skills({"Attack Up (Medium)"});
        const QListWidget* names = skills->findChild<QListWidget*>("names");
        QVERIFY(row_named(names, "Attack Up (Small)")->isHidden());
        QVERIFY(!row_named(names, "Guts")->isHidden());
        skills->findChild<QLineEdit*>()->setText("");
        QVERIFY(!row_named(names, "Attack Up (Small)")->isHidden());
        QVERIFY(!(row_named(names, "Attack Up (Small)")->flags() & Qt::ItemIsEnabled));
    }

    void max_penalties_keeps_any_value() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 7, 100));
        QCOMPARE(form.conditions().get_max_negative_thresholds(), 7);
        form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QCOMPARE(form.findChild<QComboBox*>("max_penalties")->currentText(), QString("Any"));
    }

    void missing_set_is_marked() {
        const user_data::saved_set saved({"Gone Helm", "Mail A", "Vambraces A", "Coil A", "Greaves A"}, 1, {{"Guts Jewel", 2}}, {}, 0, 0, 0, 0, {"Guts"});
        missing_card card(saved, {user_data::missing_name("armor piece", "Gone Helm")});
        QVERIFY2(card.header_text().contains("Gone Helm (missing)"), qPrintable(card.header_text()));
        QVERIFY(!card.header_text().contains("Mail A (missing)"));
        // a missing name of another set is not named here
        missing_card other(saved, {user_data::missing_name("armor piece", "Lost Mail")});
        QVERIFY(!other.header_text().contains("Lost Mail"));
    }

    void missing_card_without_game_has_blank_icons() {
        const user_data::saved_set saved({"Gone Helm", "Mail A", "Vambraces A", "Coil A", "Greaves A"}, 1, {{"Guts Jewel", 2}}, {}, 0, 0, 0, 0, {"Guts"});
        missing_card card(saved, {user_data::missing_name("armor piece", "Gone Helm")});
        card.toggle();
        card.show();
        QVERIFY(card.is_open());
        QVERIFY(!game_icons::none()->has_icons());
    }

    void missing_card_follows_a_palette_change() {
        exclusion_list exclusions;
        const auto [switched, fresh] = switched_and_fresh(
            [&exclusions] {
                auto view = std::make_unique<results_view>(&exclusions);
                const user_data::saved_set saved({"Gone Helm", "Mail A", "Vambraces A", "Coil A", "Greaves A"}, 1, {{"Guts Jewel", 2}}, {}, 0, 0, 0, 0, {"Guts"});
                view->show_sets({std::nullopt}, {saved}, {user_data::missing_name("armor piece", "Gone Helm")}, nullptr, game_icons::none(),
                                user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
                view->findChildren<set_card*>().front()->toggle();
                return view;
            },
            picture_palette(false), picture_palette(true));
        QCOMPARE(switched, fresh);
    }

    void made_up_card_follows_a_palette_change() {
        const std::unique_ptr<made_up_found> found = made_up_search();
        QCOMPARE(found->sets.size(), std::size_t(1));
        exclusion_list exclusions;
        const auto [switched, fresh] = switched_and_fresh([&] { return made_up_column(*found, &exclusions, 1); }, picture_palette(false), picture_palette(true));
        QCOMPARE(switched, fresh);
    }

    // a card that comes while a search runs takes the new colours
    void card_added_after_a_switch_matches() {
        const std::unique_ptr<made_up_found> found = made_up_search();
        exclusion_list exclusions;
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        QApplication::setPalette(picture_palette(true));
        const std::unique_ptr<card_column> fresh = made_up_column(*found, &exclusions, 2);
        const QImage fresh_picture = picture_of(*fresh);
        QApplication::setPalette(picture_palette(false));
        const std::unique_ptr<card_column> switched = made_up_column(*found, &exclusions, 1);
        (void) picture_of(*switched);
        QApplication::setPalette(picture_palette(true));
        recolour_tree(switched.get());
        add_made_up_card(*switched, *found, &exclusions)->toggle();
        QCOMPARE(picture_of(*switched), fresh_picture);
    }

    void reopened_card_matches_after_a_switch() {
        const std::unique_ptr<made_up_found> found = made_up_search();
        exclusion_list exclusions;
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        QApplication::setPalette(picture_palette(true));
        const std::unique_ptr<card_column> fresh = made_up_column(*found, &exclusions, 1);
        const QImage fresh_picture = picture_of(*fresh);
        QApplication::setPalette(picture_palette(false));
        const std::unique_ptr<card_column> switched = made_up_column(*found, &exclusions, 1);
        (void) picture_of(*switched);
        auto* card = switched->findChild<set_card*>();
        card->toggle();
        (void) picture_of(*switched);
        QApplication::setPalette(picture_palette(true));
        recolour_tree(switched.get());
        card->toggle();
        QCOMPARE(picture_of(*switched), fresh_picture);
    }

    void two_switches_match_the_first_palette() {
        const std::unique_ptr<made_up_found> found = made_up_search();
        exclusion_list exclusions;
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        QApplication::setPalette(picture_palette(false));
        const std::unique_ptr<card_column> fresh = made_up_column(*found, &exclusions, 1);
        const QImage fresh_picture = picture_of(*fresh);
        const std::unique_ptr<card_column> switched = made_up_column(*found, &exclusions, 1);
        (void) picture_of(*switched);
        for (const bool dark : {true, false}) {
            QApplication::setPalette(picture_palette(dark));
            recolour_tree(switched.get());
            (void) picture_of(*switched);
        }
        QCOMPARE(picture_of(*switched), fresh_picture);
    }

    void missing_card_has_no_buttons() {
        const user_data::saved_set saved({"Gone Helm", "Mail A", "Vambraces A", "Coil A", "Greaves A"}, 1, {{"Guts Jewel", 2}}, {}, 0, 0, 0, 0, {"Guts"});
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show_sets({std::nullopt}, {saved}, {user_data::missing_name("armor piece", "Gone Helm")}, nullptr, game_icons::none(),
                       user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        const QList<set_card*> cards = view.findChildren<set_card*>();
        QCOMPARE(cards.size(), 1);
        cards.front()->toggle();
        QVERIFY(leave_out_buttons(*cards.front()).isEmpty());
        exclusions.toggle(exclusion_kind::piece, "Mail A");
        exclusions.toggle(exclusion_kind::decoration, "Guts Jewel");
        QVERIFY(cards.front()->header_text().contains("Gone Helm (missing)"));
    }

    void sets_empty_before_search() {
        exclusion_list exclusions;
        results_view view(&exclusions);
        QCOMPARE(empty_title(view, "results_empty"), QString("No search yet"));
        QCOMPARE(empty_line(view, "results_empty"), QString("Pick skills, then Search."));
        // without game data there is no icon
        QVERIFY(!empty_icon_shown(view, "results_empty"));
        const user_data::saved_set saved({"Gone Helm", "Mail A", "Vambraces A", "Coil A", "Greaves A"}, 1, {{"Guts Jewel", 2}}, {}, 0, 0, 0, 0, {"Guts"});
        view.show_sets({std::nullopt}, {saved}, {}, nullptr, game_icons::none(), user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(empty_title(view, "results_empty").isEmpty());
        view.show_no_search();
        QCOMPARE(empty_title(view, "results_empty"), QString("No search yet"));
    }

    void no_sets_without_limits_has_no_line() {
        exclusion_list exclusions;
        results_view view(&exclusions);
        view.show_no_sets("Rarity 1–" "1");
        QCOMPARE(empty_title(view, "results_empty"), QString("No sets found"));
        QCOMPARE(empty_line(view, "results_empty"), QString("Rarity 1–" "1"));
        view.show_no_sets({});
        QCOMPARE(empty_title(view, "results_empty"), QString("No sets found"));
        QVERIFY(empty_line(view, "results_empty").isEmpty());
    }

    void extra_empty_before_run() {
        extra_skills_page page;
        QCOMPARE(empty_title(page, "extra_empty"), QString("No extra skills yet"));
        QCOMPARE(empty_line(page, "extra_empty"), QString("Find Extra Skills shows what else fits."));
        page.show_running({"Guts"});
        QVERIFY(empty_title(page, "extra_empty").isEmpty());
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}}, {}, true, true), 0.5);
        QVERIFY(empty_title(page, "extra_empty").isEmpty());
        page.clear();
        QCOMPARE(empty_title(page, "extra_empty"), QString("No extra skills yet"));
    }

    void left_out_empty_per_kind() {
        exclusion_list exclusions;
        leave_out_page page(&exclusions);
        page.set_choices(made_up_choices());
        const auto* pieces = child<exclusion_picker>(page, "excluded_pieces");
        const auto* decorations = child<exclusion_picker>(page, "excluded_decorations");
        QCOMPARE(empty_title(*pieces, "left_out_empty"), QString("Nothing left out"));
        QVERIFY(empty_line(*pieces, "left_out_empty").isEmpty());
        QCOMPARE(empty_title(*decorations, "left_out_empty"), QString("Nothing left out"));
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        QVERIFY(empty_title(*pieces, "left_out_empty").isEmpty());
        QCOMPARE(empty_title(*decorations, "left_out_empty"), QString("Nothing left out"));
        exclusions.toggle(exclusion_kind::piece, "Helm A");
        QCOMPARE(empty_title(*pieces, "left_out_empty"), QString("Nothing left out"));
    }

    void notice_and_diagram_follow_a_palette_change() {
        const auto [notice_switched, notice_fresh] = switched_and_fresh(
            [] {
                auto bar = std::make_unique<notice_bar>();
                bar->show_notice(notice_kind::warning, notices::notice_text("The save changed.", "details"), "Read Save");
                return bar;
            },
            picture_palette(false), picture_palette(true), QSize(600, 60));
        QCOMPARE(notice_switched, notice_fresh);
        const auto [diagram_switched, diagram_fresh] = switched_and_fresh(
            [] {
                auto diagram = std::make_unique<condition_diagram>();
                diagram->show_tree(sample_tree(), {0}, {{1}});
                return diagram;
            },
            picture_palette(false), picture_palette(true), QSize(700, 300));
        QCOMPARE(diagram_switched, diagram_fresh);
    }

    void notice_shown_after_a_switch_matches() {
        const auto show = [](notice_bar& bar) { bar.show_notice(notice_kind::error, notices::notice_text("The game data file is damaged.", "x")); };
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        QApplication::setPalette(picture_palette(true));
        notice_bar fresh;
        show(fresh);
        fresh.resize(600, 60);
        QCoreApplication::processEvents();
        const QImage fresh_picture = fresh.grab().toImage();
        QApplication::setPalette(picture_palette(false));
        notice_bar switched;
        switched.resize(600, 60);
        QCoreApplication::processEvents();
        QApplication::setPalette(picture_palette(true));
        recolour_tree(&switched);
        show(switched);
        QCoreApplication::processEvents();
        QCOMPARE(switched.grab().toImage(), fresh_picture);
    }

    // an error stays until its cause is gone, a warning and a message can be closed
    void notice_bar_kinds() {
        notice_bar bar;
        bar.show();
        bar.show_notice(notice_kind::error, notices::notice_text("The game data file is damaged. Import it again.", "x"));
        QVERIFY(bar.isVisible());
        QCOMPARE(bar.kind(), notice_kind::error);
        QVERIFY(!bar.findChild<QToolButton*>("notice_close")->isVisible());
        QCOMPARE(bar.findChild<QLabel*>("notice_sentence")->text(), QString("The game data file is damaged. Import it again."));
        QVERIFY(!bar.findChild<QLabel*>("notice_icon")->pixmap().isNull());
        for (const notice_kind kind : {notice_kind::warning, notice_kind::info}) {
            bar.show_notice(kind, notices::notice_text("Something.", ""));
            QCOMPARE(bar.kind(), kind);
            QVERIFY(bar.findChild<QToolButton*>("notice_close")->isVisible());
        }
    }

    // Details opens the technical text under the sentence and closes it again
    void notice_bar_toggles_details() {
        notice_bar bar;
        bar.show();
        bar.show_notice(notice_kind::error, notices::notice_text("The game data file is damaged. Import it again.", "Query failed: file is not a database"));
        auto* toggle = bar.findChild<QToolButton*>("notice_toggle");
        auto* details = bar.findChild<QTextEdit*>("notice_details");
        QVERIFY(toggle->isVisible());
        QCOMPARE(toggle->text(), QString("Details"));
        QVERIFY(!details->isVisible());
        toggle->click();
        QVERIFY(details->isVisible());
        QCOMPARE(details->toPlainText(), QString("Query failed: file is not a database"));
        QCOMPARE(toggle->text(), QString("Hide Details"));
        QVERIFY(details->textInteractionFlags() & Qt::TextSelectableByMouse);
        toggle->click();
        QVERIFY(!details->isVisible());
        QCOMPARE(toggle->text(), QString("Details"));
    }

    void notice_bar_without_details_has_no_toggle() {
        notice_bar bar;
        bar.show();
        bar.show_notice(notice_kind::warning, notices::notice_text("Not a save file.", ""));
        QVERIFY(!bar.findChild<QToolButton*>("notice_toggle")->isVisible());
        QVERIFY(!bar.findChild<QTextEdit*>("notice_details")->isVisible());
    }

    // the button of a notice tells the window, a notice without one shows none
    void notice_bar_action_can_be_disabled() {
        notice_bar bar;
        bar.show_notice(notice_kind::warning, notices::notice_text("Something.", ""), "Import again");
        auto* action = bar.findChild<QPushButton*>("notice_action");
        bar.set_action_enabled(false);
        QVERIFY(!action->isEnabled());
        bar.set_action_enabled(true);
        QVERIFY(action->isEnabled());
    }

    // a notice shown again keeps the ground of its kind, not a tint of a tint
    void notice_bar_shown_twice_keeps_its_ground() {
        notice_bar bar;
        bar.show_notice(notice_kind::error, notices::notice_text("Something.", ""));
        const QString first = bar.styleSheet();
        bar.show_notice(notice_kind::error, notices::notice_text("Something else.", ""));
        QCOMPARE(bar.styleSheet(), first);
        QVERIFY(first.contains(notice_colours::of(notice_kind::error, QApplication::palette()).get_ground().name()));
    }

    void notice_bar_action() {
        notice_bar bar;
        bar.show();
        QSignalSpy clicked(&bar, &notice_bar::action_clicked);
        bar.show_notice(notice_kind::warning, notices::notice_text("The file is not an ISO image. The old game data is still in use.", "t"), "Import again");
        auto* action = bar.findChild<QPushButton*>("notice_action");
        QVERIFY(action->isVisible());
        QCOMPARE(action->text(), QString("Import again"));
        action->click();
        QCOMPARE(clicked.count(), 1);
        bar.show_notice(notice_kind::warning, notices::notice_text("Something.", ""));
        QVERIFY(!action->isVisible());
    }

    void notice_bar_close() {
        notice_bar bar;
        bar.show();
        QSignalSpy closed(&bar, &notice_bar::closed);
        bar.show_notice(notice_kind::info, notices::notice_text("36 skill combinations, the search may be slow.", ""));
        bar.findChild<QToolButton*>("notice_close")->click();
        QVERIFY(!bar.isVisible());
        QCOMPARE(closed.count(), 1);
        bar.show();
        bar.clear();
        QVERIFY(!bar.isVisible());
    }

    // a closed notice comes back with the next one of its source
    void notice_bar_shows_again_after_close() {
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* bar = new notice_bar(&window);
        layout->addWidget(bar);
        window.show();
        bar->show_notice(notice_kind::warning, notices::notice_text("One.", ""));
        bar->findChild<QToolButton*>("notice_close")->click();
        QVERIFY(!bar->isVisible());
        bar->show_notice(notice_kind::warning, notices::notice_text("Two.", ""));
        QVERIFY(bar->isVisible());
    }

    // a long path or SQL in the details wraps and leaves the window as wide as it was
    void notice_bar_long_details_do_not_widen() {
        notice_bar bar;
        bar.show();
        QString path = "/mnt/";
        for (int index = 0; index < 400; index++) {
            path += QString::fromUtf8("folder-č");
        }
        bar.show_notice(notice_kind::error, notices::notice_text("The saved data file cannot be opened.", path.toStdString()));
        bar.findChild<QToolButton*>("notice_toggle")->click();
        QVERIFY2(bar.minimumSizeHint().width() < 600, qPrintable(QString::number(bar.minimumSizeHint().width())));
    }

    // a path without spaces breaks anywhere, so all of it shows without scrolling sideways
    void notice_bar_long_path_wraps_without_scrolling() {
        notice_bar bar;
        bar.resize(500, 300);
        bar.show();
        QString path = "/mnt/";
        for (int index = 0; index < 400; index++) {
            path += QString::fromUtf8("folderč");
        }
        bar.show_notice(notice_kind::error, notices::notice_text("The saved data file cannot be opened.", path.toStdString()));
        bar.findChild<QToolButton*>("notice_toggle")->click();
        QApplication::processEvents();
        const auto* details = bar.findChild<QTextEdit*>("notice_details");
        QVERIFY(details->isVisible());
        QCOMPARE(details->horizontalScrollBar()->maximum(), 0);
    }

    // the border and the text of every kind reach their minimum, and the bar uses those colours
    void notice_bar_reaches_contrast() {
        for (const QPalette& palette : contrast_palettes()) {
            for (const notice_kind kind : {notice_kind::error, notice_kind::warning, notice_kind::info}) {
                const notice_colours colours = notice_colours::of(kind, palette);
                const QString name = palette.color(QPalette::Window).name();
                QVERIFY2(contrast(colours.get_border(), colours.get_ground()) >= GRAPHIC_CONTRAST, qPrintable(name));
                QVERIFY2(contrast(colours.get_border(), palette.color(QPalette::Window)) >= GRAPHIC_CONTRAST, qPrintable(name));
                QVERIFY2(contrast(colours.get_text(), colours.get_ground()) >= TEXT_CONTRAST, qPrintable(name));
                const QPalette before = QApplication::palette();
                const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
                QApplication::setPalette(palette);
                notice_bar bar;
                bar.show_notice(kind, notices::notice_text("Something.", "t"));
                QVERIFY(bar.styleSheet().contains(colours.get_border().name()));
                QVERIFY(bar.styleSheet().contains(colours.get_ground().name()));
            }
        }
    }

    // the reason under a button: a sentence, and the details behind a toggle
    void reason_line_shows_sentence_and_details() {
        reason_line line;
        line.show();
        line.show_reason(notices::notice_text("The saved data file cannot be written.", "SQL failed: attempt to write a readonly database"));
        QVERIFY(line.isVisible());
        QCOMPARE(line.findChild<QLabel*>("reason_sentence")->text(), QString("The saved data file cannot be written."));
        auto* toggle = line.findChild<QToolButton*>("reason_toggle");
        QVERIFY(toggle->isVisible());
        QVERIFY(!line.findChild<QTextEdit*>("reason_details")->isVisible());
        toggle->click();
        QVERIFY(line.findChild<QTextEdit*>("reason_details")->isVisible());
        line.show_reason(notices::notice_text("Pick at least one skill.", ""));
        QVERIFY(!toggle->isVisible());
        QVERIFY(!line.findChild<QTextEdit*>("reason_details")->isVisible());
        line.clear();
        QVERIFY(!line.isVisible());
    }

    // an empty list says why in the middle: an icon, a title and a line
    void empty_state_shows_title_and_line() {
        empty_state state;
        state.resize(800, 600);
        state.show();
        state.show_state(
            [](const QColor& colour, const int size, const qreal) {
                QPixmap icon(size, size);
                icon.fill(colour);
                return icon;
            },
            "No sets found", "Rarity 1\u2013" "1");
        QVERIFY(state.findChild<QLabel*>("empty_icon")->isVisible());
        QCOMPARE(state.findChild<QLabel*>("empty_title")->text(), QString("No sets found"));
        QCOMPARE(state.findChild<QLabel*>("empty_line")->text(), QString::fromUtf8("Rarity 1\u2013" "1"));
        QVERIFY(state.findChild<QLabel*>("empty_line")->isVisible());
    }

    void empty_state_without_line_hides_it() {
        empty_state state;
        state.show();
        state.show_state({}, "Nothing left out");
        QVERIFY(!state.findChild<QLabel*>("empty_line")->isVisible());
    }

    // without game data there are no icons, the state shows no empty space for one
    void empty_state_without_icon_hides_it() {
        empty_state state;
        state.show();
        state.show_state({}, "No search yet", "Pick skills, then Search.");
        QVERIFY(!state.findChild<QLabel*>("empty_icon")->isVisible());
        QVERIFY(state.findChild<QLabel*>("empty_title")->isVisible());
    }

    void empty_state_is_centred() {
        empty_state state;
        state.resize(800, 600);
        state.show();
        QVERIFY(QTest::qWaitForWindowExposed(&state));
        state.show_state({}, "No saved sets", "Use Save Set on a card.");
        QApplication::processEvents();
        const QLabel* title = state.findChild<QLabel*>("empty_title");
        const QPoint centre = title->mapTo(&state, title->rect().center());
        QVERIFY2(std::abs(centre.x() - 400) <= 10, qPrintable(QString::number(centre.x())));
        QVERIFY2(std::abs(centre.y() - 300) <= 30, qPrintable(QString::number(centre.y())));
    }

    // the window reads what the system says as UTF-8, Windows says it in the code page of the program
    void system_messages_are_utf8() {
#ifdef Q_OS_WIN
        QCOMPARE(GetACP(), UINT(CP_UTF8));
#endif
        const auto valid = [](const std::string& text) {
            QStringDecoder decoder(QStringDecoder::Utf8);
            (void) QString(decoder(QByteArrayView(text)));
            return !decoder.hasError();
        };
        for (int code = 0; code < 16000; code++) {
            const std::string text = std::system_category().message(code);
            QVERIFY2(valid(text), qPrintable(QString("%1: %2").arg(code).arg(QString::fromLocal8Bit(text))));
        }
        QTemporaryDir directory;
        const std::filesystem::path missing = to_path(directory.filePath("čšž")) / "none";
        try {
            (void) std::filesystem::file_size(missing);
            QFAIL("the file is not there");
        }
        catch (const std::filesystem::filesystem_error& failure) {
            const std::string details = notices::text_of(failure, notices::notice_subject::saved_data).get_details();
            QVERIFY2(valid(details) && details.contains("čšž"), details.c_str());
        }
    }

    // every role reaches its minimum on every ground of the palette
    void role_colours_reach_contrast() {
        for (const QPalette& palette : contrast_palettes()) {
            const std::vector<std::pair<QColor, double>> roles = {{muted_colour(palette), 4.5},    {good_colour(palette), 4.5},      {bad_colour(palette), 4.5},
                                                                  {warn_colour(palette), 4.5},     {link_colour(palette), 4.5},      {highlight_colour(palette), 3.0},
                                                                  {line_colour(palette), 3.0}};
            for (const auto& [colour, minimum] : roles) {
                for (const QColor& ground : grounds(palette)) {
                    QVERIFY2(contrast(colour, ground) >= minimum, qPrintable(colour.name() + " on " + ground.name()));
                }
            }
        }
    }

    // a window of one tone with lists of the other: no single colour shows on both
    void mixed_palettes_reach_contrast() {
        for (const bool dark : {false, true}) {
            const QPalette palette = mixed_palette(dark);
            const QColor window = palette.color(QPalette::Window);
            const QColor base = palette.color(QPalette::Base);
            const QColor card(128, 128, 128);
            const std::vector<std::pair<surface, std::vector<QColor>>> places = {
                {surface::window, {window, blended(window, card, CARD_TINT), blended(window, card, CARD_HOVER_TINT)}},
                {surface::view, {base, palette.color(QPalette::AlternateBase)}}};
            for (const auto& [on, place] : places) {
                const std::vector<std::pair<QColor, double>> roles = {
                    {muted_colour(palette, on), 4.5}, {good_colour(palette, on), 4.5},      {bad_colour(palette, on), 4.5}, {warn_colour(palette, on), 4.5},
                    {link_colour(palette, on), 4.5},  {highlight_colour(palette, on), 3.0}, {line_colour(palette, on), 3.0}};
                double weakest = 21;
                for (const auto& [colour, minimum] : roles) {
                    for (const QColor& ground : place) {
                        weakest = std::min(weakest, contrast(colour, ground) / minimum);
                    }
                }
                QVERIFY2(weakest >= 1, qPrintable(QString("dark window %1, view %2: %3 of the minimum").arg(dark).arg(on == surface::view).arg(weakest)));
            }
        }
    }

    // the boxes of a list are drawn for the list, those of the window for the window
    void contrast_style_fits_the_surface() {
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        contrast_style style(QStyleFactory::create("Fusion"));
        for (const bool dark : {false, true}) {
            const QPalette palette = mixed_palette(dark);
            QApplication::setPalette(palette);
            for (const auto& [element, ground] : {std::pair{QStyle::PE_IndicatorCheckBox, palette.color(QPalette::Window)},
                                                  std::pair{QStyle::PE_IndicatorItemViewItemCheck, palette.color(QPalette::Base)}}) {
                QImage image(20, 20, QImage::Format_ARGB32);
                image.fill(ground);
                QPainter painter(&image);
                QStyleOptionViewItem item;
                QStyleOptionButton button;
                QStyleOption& option = element == QStyle::PE_IndicatorCheckBox ? static_cast<QStyleOption&>(button) : item;
                option.rect = QRect(3, 3, 14, 14);
                option.palette = palette;
                option.state = QStyle::State_Enabled | QStyle::State_Off;
                style.drawPrimitive(element, &option, &painter);
                painter.end();
                // all four sides are the grey of the surface itself: Fusion shades its edge by the colour scheme of the desktop
                const QColor edge = muted_colour(palette, element == QStyle::PE_IndicatorCheckBox ? surface::window : surface::view);
                for (const QPoint& side : {QPoint(3, 10), QPoint(16, 10), QPoint(10, 3), QPoint(10, 16)}) {
                    QCOMPARE(image.pixelColor(side).name(), edge.name());
                }
                QVERIFY(contrast(edge, ground) >= GRAPHIC_CONTRAST);
                QCOMPARE(image.pixelColor(2, 10), ground);
                QCOMPARE(image.pixelColor(17, 10), ground);
            }
        }
    }

    // the window with a card at rest and under the mouse, and the lists
    void grounds_follow_the_surface() {
        const QPalette palette = picture_palette(false);
        QCOMPARE(grounds(palette), std::vector<QColor>({QColor(239, 239, 239), QColor(251, 251, 251), QColor(231, 231, 231), QColor(225, 225, 225)}));
        QCOMPARE(grounds(palette, surface::view), std::vector<QColor>({QColor(255, 255, 255), palette.color(QPalette::AlternateBase)}));
    }

    // the pane of a tab, as Fusion fills it in the window pictures, is a ground too
    void grounds_include_the_tab_pane() {
        QVERIFY(std::ranges::contains(grounds(picture_palette(false)), QColor(251, 251, 251).rgb(), &QColor::rgb));
        QVERIFY(std::ranges::contains(grounds(picture_palette(true)), QColor(56, 56, 59).rgb(), &QColor::rgb));
    }

    // a ground that blending rounds by a step still leaves every role at its minimum
    void role_colours_survive_a_rounded_ground() {
        for (const QPalette& palette : contrast_palettes()) {
            const std::vector<std::pair<QColor, double>> roles = {{muted_colour(palette), 4.5}, {good_colour(palette), 4.5}, {bad_colour(palette), 4.5},
                                                                  {warn_colour(palette), 4.5},  {link_colour(palette), 4.5}, {highlight_colour(palette), 3.0},
                                                                  {line_colour(palette), 3.0}};
            for (const auto& [colour, minimum] : roles) {
                for (const QColor& ground : grounds(palette)) {
                    for (const int step : {-1, 1}) {
                        for (int channel = 0; channel < 3; channel++) {
                            std::array<int, 3> rgb = {ground.red(), ground.green(), ground.blue()};
                            rgb.at(channel) = std::clamp(rgb.at(channel) + step, 0, 255);
                            const QColor rounded(rgb.at(0), rgb.at(1), rgb.at(2));
                            QVERIFY2(contrast(colour, rounded) >= minimum, qPrintable(colour.name() + " on " + rounded.name()));
                        }
                    }
                }
            }
        }
    }

    // a role colour is cheap, a style draws one for every check box it paints (1000 took 1.7 s before)
    void role_colours_are_cheap() {
        const QPalette palette = picture_palette(false);
        const double before = processor_ms();
        for (int index = 0; index < 1000; index++) {
            (void) line_colour(palette);
        }
        const double took = processor_ms() - before;
        QVERIFY2(took < 500, qPrintable(QString::number(took) + " ms"));
    }

    // a colour keeps its hue, only the lightness moves
    void readable_keeps_the_hue() {
        for (const QPalette& palette : contrast_palettes()) {
            for (const auto& [colour, hue] : {std::pair{good_colour(palette), QColor(46, 160, 90)}, std::pair{bad_colour(palette), QColor(217, 83, 79)},
                                              std::pair{warn_colour(palette), QColor(214, 137, 16)}}) {
                QVERIFY2(colour.hslSaturation() == 0 || std::abs(colour.hslHue() - hue.hslHue()) <= 3, qPrintable(colour.name()));
            }
        }
    }

    // a colour that already reaches the minimum stays as it is
    void readable_leaves_a_readable_colour() {
        const QColor white(255, 255, 255);
        QCOMPARE(readable(QColor(20, 20, 20), std::span(&white, 1), 4.5), QColor(20, 20, 20));
    }

    // on windows of every grey the colour reaches the minimum where any lightness of its hue does
    void readable_sweeps_window_greys() {
        for (int grey = 0; grey <= 255; grey += 5) {
            const std::vector<QColor> ground{QColor(grey, grey, grey)};
            for (const QColor& hue : {QColor(46, 160, 90), QColor(217, 83, 79), QColor(214, 137, 16), QColor(132, 132, 138)}) {
                double best = 0;
                for (int lightness = 0; lightness <= 255; lightness++) {
                    best = std::max(best, contrast(QColor::fromHsl(hue.hslHue(), hue.hslSaturation(), lightness), ground.front()));
                }
                const double reached = contrast(readable(hue, ground, 4.5), ground.front());
                QVERIFY2(reached >= std::min(4.5, best) - 0.01, qPrintable(QString("%1 on grey %2").arg(hue.name()).arg(grey)));
            }
        }
    }

    // the card style carries the role colours of the palette and none of the fixed ones
    void card_style_takes_role_colours() {
        for (const QPalette& palette : contrast_palettes()) {
            const QPalette before = QApplication::palette();
            const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
            QApplication::setPalette(palette);
            const QString style = set_card::style_sheet();
            // the desktop gives the roles that the palette leaves open
            const QPalette shown = QApplication::palette();
            for (const QColor& colour : {muted_colour(shown), good_colour(shown), bad_colour(shown), warn_colour(shown), link_colour(shown)}) {
                QVERIFY2(style.contains(colour.name()), qPrintable(colour.name()));
            }
            for (const char* fixed : {"rgb(46, 160, 90)", "rgb(217, 83, 79)", "rgb(214, 137, 16)", "rgba(132, 132, 138, 0.7)"}) {
                QVERIFY2(!style.contains(fixed), fixed);
            }
        }
    }

    // the card style lays the same grey over the window as the grounds count with
    void card_style_uses_the_card_tints() {
        const QString style = set_card::style_sheet();
        QVERIFY(style.contains(QString("QFrame#set_card { border: 1px solid rgba(128, 128, 128, 0.45); border-radius: 10px; background: rgba(128, 128, 128, %1); }").arg(CARD_TINT)));
        QVERIFY(style.contains(QString("background: rgba(128, 128, 128, %1); }").arg(CARD_HOVER_TINT)));
    }

    // grey text outside the card is the muted colour of the palette
    void grey_text_is_muted() {
        for (const QPalette& palette : contrast_palettes()) {
            const QPalette before = QApplication::palette();
            const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
            QApplication::setPalette(palette);
            const QColor muted = muted_colour(palette);
            extra_skills_page extra;
            owned_page owned;
            QCOMPARE(child<QLabel>(extra, "extra_state")->palette().color(QPalette::WindowText), muted);
            QCOMPARE(child<QLabel>(owned, "read_at")->palette().color(QPalette::WindowText), muted);
        }
    }

    // an invalid group takes the bad colour of the palette
    void invalid_group_takes_the_bad_colour() {
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        const QPalette palette = low_contrast_dark_palette();
        QApplication::setPalette(palette);
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        const user_data::condition_group tree("", std::nullopt, true, {{"Focus"}}, {{"", 2, true, {{"Guts"}, {"No Such Skill"}}, {}}});
        (void) form.set_conditions(user_data::search_conditions(tree, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        QVERIFY(diagram_node(form, "0")->property("invalid").toBool());
        QVERIFY2(diagram_node(form, "0")->styleSheet().contains(bad_colour(palette).name()), qPrintable(diagram_node(form, "0")->styleSheet()));
    }

    // an indicator of the style drawn on a ground, two pixels from the edge
    static QImage indicator(const QStyle& style, const QStyle::PrimitiveElement element, const QPalette& palette, const QStyle::State state, const QColor& ground,
                            int size = 0) {
        size = size > 0 ? size : std::max(style.pixelMetric(QStyle::PM_IndicatorWidth), style.pixelMetric(QStyle::PM_ExclusiveIndicatorWidth));
        QImage image(size + 4, size + 4, QImage::Format_RGB32);
        image.fill(ground);
        QStyleOptionButton option;
        option.rect = QRect(2, 2, size, size);
        option.palette = palette;
        option.state = state;
        QPainter painter(&image);
        style.drawPrimitive(element, &option, &painter);
        return image;
    }

    // the highest contrast of any pixel against the ground
    static double strongest(const QImage& image, const QColor& ground) {
        double out = 0;
        for (int y = 0; y < image.height(); y++) {
            for (int x = 0; x < image.width(); x++) {
                out = std::max(out, contrast(image.pixelColor(x, y), ground));
            }
        }
        return out;
    }

    // over Fusion every enabled check box and radio button has an edge that stands out
    void contrast_style_outlines_indicators() {
        contrast_style style(QStyleFactory::create("Fusion"));
        const std::unique_ptr<QStyle> fusion(QStyleFactory::create("Fusion"));
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        for (const QPalette& palette : contrast_palettes()) {
            QApplication::setPalette(palette);
            for (const auto element : {QStyle::PE_IndicatorCheckBox, QStyle::PE_IndicatorRadioButton, QStyle::PE_IndicatorItemViewItemCheck}) {
                for (const auto state : {QStyle::State_Off, QStyle::State_On}) {
                    for (const QColor& ground : {palette.color(QPalette::Window), palette.color(QPalette::Base)}) {
                        const double reached = strongest(indicator(style, element, palette, QStyle::State_Enabled | state, ground), ground);
                        QVERIFY2(reached >= 3.0, qPrintable(QString("element %1 on %2: %3").arg(element).arg(ground.name()).arg(reached)));
                    }
                }
            }
            // a disabled one is left as Fusion draws it
            QCOMPARE(indicator(style, QStyle::PE_IndicatorCheckBox, palette, QStyle::State_Off, palette.color(QPalette::Window)),
                     indicator(*fusion, QStyle::PE_IndicatorCheckBox, palette, QStyle::State_Off, palette.color(QPalette::Window)));
        }
    }

    // the strongest pixel on the outer row and column of the indicator, where its edge is
    static double edge_strongest(const QImage& image, const QColor& ground) {
        const int last = image.width() - 3;
        double out = 0;
        for (int along = 2; along <= last; along++) {
            for (const QPoint& point : {QPoint(along, 2), QPoint(along, last), QPoint(2, along), QPoint(last, along)}) {
                out = std::max(out, contrast(image.pixelColor(point), ground));
            }
        }
        return out;
    }

    // a checked box and radio button get the edge too, not only the mark
    void contrast_style_outlines_checked_indicators() {
        contrast_style style(QStyleFactory::create("Fusion"));
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        for (const QPalette& palette : contrast_palettes()) {
            QApplication::setPalette(palette);
            for (const auto element : {QStyle::PE_IndicatorCheckBox, QStyle::PE_IndicatorRadioButton}) {
                const QColor ground = palette.color(QPalette::Window);
                const double reached = edge_strongest(indicator(style, element, palette, QStyle::State_Enabled | QStyle::State_On, ground), ground);
                QVERIFY2(reached >= 3.0, qPrintable(QString("element %1: %2").arg(element).arg(reached)));
            }
        }
    }

    // at any size the edge stays on the pixels Fusion draws, so it is not doubled beside Fusion's own
    void contrast_style_keeps_fusions_shape() {
        contrast_style style(QStyleFactory::create("Fusion"));
        const std::unique_ptr<QStyle> fusion(QStyleFactory::create("Fusion"));
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        const QPalette palette = picture_palette(false);
        QApplication::setPalette(palette);
        const QColor ground = palette.color(QPalette::Window);
        for (const int size : {14, 15, 17}) {
            for (const auto element : {QStyle::PE_IndicatorCheckBox, QStyle::PE_IndicatorRadioButton}) {
                const QImage plain = indicator(*fusion, element, palette, QStyle::State_Enabled | QStyle::State_Off, ground, size);
                const QImage drawn = indicator(style, element, palette, QStyle::State_Enabled | QStyle::State_Off, ground, size);
                for (int y = 0; y < plain.height(); y++) {
                    for (int x = 0; x < plain.width(); x++) {
                        // a faint pixel of smoothing may show beside the shape, an edge may not
                        QVERIFY2(plain.pixel(x, y) != ground.rgb() || contrast(drawn.pixelColor(x, y), ground) < 1.5, qPrintable(QString("element %1 size %2 at %3,%4").arg(element).arg(size).arg(x).arg(y)));
                    }
                }
            }
        }
    }

    // Fusion alone opens every entry at once, as high as the screen
    void long_combo_box_stays_low() {
        contrast_style style(QStyleFactory::create("Fusion"));
        QWidget window;
        window.resize(300, 100);
        auto* box = new QComboBox(&window);
        box->setStyle(&style);
        for (int index = 0; index < 60; index++) {
            box->addItem(QString("Entry %1").arg(index));
        }
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        box->setCurrentIndex(45);
        box->showPopup();
        const QAbstractItemView* list = box->view();
        QTRY_VERIFY(list->isVisible());
        const int row = list->sizeHintForRow(0);
        QVERIFY2(list->window()->height() <= (box->maxVisibleItems() + 1) * row, qPrintable(QString("%1 high, a row %2").arg(list->window()->height()).arg(row)));
        QVERIFY(list->window()->height() >= (box->maxVisibleItems() - 1) * row);
        // the chosen one can be seen, the rest is a scroll away
        QVERIFY(list->viewport()->rect().intersects(list->visualRect(box->model()->index(45, 0))));
        QVERIFY(list->verticalScrollBar()->isVisible());
        box->hidePopup();
    }

    // over another style it draws nothing of its own
    void contrast_style_leaves_other_styles() {
        contrast_style style(QStyleFactory::create("Windows"));
        const std::unique_ptr<QStyle> windows(QStyleFactory::create("Windows"));
        const QPalette before = QApplication::palette();
        const auto restore = qScopeGuard([&before] { QApplication::setPalette(before); });
        const QPalette palette = low_contrast_dark_palette();
        QApplication::setPalette(palette);
        QCOMPARE(indicator(style, QStyle::PE_IndicatorCheckBox, palette, QStyle::State_Enabled | QStyle::State_Off, palette.color(QPalette::Window)),
                 indicator(*windows, QStyle::PE_IndicatorCheckBox, palette, QStyle::State_Enabled | QStyle::State_Off, palette.color(QPalette::Window)));
    }

    void extra_row_is_added_with_the_keyboard() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        form.set_conditions(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(), 1000, 100));
        extra_skills_page page;
        QObject::connect(&page, &extra_skills_page::combination_chosen, &form, &search_form::add_skills);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.show_running({"Guts"});
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}, {{"Attack Up (Small)"}, 240, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        list->setFocus();
        list->setCurrentItem(list->topLevelItem(0));
        QTest::keyClick(list, Qt::Key_Return);
        QVERIFY(form.conditions().wanted_thresholds() == std::vector<std::string>({"Guts", "Focus"}));
    }

    void extra_page_keeps_its_rows() {
        extra_skills_page page;
        auto* list = child<QTreeWidget>(page, "extra_list");
        const auto* state = child<QLabel>(page, "extra_state");
        QVERIFY(!page.found_count().has_value());
        page.show_running({"Guts"});
        QCOMPARE(page.found_count(), std::optional<std::size_t>(0));
        page.show_found({{{"Focus"}, 250, {}}, {{"Attack Up (Small)"}, 240, {}}});
        // stopped: the rows found so far stay
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}, {{"Attack Up (Small)"}, 240, {}}}, {}, true, false), 0.5);
        QCOMPARE(list->topLevelItemCount(), 2);
        QCOMPARE(page.found_count(), std::optional<std::size_t>(2));
        QCOMPARE(state->text(), QString("Stopped"));
        page.show_running({"Guts"});
        QCOMPARE(list->topLevelItemCount(), 0);
        page.show_found({{{"Focus"}, 250, {}}});
        // a failed round shows what it found after the last update too
        page.show_failed({{{"Focus"}, 250, {}}, {{"Guts"}, 230, {}}});
        QCOMPARE(list->topLevelItemCount(), 2);
        QCOMPARE(page.found_count(), std::optional<std::size_t>(2));
        QCOMPARE(state->text(), QString("Failed"));
    }

    void extra_page_clears_to_its_first_look() {
        extra_skills_page page;
        page.show_running({"Guts"});
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}}, {}, true, true), 0.5);
        page.clear();
        QVERIFY(!page.found_count().has_value());
        QCOMPARE(child<QTreeWidget>(page, "extra_list")->topLevelItemCount(), 0);
        QVERIFY(child<QLabel>(page, "extra_for")->text().isEmpty());
        QVERIFY(child<QLabel>(page, "extra_state")->text().isEmpty());
    }

    void extra_rows_show_combinations() {
        extra_skills_page page;
        page.show_running({"Attack Up (Large)"});
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}, {{"Guts", "Focus"}, 240, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QCOMPARE(list->topLevelItemCount(), 2);
        QCOMPARE(list->headerItem()->text(0), QString("Skills"));
        QCOMPARE(list->headerItem()->text(1), QString("Defence"));
        QCOMPARE(list->headerItem()->text(2), QString("Branches"));
        QCOMPARE(list->columnCount(), 6);
        QCOMPARE(list->topLevelItem(0)->text(0), QString("Focus"));
        QCOMPARE(list->topLevelItem(0)->text(1), QString("250"));
        QCOMPARE(list->topLevelItem(1)->text(0), QString("Focus, Guts"));
        QCOMPARE(list->topLevelItem(1)->data(0, Qt::UserRole).toStringList(), QStringList({"Focus", "Guts"}));
        list->sortByColumn(1, Qt::AscendingOrder);
        QCOMPARE(list->topLevelItem(0)->text(0), QString("Focus, Guts"));
        list->sortByColumn(1, Qt::DescendingOrder);
        QVERIFY(next_button(list, 0) != nullptr);
        QCOMPARE(next_button(list, 0)->objectName(), QString("extra_next"));
        QCOMPARE(next_button(list, 0)->toolTip(), QString("Look for one more skill in this row"));
        QCOMPARE(child<QPushButton>(page, "extra_next_all")->toolTip(), QString("Look for one more skill in every row"));
    }

    void extra_rows_show_branches() {
        extra_skills_page page;
        page.show_running("Attack Up (Medium), Sharpening");
        QCOMPARE(child<QLabel>(page, "extra_for")->text(), QString("For: Attack Up (Medium), Sharpening"));
        page.set_branch_names({"", "B", "C"});
        page.show_finished(user_data::extra_result({{{"Focus"}, 510, {510, std::nullopt, 505}}, {{"Guts"}, 500, {500, 490, 480}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QVERIFY(!list->isColumnHidden(2));
        QCOMPARE(extra_row(list, "Focus")->text(2), QString("2 of 3"));
        QCOMPARE(extra_row(list, "Guts")->text(2), QString("3 of 3"));
        // the rows that miss a branch stand out, the full count is muted
        struct open_delegate : extra_row_delegate {
            using extra_row_delegate::initStyleOption;
        };
        const auto text_colour = [list](const QString& skills, const int column) {
            QStyleOptionViewItem option;
            option.palette = list->palette();
            open_delegate().initStyleOption(&option, list->model()->index(list->indexOfTopLevelItem(extra_row(list, skills)), column));
            return option.palette.color(QPalette::Text);
        };
        QCOMPARE(text_colour("Focus", 2), list->palette().color(QPalette::Text));
        QCOMPARE(text_colour("Guts", 2), muted_colour(list->palette(), surface::view));
        QCOMPARE(text_colour("Guts", 1), list->palette().color(QPalette::Text));
        list->sortByColumn(2, Qt::DescendingOrder);
        QCOMPARE(list->topLevelItem(0)->text(0), QString("Guts"));
        list->sortByColumn(2, Qt::AscendingOrder);
        QCOMPARE(list->topLevelItem(0)->text(0), QString("Focus"));
    }

    // the best set first, equal ones by name in both directions
    void extra_rows_are_sorted_by_defence() {
        extra_skills_page page;
        page.show_running("Guts");
        page.show_finished(user_data::extra_result({{{"Focus"}, 90, {}}, {{"Earplug"}, 250, {}}, {{"Bomber"}, 100, {}}, {{"Alchemy"}, 100, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QCOMPARE(extra_rows(list), QStringList({"Earplug", "Alchemy", "Bomber", "Focus"}));
        list->sortByColumn(1, Qt::AscendingOrder);
        QCOMPARE(extra_rows(list), QStringList({"Focus", "Alchemy", "Bomber", "Earplug"}));
    }

    // what the extra skill costs beside the best set without it, also in the rows of a later round
    void extra_rows_tell_the_lost_defence() {
        extra_skills_page page;
        auto* list = child<QTreeWidget>(page, "extra_list");
        page.show_running("Guts");
        page.show_found({{{"Focus"}, 490, {}}});
        QCOMPARE(list->topLevelItem(0)->text(1), QString("490"));
        page.set_base_defence(515);
        QCOMPARE(list->topLevelItem(0)->text(1), QString::fromUtf8("490 (−25)"));
        page.show_finished(user_data::extra_result({{{"Focus"}, 490, {}}, {{"Bomber"}, 515, {}}}, {}, true, true, {}, 515), 0.5);
        QCOMPARE(extra_row(list, "Bomber")->text(1), QString("515 (=)"));
        // a skill such as Defense +20 raises the defence
        page.begin_round();
        page.show_finished(user_data::extra_result({{{"Defense +20"}, 525, {}}}, {}, true, true), 0.5);
        QCOMPARE(extra_row(list, "Defense +20")->text(1), QString("525 (+10)"));
        page.begin_round();
        page.show_finished(user_data::extra_result({{{"Focus", "Bomber"}, 480, {}}}, {}, true, true), 0.5);
        QCOMPARE(extra_row(list, "Bomber, Focus")->text(1), QString::fromUtf8("480 (−35)"));
        page.show_running("Guts");
        page.show_found({{{"Focus"}, 490, {}}});
        QCOMPARE(list->topLevelItem(0)->text(1), QString("490"));
    }

    // the count of skills is a column to sort by as soon as the rows differ in it, one skill in every row tells nothing
    void extra_rows_sort_by_the_count_of_skills() {
        extra_skills_page page;
        auto* list = child<QTreeWidget>(page, "extra_list");
        page.show_running("Guts");
        page.show_finished(user_data::extra_result({{{"Focus"}, 300, {}}, {{"Bomber"}, 250, {}}}, {}, true, true), 0.5);
        QCOMPARE(list->headerItem()->text(5), QString("+"));
        QCOMPARE(list->header()->visualIndex(5), 1);
        QVERIFY(list->isColumnHidden(5));
        page.begin_round();
        page.show_finished(user_data::extra_result({{{"Focus", "Guts"}, 290, {}}, {{"Bomber", "Focus"}, 280, {}}}, {}, true, true), 0.5);
        QVERIFY(!list->isColumnHidden(5));
        QCOMPARE(extra_row(list, "Focus, Guts")->text(5), QString("2"));
        const auto order = [list] {
            QStringList out;
            for (int row = 0; row < list->topLevelItemCount(); row++) {
                out << list->topLevelItem(row)->text(0);
            }
            return out;
        };
        // rows of one count from the best defence down, both ways
        list->sortByColumn(5, Qt::DescendingOrder);
        QCOMPARE(order(), QStringList({"Focus, Guts", "Bomber, Focus", "Focus", "Bomber"}));
        list->sortByColumn(5, Qt::AscendingOrder);
        QCOMPARE(order(), QStringList({"Focus", "Bomber", "Focus, Guts", "Bomber, Focus"}));
        // the first click has the most on top, only the skills go by the alphabet
        for (int section = 0; section < list->columnCount(); section++) {
            const QVariant first = list->model()->headerData(section, Qt::Horizontal, Qt::InitialSortOrderRole);
            QCOMPARE(first.isValid() ? first.value<Qt::SortOrder>() : Qt::AscendingOrder, section == 0 ? Qt::AscendingOrder : Qt::DescendingOrder);
        }
        // a new list starts without the column, and is not sorted by what it does not show
        page.show_running("Guts");
        QVERIFY(list->isColumnHidden(5));
        QCOMPARE(list->sortColumn(), 1);
        QCOMPARE(list->header()->sortIndicatorOrder(), Qt::DescendingOrder);
    }

    // +1 for all rows finds thousands of pairs: the window must stay free for a click on Stop, so only the rows near the view have buttons
    void thousands_of_extra_rows_come_fast() {
        extra_skills_page page;
        page.resize(900, 600);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.show_running("Guts");
        std::vector<user_data::extra_combination> found;
        double worst = 0;
        for (int part = 0; part < 20; part++) {
            for (int row = 0; row < 250; row++) {
                const int number = part * 250 + row;
                found.push_back({{"Skill " + std::to_string(number % 143), "Other " + std::to_string(number)}, 400 + number % 100, {}});
            }
            const double before = thread_ms();
            page.show_found(found);
            QCoreApplication::processEvents();
            worst = std::max(worst, thread_ms() - before);
        }
        auto* list = child<QTreeWidget>(page, "extra_list");
        QCOMPARE(list->topLevelItemCount(), 5000);
        QVERIFY2(worst < 500, qPrintable(QString("%1 ms").arg(worst)));
        const auto buttons_in_view = [list] {
            for (QTreeWidgetItem* item = list->itemAt(0, 0); item != nullptr && list->visualItemRect(item).top() < list->viewport()->height(); item = list->itemBelow(item)) {
                const QWidget* add = list->itemWidget(item, 4);
                if (list->itemWidget(item, 3) == nullptr || add == nullptr || std::abs(add->y() - list->visualItemRect(item).y()) > 2) {
                    return false;
                }
            }
            return true;
        };
        const int height = list->visualItemRect(list->topLevelItem(0)).height();
        // a row without buttons is as high as one with them, or the list would jump while it scrolls
        QCOMPARE(list->verticalScrollBar()->maximum(), 5000 * height - list->viewport()->height());
        for (const int place : {0, 5000, list->verticalScrollBar()->maximum(), 40, 0}) {
            list->verticalScrollBar()->setValue(place);
            QTRY_VERIFY(buttons_in_view());
            QCOMPARE(list->visualItemRect(list->itemAt(0, 0)).height(), height);
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QVERIFY(list->findChildren<QPushButton*>().size() < 150);
        }
        // nothing of the scrolling is left to do
        QCoreApplication::processEvents();
        list->sortByColumn(0, Qt::AscendingOrder);
        QTRY_VERIFY(buttons_in_view());
        page.resize(900, 1000);
        QTRY_VERIFY(buttons_in_view());
    }

    // Dragon Res +10 adds more than Dragon Res +5, beside the same skill too
    void extra_rows_count_the_levels() {
        extra_skills_page page;
        auto* list = child<QTreeWidget>(page, "extra_list");
        QCOMPARE(list->headerItem()->toolTip(5), QString("Number of skill levels"));
        page.show_running("Guts");
        page.set_levels({{"Dragon Res +5", 1}, {"Dragon Res +10", 2}, {"Stealth", 1}});
        page.show_finished(user_data::extra_result({{{"Stealth"}, 300, {}}, {{"Dragon Res +5"}, 290, {}}}, {}, true, true), 0.5);
        QVERIFY(list->isColumnHidden(5));
        page.begin_round();
        page.show_finished(user_data::extra_result({{{"Dragon Res +10"}, 260, {}}, {{"Dragon Res +5", "Stealth"}, 252, {}}, {{"Dragon Res +10", "Stealth"}, 200, {}}}, {}, true, true), 0.5);
        QVERIFY(!list->isColumnHidden(5));
        QCOMPARE(extra_row(list, "Dragon Res +10")->text(5), QString("2"));
        QCOMPARE(extra_row(list, "Dragon Res +5, Stealth")->text(5), QString("2"));
        QCOMPARE(extra_row(list, "Dragon Res +10, Stealth")->text(5), QString("3"));
        list->sortByColumn(5, Qt::DescendingOrder);
        QCOMPARE(list->topLevelItem(0)->text(0), QString("Dragon Res +10, Stealth"));
        // another search has other levels
        page.show_running("Dragon Res +5");
        page.show_finished(user_data::extra_result({{{"Dragon Res +10"}, 260, {}}}, {}, true, true), 0.5);
        QCOMPARE(list->topLevelItem(0)->text(5), QString("1"));
    }

    // a button that is disabled or taken away in focus would hand the focus on to another row, and the list would scroll there
    void extra_buttons_leave_the_focus_on_their_row() {
        extra_skills_page page;
        page.resize(900, 400);
        page.show();
        page.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&page));
        page.show_running("Guts");
        std::vector<user_data::extra_combination> found;
        std::vector<data_structures::skill_threshold> candidates;
        for (int number = 0; number < 100; number++) {
            const std::string name = "Skill " + std::to_string(number);
            found.push_back({{name}, 400 - number, {}});
            candidates.push_back({number, number, name, 10});
        }
        user_data::combination_book book(candidates);
        for (const user_data::extra_combination& row : found) {
            book.record(row.get_skills(), true);
        }
        book.finish_first_round();
        page.show_finished(user_data::extra_result(found, {}, true, true), 0.5);
        page.update_round_buttons(&book, true);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QScrollBar* scroll = list->verticalScrollBar();
        scroll->setValue(scroll->maximum() / 2);
        QCoreApplication::processEvents();
        QTreeWidgetItem* row = list->itemBelow(list->itemBelow(list->itemAt(0, 0)));
        const int place = scroll->value();
        for (const int column : {3, 4}) {
            QTest::mouseClick(list->itemWidget(row, column), Qt::LeftButton);
            // the search begins and ends
            page.set_adding_enabled(false);
            page.update_round_buttons(&book, false);
            QCoreApplication::processEvents();
            QCOMPARE(list->currentItem(), row);
            QVERIFY(list->hasFocus());
            QCOMPARE(scroll->value(), place);
            page.set_adding_enabled(true);
            page.update_round_buttons(&book, true);
        }
        // the row scrolls away with its button in focus
        list->itemWidget(row, 4)->setFocus();
        scroll->setValue(0);
        QTRY_VERIFY(list->itemWidget(row, 4) == nullptr);
        QCOMPARE(scroll->value(), 0);
        QCOMPARE(list->currentItem(), row);
        QVERIFY(list->hasFocus());
    }

    // while a search runs the list still scrolls and opens, only adding waits
    void extra_adding_waits() {
        extra_skills_page page;
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.show_running("Guts");
        page.set_adding_enabled(false);
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QSignalSpy chosen(&page, &extra_skills_page::combination_chosen);
        QVERIFY(list->isEnabled());
        QVERIFY(!list->findChild<QPushButton*>("extra_add")->isEnabled());
        list->setFocus();
        list->setCurrentItem(list->topLevelItem(0));
        QTest::keyClick(list, Qt::Key_Return);
        QCOMPARE(chosen.count(), 0);
        page.set_adding_enabled(true);
        QVERIFY(list->findChild<QPushButton*>("extra_add")->isEnabled());
        QTest::keyClick(list, Qt::Key_Return);
        QCOMPARE(chosen.count(), 1);
    }

    void extra_without_branches_hides_the_column() {
        extra_skills_page page;
        auto* list = child<QTreeWidget>(page, "extra_list");
        page.show_running("Guts");
        page.set_branch_names({"A", "B"});
        QVERIFY(!list->isColumnHidden(2));
        page.show_running("Guts");
        QVERIFY(list->isColumnHidden(2));
        page.set_branch_names({});
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}}, {}, true, true), 0.5);
        QVERIFY(list->isColumnHidden(2));
        QCOMPARE(list->topLevelItem(0)->childCount(), 0);
        page.show_running("Guts");
        page.set_branch_names({"Sharpness +1"});
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {250}}}, {}, true, true), 0.5);
        QVERIFY(list->isColumnHidden(2));
        QCOMPARE(list->topLevelItem(0)->childCount(), 0);
    }

    void extra_row_activate_adds() {
        extra_skills_page page;
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.show_running("Guts");
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QSignalSpy chosen(&page, &extra_skills_page::combination_chosen);
        list->setFocus();
        list->setCurrentItem(list->topLevelItem(0));
        QTest::keyClick(list, Qt::Key_Return);
        QCOMPARE(chosen.count(), 1);
    }

    void extra_add_button_adds() {
        extra_skills_page page;
        page.show_running("Guts");
        page.show_finished(user_data::extra_result({{{"Focus", "Guts"}, 250, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        QSignalSpy chosen(&page, &extra_skills_page::combination_chosen);
        auto* add = list->findChild<QPushButton*>("extra_add");
        QVERIFY(add != nullptr);
        QCOMPARE(add->text(), QString("Add"));
        add->click();
        QCOMPARE(chosen.count(), 1);
        QCOMPARE(chosen.at(0).at(0).value<std::vector<std::string>>(), std::vector<std::string>({"Focus", "Guts"}));
    }

    void background_run_reports_the_result() {
        QObject owner;
        background_run<user_data::live_results, search_logic::search_result> run;
        std::shared_ptr<const search_logic::search_result> got;
        bool done = false;
        run.start(&owner, std::make_unique<user_data::live_results>(10), [](user_data::live_results&) { return search_logic::search_result({}, 7, true); },
                  [&](std::shared_ptr<const search_logic::search_result> result) {
                      got = std::move(result);
                      done = true;
                  });
        QTRY_VERIFY(done);
        QVERIFY(got != nullptr);
        QCOMPARE(got->get_search_space_size(), std::uint64_t(7));
        QVERIFY(run.error().get_sentence().empty());
    }

    void background_run_survives_a_foreign_throw() {
        QObject owner;
        background_run<user_data::live_results, search_logic::search_result> run;
        std::shared_ptr<const search_logic::search_result> got = std::make_shared<const search_logic::search_result>(std::vector<data_structures::armor_set>{}, 1);
        bool done = false;
        run.start(&owner, std::make_unique<user_data::live_results>(10), [](user_data::live_results&) -> search_logic::search_result { throw 42; },
                  [&](std::shared_ptr<const search_logic::search_result> result) {
                      got = std::move(result);
                      done = true;
                  });
        QTRY_VERIFY(done);
        QVERIFY(got == nullptr);
        QCOMPARE(run.error().get_sentence(), std::string("The search failed."));
        // the worker may still return after it sent the result
        QTRY_VERIFY(!run.is_running());
    }

    // +1 waits for the first round, and a row whose combinations are all known has none
    void extra_round_buttons_follow_the_book() {
        extra_skills_page page;
        page.show_running({"Attack Up (Large)"});
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}, {{"Guts"}, 240, {}}, {{"Sharpness +1"}, 230, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        auto* all = child<QPushButton>(page, "extra_next_all");
        const QString none = "No new combinations";
        const QString again = "Look for one more skill in this row";
        const auto enabled = [&] {
            return QList<bool>({next_button(list, 0)->isEnabled(), next_button(list, 1)->isEnabled(), next_button(list, 2)->isEnabled(), all->isEnabled()});
        };
        user_data::combination_book book({{3, 30, "Focus", 10}, {4, 40, "Guts", 10}, {5, 50, "Sharpness +1", 10}});
        book.record({"Focus"}, true);
        book.record({"Guts"}, true);
        book.record({"Sharpness +1"}, true);
        page.update_round_buttons(&book, true);
        QCOMPARE(enabled(), QList<bool>({false, false, false, false}));
        book.finish_first_round();
        page.update_round_buttons(&book, true);
        QCOMPARE(enabled(), QList<bool>({true, true, true, true}));
        page.update_round_buttons(&book, false);
        QCOMPARE(enabled(), QList<bool>({false, false, false, false}));
        QCOMPARE(next_button(list, 0)->toolTip(), again);
        // +1 of Focus
        book.record({"Focus", "Guts"}, true);
        book.record({"Focus", "Sharpness +1"}, false);
        page.update_round_buttons(&book, true);
        QCOMPARE(enabled(), QList<bool>({false, true, true, true}));
        QCOMPARE(next_button(list, 0)->toolTip(), none);
        QCOMPARE(next_button(list, 1)->toolTip(), again);
        book.record({"Guts", "Sharpness +1"}, false);
        page.update_round_buttons(&book, true);
        QCOMPARE(enabled(), QList<bool>({false, false, false, false}));
        QCOMPARE(all->toolTip(), none);
        // the rows of a new list start again
        page.show_running({"Attack Up (Large)"});
        page.show_finished(user_data::extra_result({{{"Focus"}, 250, {}}, {{"Guts"}, 240, {}}, {{"Sharpness +1"}, 230, {}}}, {}, true, true), 0.5);
        user_data::combination_book other({{3, 30, "Focus", 10}, {4, 40, "Guts", 10}});
        other.record({"Focus"}, true);
        other.record({"Guts"}, true);
        other.finish_first_round();
        page.update_round_buttons(&other, true);
        QCOMPARE(next_button(list, 0)->isEnabled(), true);
        QCOMPARE(all->isEnabled(), true);
        QCOMPARE(all->toolTip(), QString("Look for one more skill in every row"));
    }

    void extra_add_adds_the_whole_combination() {
        exclusion_list exclusions;
        search_form form(&exclusions);
        form.set_choices(made_up_choices());
        extra_skills_page page;
        QObject::connect(&page, &extra_skills_page::combination_chosen, &form, &search_form::add_skills);
        page.resize(600, 400);
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        page.show_running({"Abnormal Sts Atk Up"});
        page.show_finished(user_data::extra_result({{{"Focus", "Guts"}, 240, {}}}, {}, true, true), 0.5);
        auto* list = child<QTreeWidget>(page, "extra_list");
        qobject_cast<QPushButton*>(list->itemWidget(list->topLevelItem(0), 4))->click();
        QCOMPARE(form.conditions().wanted_thresholds(), std::vector<std::string>({"Focus", "Guts"}));
    }

    void first_run_shows_welcome() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const main_window window(app_files::in(directory.filePath("data")), settings);
        QCOMPARE(window.current_page(), QString("welcome"));
    }

    void unreadable_game_data_shows_short_error() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        write_text(to_qstring(files.get_game_data()), "not a database");
        const main_window window(files, settings);
        QCOMPARE(window.current_page(), QString("welcome"));
        QCOMPARE(notice_sentence(window, "welcome_notice"), QString("The game data file is damaged. Import it again."));
        QCOMPARE(shown_notice(window, "welcome_notice")->kind(), notice_kind::error);
        QVERIFY(notice_details(window, "welcome_notice").contains("file is not a database"));
        QVERIFY(!notice_sentence(window, "welcome_notice").contains("Query failed"));
    }

    void failed_first_import_on_welcome() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        write_text(directory.filePath("bad.iso"), "not an image of a disc");
        main_window window(files, settings);
        window.start_import(directory.filePath("bad.iso"));
        QTRY_COMPARE(window.current_page(), QString("welcome"));
        QCOMPARE(notice_sentence(window, "welcome_notice"), QString("The file is not an ISO image."));
        QCOMPARE(shown_notice(window, "welcome_notice")->kind(), notice_kind::error);
        QVERIFY(notice_action(window, "welcome_notice").isEmpty());
        QVERIFY(!notice_details(window, "welcome_notice").isEmpty());
        QVERIFY(!QFile::exists(to_qstring(files.get_game_data())));
        QVERIFY(settings.value("iso/path").toString().isEmpty());
    }

    void files_lie_beside_the_program() {
        QTemporaryDir directory;
        const app_files files = app_files::beside(directory.path());
        const std::filesystem::path data = to_path(directory.path()) / "data";
        QVERIFY(files.get_game_data() == data / "game-data.sqlite3");
        QVERIFY(files.get_user_data() == data / "user-data.sqlite3");
        QVERIFY(files.get_settings() == data / "settings.ini");
        QVERIFY(QFileInfo(to_qstring(data)).isDir());
    }

    void program_folder_is_beside_the_appimage() {
        const QString unpacked = "/tmp/.mount_setsmi1";
        QCOMPARE(program_directory("/home/player/Apps/setsmith-0.1.0-x86_64.AppImage", unpacked, unpacked + "/usr/bin"), QString("/home/player/Apps"));
        QCOMPARE(program_directory("/home/player/Games and tools/MH čšž/setsmith.AppImage", unpacked, unpacked + "/usr/bin"),
                 QString("/home/player/Games and tools/MH čšž"));
        QCOMPARE(program_directory("", "", "/opt/setsmith"), QString("/opt/setsmith"));
    }

    // a terminal or an editor that runs from an AppImage hands its variables on to the programs it starts
    void data_stays_beside_a_program_outside_the_appimage() {
        QCOMPARE(program_directory("/home/player/Apps/editor.AppImage", "/tmp/.mount_editor", "/opt/setsmith"), QString("/opt/setsmith"));
        QCOMPARE(program_directory("/home/player/Apps/editor.AppImage", "/tmp/.mount_editor", "/tmp/.mount_editor2/usr/bin"),
                 QString("/tmp/.mount_editor2/usr/bin"));
        QCOMPARE(program_directory("/home/player/Apps/editor.AppImage", "", "/opt/setsmith"), QString("/opt/setsmith"));
    }

    void unwritable_folder_is_reported() {
        QTemporaryDir directory;
        const QString data = directory.filePath("data");
        QVERIFY(QDir().mkpath(data));
        QVERIFY(set_folder_writable(data, false));
        const app_files files = app_files::in(data);
        QSettings settings(to_qstring(files.get_settings()), QSettings::IniFormat);
        const main_window window(files, settings);
        QVERIFY(set_folder_writable(data, true));
        QCOMPARE(window.current_page(), QString("welcome"));
        QCOMPARE(notice_sentence(window, "welcome_data_notice"), QString("The program cannot save here. Move it to another folder."));
        // a long path goes to the details, which wrap
        QCOMPARE(notice_details(window, "welcome_data_notice"), data);
    }

    void owned_state_writes_and_signals() {
        QTemporaryDir directory;
        const std::filesystem::path file = to_path(directory.filePath("user-data.sqlite3"));
        owned_state state;
        QSignalSpy changed(&state, &owned_state::changed);
        state.set_file(file);
        QCOMPARE(changed.count(), 1);
        state.set_armor(2, "Fatalis Hide Z", true);
        state.set_weapon(true, "Some Bowgun", true, true);
        state.set_weapon(false, "Bone Blade", true, false);
        QCOMPARE(changed.count(), 4);
        const user_data::owned_list stored = user_data::owned_records::open(file).load_owned();
        QCOMPARE(stored.get_armor().size(), std::size_t{1});
        QCOMPARE(stored.get_armor().front().get_type(), 2);
        QCOMPARE(stored.get_armor().front().get_level(), 0);
        QCOMPARE(stored.get_weapons().size(), std::size_t{2});
        for (const user_data::owned_weapon& weapon : stored.get_weapons()) {
            QCOMPARE(weapon.get_bowgun().has_value(), weapon.is_ranged());
            if (weapon.get_bowgun()) {
                QCOMPARE(weapon.get_bowgun()->get_stage(), 0);
                QVERIFY(weapon.get_bowgun()->get_attachments().empty());
            }
        }
        QCOMPARE(state.get().get_armor().size(), std::size_t{1});
        QCOMPARE(state.get().get_weapons().size(), std::size_t{2});
        state.set_armor(2, "Fatalis Hide Z", false);
        QCOMPARE(changed.count(), 5);
        QVERIFY(state.get().get_armor().empty());
        QVERIFY(user_data::owned_records::open(file).load_owned().get_armor().empty());
        // another writer of the file
        user_data::owned_records::open(file).set_material("Ore", 3);
        state.reload();
        QCOMPARE(changed.count(), 6);
        QCOMPARE(state.get().get_materials().size(), std::size_t{1});
        state.set_file(std::nullopt);
        QVERIFY(state.get().get_materials().empty() && state.get().get_weapons().empty());
    }

    void newer_user_file() {
        QTemporaryDir directory;
        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        const app_files files = app_files::in(directory.filePath("data"));
        {
            common::sqlite_database newer = common::sqlite_database::create_new(files.get_user_data());
            newer.execute("CREATE TABLE FUTURE (ID INTEGER); PRAGMA user_version = " + std::to_string(user_data::user_file::VERSION + 1));
        }
        const QByteArray before = bytes_of(to_qstring(files.get_user_data()));
        const main_window window(files, settings);
        QVERIFY(notice_sentence(window, "welcome_data_notice").contains("newer"));
        QVERIFY(bytes_of(to_qstring(files.get_user_data())) == before);
    }

    void made_up_game_card_shows_its_pieces() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const std::filesystem::path file = to_path(directory.filePath("game.sqlite3"));
        test_support::write_made_up_game(file);
        const auto game = std::make_shared<const user_data::loaded_game>(user_data::loaded_game::load(file));
        const user_data::search_conditions conditions({"Attack Up (Small)"}, false, true, 0, "", data_structures::exclusions(), 1000, 100);
        user_data::live_results live(100);
        const std::vector<data_structures::armor_set> sets = user_data::run_search(conditions, *game, live).get_sets();
        QCOMPARE(sets.size(), std::size_t(1));
        exclusion_list exclusions;
        found_card card(sets.at(0), game, std::make_shared<const game_icons>(game->get_icons()), conditions.wanted_thresholds(), "", false, true, &exclusions);
        card.toggle();
        for (const char* name : {"Attack Helm", "Attack Mail", "Attack Vambraces", "Attack Tasset", "Attack Greaves"}) {
            QCOMPARE(labels_reading(card, QString(name)).size(), 1);
        }
    }

    void program_icon_has_every_size() {
        const QIcon icon = program_icon();
        QCOMPARE(icon.availableSizes().size(), 7);
        for (const int side : {16, 24, 32, 48, 64, 128, 256}) {
            QVERIFY(icon.availableSizes().contains(QSize(side, side)));
        }
    }

    // every problem has its sentence, the technical text goes to the details
    void problems_have_sentences() {
        using enum notices::problem_kind;
        const std::vector<std::pair<notices::problem_kind, std::string>> sentences = {
            {game_data_damaged, "The game data file is damaged."}, {game_data_cannot_open, "The game data file cannot be opened."},
            {game_data_in_use, "The game data file is in use by another program."}, {game_data_cannot_write, "The game data file cannot be written."},
            {game_data_cannot_read, "The game data file cannot be read."}, {saved_data_damaged, "The saved data file is damaged."},
            {saved_data_cannot_open, "The saved data file cannot be opened."}, {saved_data_in_use, "The saved data file is in use by another program."},
            {saved_data_cannot_write, "The saved data file cannot be written."}, {saved_data_cannot_read, "The saved data file cannot be read."},
            {disk_full, "The disk is full."}, {iso_cannot_open, "The ISO cannot be opened."}, {not_iso, "The file is not an ISO image."},
            {not_fucomplete, "This ISO is not FUComplete 1.4.0."}, {import_failed, "The import failed."}, {save_cannot_read, "The save file cannot be read."},
            {search_failed, "The search failed."}};
        for (const auto& [kind, sentence] : sentences) {
            QVERIFY(notices::text_of(notices::problem(kind, false, "t")) == notices::notice_text(sentence, "t"));
        }
        QVERIFY(notices::text_of(notices::problem(game_data_damaged, true, "t")) == notices::notice_text("The game data file is damaged. Import it again.", "t"));
    }

    // these say all, there is nothing for Details
    void errors_for_the_player_have_no_details() {
        using enum save_game::save_error::reason;
        for (const auto& [why, sentence] : {std::pair(unreadable, "Cannot read the file."), std::pair(not_a_save, "Not a save file."),
                                            std::pair(damaged, "Damaged save or another game."),
                                            std::pair(unknown_equipment, "The save holds equipment the game data does not know.")}) {
            QVERIFY(notices::text_of(save_game::save_error(why), notices::notice_subject::save_file) == notices::notice_text(sentence, ""));
        }
        QVERIFY(notices::text_of(user_data::newer_file_error(7, 6), notices::notice_subject::saved_data) ==
                notices::notice_text("The saved searches were written by a newer version of the program (file version 7, this program knows 6), so they are left as they are.", ""));
        QVERIFY(notices::text_of(std::bad_alloc(), notices::notice_subject::search) == notices::notice_text("The search failed.", std::bad_alloc().what()));
    }

    // percent once the units are known, the time left after 3 s and one unit
    void fights_are_told_in_every_state() {
        using namespace std::chrono_literals;
        fight_view view;
        QCOMPARE(fight_line(view), QString());
        view.state = fight_state::running;
        view.monster = "Rathian";
        view.done = 21;
        view.all = 59;
        QCOMPARE(fight_line(view), QString("Simulating fights: Rathian, 21 of 59 monsters done"));
        QCOMPARE(waiting_line(view, "Rathian"), QString("Simulating fights: Rathian"));
        view.left = 61s;
        QCOMPARE(fight_line(view), QString("Simulating fights: Rathian, 21 of 59 monsters done, about 2 min left"));
        view.left = 60s;
        QCOMPARE(fight_line(view), QString("Simulating fights: Rathian, 21 of 59 monsters done, about 1 min left"));
        view.left = 59s;
        QCOMPARE(fight_line(view), QString("Simulating fights: Rathian, 21 of 59 monsters done, less than 1 min left"));
        view.failed = {{"Khezu", "why"}};
        QCOMPARE(fight_line(view), QString("Simulating fights: Rathian, 21 of 59 monsters done, 1 failed, less than 1 min left"));
        view.piece = 18;
        view.pieces = 43;
        QCOMPARE(waiting_line(view, "Rathian"), QString("Simulating fights: Rathian, 18 of 43"));
        QCOMPARE(waiting_line(view, "Khezu"), QString("Simulating Khezu failed"));
        view = {};
        view.state = fight_state::paused;
        view.done = 21;
        view.all = 59;
        QCOMPARE(fight_line(view), QString("Fights paused, 21 of 59 monsters done"));
        QCOMPARE(waiting_line(view, "Rathian"), QString("Fights paused, 21 of 59 monsters done"));
        view.state = fight_state::no_iso;
        QCOMPARE(fight_line(view), QString("Fights need the ISO, 21 of 59 monsters done"));
        view.state = fight_state::failed;
        view.failed = {{"Rathian", "why"}};
        QCOMPARE(fight_line(view), QString("Simulating Rathian failed"));
        view.failed = {{"Rathian", "why"}, {"Khezu", "why"}, {"Tigrex", "why"}};
        QCOMPARE(fight_line(view), QString("Simulating 3 monsters failed"));
    }

    void progress_line_tells_the_time() {
        using std::chrono::milliseconds;
        QCOMPARE(progress_line(0, 0, milliseconds(12'400)), "12 s");
        QCOMPARE(progress_line(10, 40, milliseconds(2'000)), "25% · 2 s");
        QCOMPARE(progress_line(0, 40, milliseconds(5'000)), "0% · 5 s");
        QCOMPARE(progress_line(10, 40, milliseconds(12'000)), "25% · 12 s · 36 s left");
        QCOMPARE(progress_line(1, 2, milliseconds(65'000)), "50% · 1 min 5 s · 1 min 5 s left");
    }

    // the line under No sets found names only the limits the player set
    void limits_line_names_own_limits() {
        const std::vector<std::string> defaults{"Training Helm", "Training Mail"};
        const int any = user_data::ANY_PENALTIES;
        using names = std::vector<std::string>;
        const auto line = [&](const names& pieces, const names& decorations, const names& materials, const int low, const int high, const int penalties, const bool reachable) {
            return limits_line(user_data::search_conditions({"Guts"}, true, true, 0, "", data_structures::exclusions(pieces, decorations, materials, low, high), penalties, 100)
                                   .with_only_reachable(reachable), defaults);
        };
        QCOMPARE(line(defaults, {}, {}, 1, 10, any, false), "");
        QCOMPARE(line({"Training Helm", "Training Mail", "Leather Cap", "Bone Helm"}, {}, {}, 1, 1, 0, false), "Rarity 1–1 · 2 pieces left out · Max penalties 0");
        QCOMPARE(line({"Training Helm", "Training Mail", "Leather Cap"}, {}, {}, 1, 10, any, false), "1 piece left out");
        QCOMPARE(line(defaults, {"Attack Jewel"}, {}, 1, 10, any, false), "1 decoration left out");
        QCOMPARE(line(defaults, {}, {"Bone", "Iron Ore", "Earth Crystal"}, 1, 10, any, false), "3 materials left out");
        // a default piece taken back widens the search
        QCOMPARE(line({"Training Helm"}, {}, {}, 1, 10, any, false), "");
        // names compare without case, as everywhere
        QCOMPARE(line({"training helm", "TRAINING MAIL"}, {}, {}, 1, 10, any, false), "");
        QCOMPARE(line(defaults, {}, {}, 3, 10, 2, false), "Rarity 3–10 · Max penalties 2");
        QCOMPARE(line(defaults, {}, {}, 1, 10, 2, true), "Max penalties 2 · Only obtainable gear");
    }

    // Rusted comes only from a stone and upgrades into Restored
    void ways_are_named() {
        using data_structures::piece_choice;
        using data_structures::step_kind;
        using user_data::cost_row_kind;
        using user_data::weapon_path;
        const auto blade = [](const int id, const std::string& name) {
            return data_structures::weapon(id, name, false, 1000, 0, data_structures::weapon_class::great_sword);
        };
        const data_structures::weapon_tree tree({blade(1, "Rusted"), blade(2, "Restored")}, {{1, 2}}, {{{2, step_kind::forge}, {{100, "Ore", 1}}}}, {},
                                                {{1, {820, "Flat Ruststone", 1}, 5}});
        const auto names = [&](const cost_row_kind kind, const std::vector<user_data::cost_way>& ways) {
            std::vector<user_data::cost_option> options;
            for (const user_data::cost_way& way : ways) {
                options.emplace_back(way, 1000);
            }
            const user_data::cost_row row(kind, 1, "One", false, 0, 1, 0, options, 0, 1000, {}, 0, std::nullopt, std::nullopt);
            QStringList out;
            for (std::size_t index = 0; index < options.size(); index++) {
                out << way_words::option_name(tree, row, index);
            }
            return out;
        };
        QCOMPARE(names(cost_row_kind::piece, {piece_choice(1, step_kind::forge, 0), piece_choice(1, step_kind::ticket, 0), piece_choice(1, step_kind::forge, 1),
                                              piece_choice(1, step_kind::felyne, 0)}),
                 QStringList({"Forge", "Ticket", "Forge 2", "Felyne"}));
        QCOMPARE(names(cost_row_kind::decoration, {0}), QStringList({"Recipe"}));
        QCOMPARE(names(cost_row_kind::decoration, {0, 1}), QStringList({"Recipe 1", "Recipe 2"}));
        QCOMPARE(names(cost_row_kind::weapon, {weapon_path({1, 2}, 1, step_kind::forge), weapon_path({1, 2}, 0, step_kind::owned), weapon_path({1, 2}, 0, step_kind::draw)}),
                 QStringList({"from Restored, forge, 0 steps", "from Rusted, owned, 1 step", "from Rusted, Flat Ruststone (5%), 1 step"}));
        QCOMPARE(way_words::start_name(tree, 2, step_kind::forge), "Forge");
        QCOMPARE(way_words::start_name(tree, 1, step_kind::draw), "Flat Ruststone (5%)");
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, (void) way_words::start_text(tree, 2, step_kind::upgrade));
    }

    void a_saved_search_tells_its_conditions() {
        const auto texts = [](const user_data::search_conditions& conditions, const std::size_t sets) {
            const search_card card(user_data::search_summary(1, "2026-11-09T11:00:00Z", "Test", conditions, sets), nullptr);
            QStringList out;
            for (const char* name : {"search_hunter", "search_limits", "search_leave_out", "search_count"}) {
                out << card.findChild<QLabel*>(name)->text();
            }
            return out;
        };
        const data_structures::exclusions nothing;
        QCOMPARE(texts(user_data::search_conditions({"Guts", "Focus"}, false, true, 3, "", nothing, user_data::ANY_PENALTIES, 100), 0),
                 QStringList({"gunner, male, 3 weapon slots", "any penalties, rarity 1 to 10, 100 results", "0 pieces, 0 decorations, 0 materials", "no sets"}));
        QCOMPARE(texts(user_data::search_conditions({"Guts"}, true, false, 1, "Iron Sword", nothing, 2, 100), 1),
                 QStringList({"blademaster, female, weapon Iron Sword", "max 2 penalties, rarity 1 to 10, 100 results", "0 pieces, 0 decorations, 0 materials", "1 set"}));
        QCOMPARE(texts(user_data::search_conditions({"Guts"}, true, true, 1, "", nothing, 2, 100), 2).first(), "blademaster, male, 1 weapon slot");
    }

    void a_file_beside_the_program_changes_texts() {
        static constexpr unsigned char other_texts[] = {
#embed "other_texts.qm"
        };
        QCOMPARE(qtTrId("results.no-sets-yet"), "No sets yet");
        QTemporaryDir directory;
        const QString path = directory.filePath(window_texts::FILE_NAME);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write(reinterpret_cast<const char*>(other_texts), sizeof other_texts) > 0);
        file.close();
        {
            const window_texts changed(directory.path());
            QVERIFY(!changed.is_file_broken());
            QCOMPARE(qtTrId("results.no-sets-yet"), "Nothing here");
            // a text the file does not have comes from the program
            QCOMPARE(qtTrId("results.press-search"), "Press Search to find them.");
        }
        QCOMPARE(qtTrId("results.no-sets-yet"), "No sets yet");
    }

    void stops_of_a_round_lie_in_a_ring() {
        using user_data::route_stop;
        std::vector<route_stop> round;
        for (std::size_t stop = 0; stop < 6; stop++) {
            round.emplace_back(static_cast<int>(stop), std::vector{user_data::route_turn((stop + 1) % 6, 1)});
        }
        const std::vector<QPointF> places = chain_places::places_of(round);
        const QPointF middle = std::ranges::fold_left(places, QPointF(), std::plus()) / 6;
        const auto length = [](const QPointF& way) { return std::hypot(way.x(), way.y()); };
        for (std::size_t stop = 0; stop < 6; stop++) {
            QVERIFY(std::abs(length(places[stop] - middle) - length(places[0] - middle)) < 0.01);
            QVERIFY(std::abs(length(places[(stop + 1) % 6] - places[stop]) - 1) < 0.15);
        }
        QCOMPARE(chain_places::places_of(round), places);
        QCOMPARE(chain_places::places_of({route_stop(8, {})}), std::vector<QPointF>{QPointF()});
        // four stops in the order 0 2 1 3 of a square would cross
        QCOMPARE(chain_places::crossings({{0, {{1, 1}}}, {1, {{2, 1}}}, {2, {{3, 1}}}, {3, {{0, 1}}}}, {{0, 0}, {1, 1}, {1, 0}, {0, 1}}), std::size_t{1});
    }

    void a_broken_file_of_texts_is_told() {
        QTemporaryDir directory;
        QVERIFY(!window_texts(directory.path()).is_file_broken());
        QFile file(directory.filePath(window_texts::FILE_NAME));
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write("x") == 1);
        file.close();
        const window_texts broken(directory.path());
        QVERIFY(broken.is_file_broken());
        QCOMPARE(qtTrId("results.no-sets-yet"), "No sets yet");

        QSettings settings(directory.filePath("settings.ini"), QSettings::IniFormat);
        main_window window(app_files::in(directory.filePath("data")), settings);
        window.tell_broken_texts();
        QCOMPARE(notice_sentence(window, "welcome_data_notice"), "The texts in setsmith_en.qm cannot be read.");
        QCOMPARE(notice_sentence(window, "data_notice"), "The texts in setsmith_en.qm cannot be read.");
    }
};

QTEST_MAIN(gui_tests)
#include "gui_tests.moc"
