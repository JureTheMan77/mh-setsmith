//
// Watches the fights that the import left for later, one monster after another: whose turn it is, the pause and what goes wrong.
//

#ifndef SETSMITH_FIGHT_CONTROL_H
#define SETSMITH_FIGHT_CONTROL_H

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include <QObject>

#include "damage/monster_list.h"
#include "fight_runner.h"
#include "fight_view.h"
#include "fights/fight_pace.h"
#include "fights/fight_queue.h"
#include "iso_file.h"

class QSettings;

class fight_control : public QObject {
    Q_OBJECT

private:
    QSettings& settings; // the ISO of the last import and the pause
    fight_runner runner;
    std::filesystem::path database;
    std::optional<iso_file> iso;
    std::optional<fights::fight_queue> queue; // none without game data
    fights::fight_pace pace;
    std::optional<std::string> chosen; // in Choose Weapon
    std::optional<std::string> running;
    int piece = 0;
    int pieces = 0;
    bool iso_missing = false;
    bool halted = false; // the next monster would fail too
    bool suspended = false; // for an import

    // the monster that should run now
    [[nodiscard]] std::optional<std::string> next() const;
    // starts or stops what the queue wants, and tells
    void advance();
    void take(const fight_outcome& outcome);

public:
    explicit fight_control(QSettings& settings, fight_source source = fight_runner::from_iso, QObject* parent = nullptr);

    // goes on with the monsters that are not done, the old ones are stopped
    void set_game(const std::shared_ptr<const user_data::monster_list>& monsters, const std::filesystem::path& file);
    void clear();

    // the game data file is free when this returns, until go_on or set_game
    void suspend();
    void go_on();

    // the monster of Choose Weapon, a new one goes before the others
    void choose(const std::optional<std::string>& monster);
    void move_to_front(const std::string& monster);

    // also in the next run of the program
    void pause();
    void resume();
    // the failed ones, also after a pause
    void retry();
    // the same ISO in another place
    void use_iso(const iso_file& found);

    [[nodiscard]] fight_view view() const;

Q_SIGNALS:
    void changed();
    // a monster more is done
    void simulated(const std::shared_ptr<const user_data::monster_list>& monsters);
};

#endif //SETSMITH_FIGHT_CONTROL_H
