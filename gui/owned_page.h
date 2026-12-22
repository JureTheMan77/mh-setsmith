//
// The Owned tab: what the hunter of a save has, read from the save and edited by hand.
//

#ifndef SETSMITH_OWNED_PAGE_H
#define SETSMITH_OWNED_PAGE_H

#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QDateTime>
#include <QString>
#include <QWidget>

#include "game_icons.h"
#include "notices/notice_text.h"
#include "save_game/hunter_block.h"
#include "search_logic/hunter_sex.h"
#include "search_session/loaded_game.h"
#include "user_data/owned_list.h"
#include "user_data/save_source.h"

class notice_bar;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTabWidget;
class money_label;
class owned_item;
class owned_list_view;
class owned_state;

class owned_page : public QWidget {
    Q_OBJECT

private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    std::optional<std::filesystem::path> store_file;
    owned_state* state = nullptr;
    // the sex of the search form, the armor follows it while no save told one
    search_logic::hunter_sex form_sex = search_logic::hunter_sex::male;
    // an edit on the page itself does not fill the lists again, an unchecked row stays
    bool writing = false;
    // the hunter names are read when the page is first shown, not at every start
    bool hunters_waiting = false;
    // the page before the last reading or reset, for its Undo
    struct undo_point {
        user_data::owned_list list;
        std::optional<user_data::save_source> source;
        QString path;
        // the names in the hunter box with their slots
        std::vector<std::pair<QString, int>> hunters;
    };
    std::optional<undo_point> before;
    // UTC, empty before the first reading of this save
    std::string last_read_at;
    // the time of the save file at the last reading in this run, compared instead of the clock
    std::optional<QDateTime> read_file_time;
    // the time of the save when the player closed "The save changed.", told again only for another one
    std::optional<QDateTime> closed_file_time;
    enum class notice_action { none, undo, read_again };
    notice_action shown_action = notice_action::none;
    QLineEdit* save_path = nullptr;
    QPushButton* choose_save_file = nullptr;
    QComboBox* hunter = nullptr;
    QPushButton* read_button = nullptr;
    QLabel* read_at = nullptr;
    money_label* money = nullptr;
    // shown while a save told the sex
    QLabel* sex_caption = nullptr;
    QLabel* sex_value = nullptr;
    notice_bar* error = nullptr;
    QTabWidget* kinds = nullptr;
    // materials, decorations, armor and weapons
    std::array<owned_list_view*, 4> lists{};

    void show_error(const std::optional<notices::notice_text>& text);
    // the lists of the game data with what the hunter owns
    void fill(const user_data::owned_list& owned);
    void show_counts();
    void show_read_at(const std::string& read_at_utc);
    // the hunters of the save into the box, the one of this slot chosen
    void show_hunters(const QString& path, int slot);
    void put_hunters(const std::vector<save_game::hunter_block>& hunters, int slot);
    // the hunter of the last reading, else the first
    [[nodiscard]] int stored_hunter() const;
    // in one write
    void write(const std::vector<owned_item>& changed);
    void remember_save();
    [[nodiscard]] std::vector<std::pair<QString, int>> hunter_items() const;
    // forgets the save, the hunter and the money and empties the list
    void reset();
    void undo();
    void forget_undo();

protected:
    void showEvent(QShowEvent* event) override;

public:
    // without a shared state the page has its own
    explicit owned_page(owned_state* shared = nullptr, QWidget* parent = nullptr);

    // nothing for no game data, the page is then disabled
    void set_game(std::shared_ptr<const user_data::loaded_game> game, std::shared_ptr<const game_icons> icons);

    // the player's file with the list, the save and the hunter
    void set_store_file(std::filesystem::path file);

    // the sex of the search form, for the armor while no save told one
    void set_form_sex(search_logic::hunter_sex sex);

    // public for the tests like start_import of the window: reads the names of the hunters
    void choose_save(const QString& path);

    // replaces the whole list with the chosen hunter's, a failure leaves it
    void read_save();

    // tells when the save was written after the last reading
    void check_save();
};

#endif //SETSMITH_OWNED_PAGE_H
