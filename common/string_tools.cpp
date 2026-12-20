//
// Created by jure on 21. 02. 26.
//

#include "string_tools.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace util {
    std::string string_tools::to_lower_ascii(const std::string& value) {
        std::string lowered = value;
        // the names hold nothing outside ASCII, so tolower per byte is enough
        std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](const unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return lowered;
    }

    std::string string_tools::trim(const std::string& value) {
        const auto not_space = [](const unsigned char character) { return std::isspace(character) == 0; };
        const auto first = std::find_if(value.begin(), value.end(), not_space);
        const auto last = std::find_if(value.rbegin(), value.rend(), not_space).base();
        return first < last ? std::string(first, last) : std::string();
    }

    std::optional<int> string_tools::trailing_signed_number(const std::string& text) {
        size_t digits_start = text.size();
        while (digits_start > 0 && std::isdigit(static_cast<unsigned char>(text.at(digits_start - 1))) != 0) {
            digits_start--;
        }
        // no digits at the end, or nothing before them that could be a sign
        if (digits_start == text.size() || digits_start == 0) {
            return std::nullopt;
        }
        // the sign is required, so a name like "Attack Up (Large)" or "Combine Success -5%" gives nothing
        const char sign = text.at(digits_start - 1);
        if (sign != '+' && sign != '-') {
            return std::nullopt;
        }
        try {
            const int magnitude = std::stoi(text.substr(digits_start));
            return sign == '-' ? -magnitude : magnitude;
        }
        catch (const std::exception&) {
            // more digits than an int can hold
            return std::nullopt;
        }
    }

    std::string string_tools::sql_literal(const std::string& value) {
        std::string out = "'";
        for (const char character : value) {
            // a name like "Hunter's Jewel" would otherwise close the literal, a backslash is plain text in SQLite
            if (character == '\'') {
                out.push_back(character);
            }
            out.push_back(character);
        }
        out.push_back('\'');
        return out;
    }

    namespace {
        // length of the well formed sequence at index and its code point, 0 when it is not one
        size_t decode_utf8(const std::string_view text, const size_t index, char32_t& code_point) {
            const auto lead = static_cast<unsigned char>(text[index]);
            size_t length = 0;
            char32_t smallest = 0;
            if (lead < 0x80) {
                code_point = lead;
                return 1;
            }
            if (lead >= 0xC2 && lead <= 0xDF) {
                length = 2;
                smallest = 0x80;
                code_point = lead & 0x1F;
            } else if (lead >= 0xE0 && lead <= 0xEF) {
                length = 3;
                smallest = 0x800;
                code_point = lead & 0x0F;
            } else if (lead >= 0xF0 && lead <= 0xF4) {
                length = 4;
                smallest = 0x10000;
                code_point = lead & 0x07;
            } else {
                return 0;
            }
            if (index + length > text.size()) {
                return 0;
            }
            for (size_t offset = 1; offset < length; offset++) {
                const auto next = static_cast<unsigned char>(text[index + offset]);
                if ((next & 0xC0) != 0x80) {
                    return 0;
                }
                code_point = (code_point << 6) | (next & 0x3F);
            }
            if (code_point < smallest || code_point > 0x10FFFF || (code_point >= 0xD800 && code_point <= 0xDFFF)) {
                return 0;
            }
            return length;
        }

        // simple lower case mapping of UnicodeData for U+0000 to U+017F
        char32_t lower(const char32_t code_point) {
            if ((code_point >= U'A' && code_point <= U'Z') || (code_point >= 0xC0 && code_point <= 0xDE && code_point != 0xD7)) {
                return code_point + 0x20;
            }
            if (code_point == 0x130) {
                return U'i';
            }
            if (code_point == 0x178) {
                return 0xFF;
            }
            // pairs start on an even code point, except from U+0139 to U+0148 and from U+0179 to U+017E
            const bool even_pairs = (code_point >= 0x100 && code_point <= 0x12F) || (code_point >= 0x132 && code_point <= 0x137) ||
                (code_point >= 0x14A && code_point <= 0x177);
            const bool odd_pairs = (code_point >= 0x139 && code_point <= 0x148) || (code_point >= 0x179 && code_point <= 0x17E);
            if ((even_pairs && code_point % 2 == 0) || (odd_pairs && code_point % 2 == 1)) {
                return code_point + 1;
            }
            return code_point;
        }

    }

    void string_tools::append_utf8(std::string& out, const char32_t code_point) {
        if (code_point < 0x80) {
            out.push_back(static_cast<char>(code_point));
        }
        else if (code_point < 0x800) {
            out.push_back(static_cast<char>(0xC0 | code_point >> 6));
            out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
        }
        else if (code_point < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | code_point >> 12));
            out.push_back(static_cast<char>(0x80 | (code_point >> 6 & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
        }
        else {
            out.push_back(static_cast<char>(0xF0 | code_point >> 18));
            out.push_back(static_cast<char>(0x80 | (code_point >> 12 & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code_point >> 6 & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
        }
    }

    std::string string_tools::fold_case(const std::string_view text) {
        std::string out;
        out.reserve(text.size());
        for (size_t index = 0; index < text.size();) {
            char32_t code_point = 0;
            const size_t length = decode_utf8(text, index, code_point);
            if (length == 0) {
                out.push_back(text[index]);
                index++;
            } else if (code_point <= 0x17F) {
                append_utf8(out, lower(code_point));
                index += length;
            } else {
                out.append(text.substr(index, length));
                index += length;
            }
        }
        return out;
    }

    std::string string_tools::path_text(const std::filesystem::path& path) {
        const std::u8string text = path.u8string();
        return {reinterpret_cast<const char*>(text.data()), text.size()};
    }

    std::pair<std::string, std::optional<std::string>> string_tools::split_option(const std::string_view argument) {
        const size_t equals = argument.find('=');
        if (equals == std::string_view::npos) {
            return {std::string(argument), std::nullopt};
        }
        return {std::string(argument.substr(0, equals)), std::string(argument.substr(equals + 1))};
    }

    bool string_tools::is_valid_utf8(const std::string_view text) {
        for (size_t index = 0; index < text.size();) {
            char32_t code_point = 0;
            const size_t length = decode_utf8(text, index, code_point);
            if (length == 0) {
                return false;
            }
            index += length;
        }
        return true;
    }
} // util
