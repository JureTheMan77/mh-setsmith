//
// The hunter's Owned list and the chosen monster of the user file, shared by the Owned tab, the set cards and Choose Weapon.
//

#ifndef SETSMITH_OWNED_STATE_H
#define SETSMITH_OWNED_STATE_H

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include <QObject>
#include <QString>

#include "exclusion_list.h"
#include "notices/notice_text.h"
#include "search_logic/hunter_sex.h"
#include "search_session/loaded_game.h"
#include "search_session/out_of_reach.h"
#include "user_data/owned_list.h"
#include "user_data/owned_records.h"

class monster_state;

class owned_state : public QObject {
    Q_OBJECT

private:
    std::optional<std::filesystem::path> file;
    user_data::owned_list owned{{}, {}, {}, {}};
    // found once for all the cards, until the list or the game changes
    std::shared_ptr<const user_data::loaded_game> locked_game;
    std::map<search_logic::hunter_sex, user_data::out_of_reach> locked;
    monster_state* monster;

public:
    explicit owned_state(QObject* parent = nullptr);

    // reads the list and the monster, without a file there is neither
    void set_file(std::optional<std::filesystem::path> new_file);

    [[nodiscard]] const user_data::owned_list& get() const {
        return owned;
    }

    // the monster the damage is for, goes wherever the list goes
    [[nodiscard]] monster_state* get_monster() const {
        return monster;
    }

    // whether the hunter cannot get the piece or decoration yet, false for all without a save that told the progress
    [[nodiscard]] bool is_locked(const std::shared_ptr<const user_data::loaded_game>& game, exclusion_kind kind, const std::string& name, search_logic::hunter_sex sex);

    // reads the file again, after another writer; false after a failure
    bool reload();

    // a change of the file, read back at once; false after a failure or without a file
    bool write(std::function_ref<void(user_data::owned_records&)> change);

    // an owned piece is at level 0, not owned removes it
    bool set_armor(int type, const std::string& name, bool is_owned);

    // an owned bowgun is at stage 0 without attachments
    bool set_weapon(bool ranged, const std::string& name, bool is_owned, bool bowgun);

    bool set_material(const std::string& name, int count);

    // typed money, the sex and the save stay
    bool set_money(int money);

    // the count holds the ones in equipment too, they stay there
    bool set_decoration(const std::string& name, int count);

Q_SIGNALS:
    void changed();
    void failed(const notices::notice_text& text);
};

#endif //SETSMITH_OWNED_STATE_H
