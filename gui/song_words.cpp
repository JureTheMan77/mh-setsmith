#include "song_words.h"

#include <ranges>

#include "search_session/playable_songs.h"

std::optional<shown_songs> songs_of(const user_data::loaded_game& game, const int weapon_id) {
    const std::vector<int>& notes = game.weapon_stats_of(weapon_id).get_notes();
    if (notes.empty()) {
        return std::nullopt;
    }
    const auto colours = [&game](const std::vector<int>& ids) {
        return ids | std::views::transform([&game](const int id) { return QColor::fromRgb(static_cast<QRgb>(game.get_note_colours().at(id))); }) | std::ranges::to<std::vector<QColor>>();
    };
    std::vector<shown_song> songs;
    for (const user_data::song& one : user_data::playable_songs(notes, game.get_moves().get_songs())) {
        songs.emplace_back(QString::fromStdString(one.get_name()), colours(one.get_notes()));
    }
    return shown_songs(colours(notes), std::move(songs)).of_weapon(weapon_id);
}
