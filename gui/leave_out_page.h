#ifndef SETSMITH_LEAVE_OUT_PAGE_H
#define SETSMITH_LEAVE_OUT_PAGE_H

#include <array>
#include <memory>
#include <string>
#include <vector>

#include <QWidget>

#include "exclusion_kind.h"
#include "search_session/form_choices.h"
#include "search_session/loaded_game.h"

class QPushButton;
class QTabWidget;
class exclusion_list;
class exclusion_picker;
class game_icons;

// the Leave out tab: pieces, decorations and materials, one kind at a time
class leave_out_page : public QWidget {
    Q_OBJECT

private:
    exclusion_list* list = nullptr;
    QTabWidget* kinds = nullptr;
    std::array<exclusion_picker*, EXCLUSION_KINDS> pickers{};
    QPushButton* reset = nullptr;
    // sorted
    std::vector<std::string> default_pieces;

    void show_counts();
    void reset_to_default();
    [[nodiscard]] bool is_default() const;

public:
    explicit leave_out_page(exclusion_list* list, QWidget* parent = nullptr);

    void set_choices(const user_data::form_choices& choices);

    // the icons of the rows and of the empty lists, none without game data
    void set_game(const std::shared_ptr<const user_data::loaded_game>& game, const std::shared_ptr<const game_icons>& icons);

    // the pieces the program leaves out by default, sorted
    [[nodiscard]] const std::vector<std::string>& get_default_pieces() const {
        return default_pieces;
    }
};

#endif //SETSMITH_LEAVE_OUT_PAGE_H
