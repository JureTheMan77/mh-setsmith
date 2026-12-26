#include "song_reader.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <stdexcept>

namespace {
    constexpr int note_count = 7;
    constexpr std::uint32_t colour_table = 0x08938228; // from note 0, as 0xAABBGGRR
    constexpr std::uint32_t horn_notes_table = 0x089B2FB8;
    constexpr int horn_note_rows = 20;

    constexpr std::uint32_t song_table = 0x09C06EA8;
    constexpr std::uint32_t effect_table = 0x09C06F68;
    constexpr std::uint32_t song_count = 47;
    constexpr std::uint32_t notes_in_song = 4;
    constexpr int not_this_note = 0x80;

    constexpr std::uint32_t message_table = 0x089B0744; // text by the number of a message
    // the message 0x09BAC540 sends for each effect, of the ones it draws from the better one, as in the melody list
    constexpr std::array messages = {0, 2, 4, 5, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 19, 20, 21, 23, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 40, 41, 43, 44, 46, 47, 49, 50, 52, 53};
}

std::vector<int> game::read_note_colours(const loaded_module& eboot) {
    std::vector<int> out;
    for (std::uint32_t note = 1; note <= note_count; note++) {
        const std::uint32_t colour = eboot.u32(colour_table + 4 * note);
        if (colour >> 24 != 0xFF) {
            throw std::runtime_error(std::format("The colour of note {} is {:#x}, which the game does not have", note, colour));
        }
        out.push_back(static_cast<int>((colour & 0xFF) << 16 | (colour & 0xFF00) | (colour >> 16 & 0xFF)));
    }
    return out;
}

std::array<int, 3> game::read_horn_notes(const loaded_module& eboot, const int row) {
    if (row < 0 || row >= horn_note_rows) {
        throw std::runtime_error(std::format("There is no row {} of horn notes", row));
    }
    std::array<int, 3> out{};
    for (std::uint32_t position = 0; position < out.size(); position++) {
        out.at(position) = eboot.u8(horn_notes_table + 3 * static_cast<std::uint32_t>(row) + position);
    }
    if (std::ranges::any_of(out, [](const int note) { return note < 1 || note > note_count; }) || out[0] == out[1] || out[1] == out[2] || out[0] == out[2]) {
        throw std::runtime_error(std::format("Row {} of the horn notes does not hold three different notes", row));
    }
    return out;
}

std::vector<game::song> game::read_songs(const loaded_module& eboot, const loaded_module& task, const std::vector<std::string>& texts) {
    std::vector<song> out;
    for (std::uint32_t number = 0; number < song_count; number++) {
        song one;
        one.effect = task.u8(effect_table + number);
        if (one.effect >= static_cast<int>(messages.size())) {
            throw std::runtime_error(std::format("Song {} has the effect {}, which the game does not have", number, one.effect));
        }
        const std::uint32_t message = static_cast<std::uint32_t>(messages.at(static_cast<std::size_t>(one.effect)));
        const std::size_t text = static_cast<std::size_t>(eboot.u16(message_table + 2 * message));
        if (text >= texts.size() || texts.at(text).empty()) {
            throw std::runtime_error(std::format("The effect {} has no name", one.effect));
        }
        one.name = texts.at(text);
        for (std::uint32_t position = 0; position < notes_in_song; position++) {
            const int note = task.u8(song_table + notes_in_song * number + position);
            if ((note & ~not_this_note) > note_count) {
                throw std::runtime_error(std::format("Song {} holds the note {}, which the game does not have", number, note));
            }
            if (note != 0 && (note & not_this_note) == 0) {
                one.notes.push_back(note);
            }
        }
        if (one.notes.empty()) {
            throw std::runtime_error(std::format("Song {} has no note", number));
        }
        std::ranges::reverse(one.notes); // the game keeps the newest note first
        out.push_back(std::move(one));
    }
    return out;
}
