//
// The game data the reference shows, with its icons and the catalog made from it
//

#ifndef SETSMITH_REFERENCE_DATA_H
#define SETSMITH_REFERENCE_DATA_H

#include <filesystem>
#include <memory>
#include <set>
#include <utility>

#include "card_parts.h"
#include "reference/reference_book.h"
#include "reference/reference_catalog.h"
#include "search_session/loaded_game.h"

class reference_data {
private:
    std::shared_ptr<const user_data::loaded_game> game;
    std::shared_ptr<const game_icons> icons;
    user_data::reference_book book;
    user_data::reference_catalog catalog;

public:
    // game may not be null
    reference_data(std::shared_ptr<const user_data::loaded_game> game_arg, std::shared_ptr<const game_icons> icons_arg, user_data::reference_book book_arg)
        : game(std::move(game_arg)), icons(card_parts::or_none(std::move(icons_arg))), book(std::move(book_arg)), catalog(*game, book) {
    }

    [[nodiscard]] const user_data::loaded_game& get_game() const {
        return *game;
    }

    // never null
    [[nodiscard]] const std::shared_ptr<const game_icons>& get_icons() const {
        return icons;
    }

    [[nodiscard]] const user_data::reference_book& get_book() const {
        return book;
    }

    // as user_data::reference_book::read_new_routes
    std::set<int> read_new_routes(const std::filesystem::path& file) {
        return book.read_new_routes(file);
    }

    [[nodiscard]] const user_data::reference_catalog& get_catalog() const {
        return catalog;
    }
};

#endif //SETSMITH_REFERENCE_DATA_H
