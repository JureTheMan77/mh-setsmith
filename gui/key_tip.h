//
// The tip over gear with its key materials, and over a material with the gear it is key for
//

#ifndef SETSMITH_KEY_TIP_H
#define SETSMITH_KEY_TIP_H

#include <memory>
#include <vector>

#include <QFrame>
#include <QStringList>

#include "search_session/loaded_game.h"
#include "shown_gear.h"
#include "user_data/owned_list.h"

class QVBoxLayout;
class game_icons;

class key_tip : public QFrame {
private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    QVBoxLayout* layout = nullptr;
    QStringList lines;

    // icon and name, with a tick or its room in front of it when marks are wanted
    [[nodiscard]] QWidget* entry(const shown_thing& thing, bool with_mark, bool is_marked, const QString& more = QString());
    void add_heading(const QString& text);
    void add_line();
    // the stone a weapon is drawn from, or what a stone gives
    void add_draws(const shown_thing& thing, const user_data::owned_list& owned);
    void add_recipes(const user_data::gear_ref& gear, const user_data::owned_list& owned);
    void add_gear(const std::vector<user_data::gear_ref>& gear, const QSize& room);

protected:
    void paintEvent(QPaintEvent* event) override;

public:
    // room is the size of the screen, a long list takes as many columns as it needs to fit; note is the last line, may be empty
    key_tip(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons, const shown_thing& thing, const user_data::owned_list& owned,
            const QString& note, const QSize& room, QWidget* parent);

    // false for gear without a recipe and for a material that is no key
    [[nodiscard]] static bool tells_of(const user_data::loaded_game& game, const shown_thing& thing);

    // beside the cursor, moved so that the whole tip is on the screen
    [[nodiscard]] static QPoint place(const QPoint& cursor, const QSize& size, const QRect& screen);

    // what the tip says, line by line
    [[nodiscard]] QStringList text_lines() const {
        return lines;
    }
};

#endif //SETSMITH_KEY_TIP_H
