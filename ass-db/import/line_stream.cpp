#include "line_stream.h"

#include <utility>

importer::line_buffer::line_buffer(std::function<void(const std::string&)> on_line) : on_line(std::move(on_line)) {
}

void importer::line_buffer::finish_line() {
    if (!pending.empty()) {
        on_line(pending);
        pending.clear();
    }
}

importer::line_buffer::int_type importer::line_buffer::overflow(const int_type character) {
    if (traits_type::eq_int_type(character, traits_type::eof())) {
        return traits_type::not_eof(character);
    }
    const char one = traits_type::to_char_type(character);
    if (one == '\n' || one == '\r') {
        finish_line();
    }
    else {
        pending.push_back(one);
    }
    return character;
}

std::streamsize importer::line_buffer::xsputn(const char* text, const std::streamsize count) {
    for (std::streamsize index = 0; index < count; index++) {
        overflow(traits_type::to_int_type(text[index]));
    }
    return count;
}

int importer::line_buffer::sync() {
    finish_line();
    return 0;
}

importer::line_stream::line_stream(std::function<void(const std::string&)> on_line) : std::ostream(nullptr), buffer(std::move(on_line)) {
    rdbuf(&buffer);
}
