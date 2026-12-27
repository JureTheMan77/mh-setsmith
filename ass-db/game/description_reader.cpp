#include "description_reader.h"

#include <cctype>
#include <format>
#include <stdexcept>

#include "common/string_tools.h"

namespace {
    // ~C and the number of a colour
    constexpr std::size_t code_length = 4;
}

std::string game::plain_description(const std::string& text) {
    std::string out;
    for (std::size_t at = 0; at < text.size(); at++) {
        const char one = text.at(at);
        if (one == '~') {
            if (at + code_length > text.size() || text.at(at + 1) != 'C') {
                throw std::runtime_error("The description " + text + " holds more than text and colours");
            }
            at += code_length - 1;
        }
        else if (std::isspace(static_cast<unsigned char>(one)) == 0) {
            out += one;
        }
        // a word cut at its hyphen goes on
        else if (!out.empty() && out.back() != ' ' && !(one == '\n' && out.back() == '-')) {
            out += ' ';
        }
    }
    out = util::string_tools::trim(out);
    return out == "Dummy" || out == "none" ? std::string() : out;
}

std::vector<std::string> game::gear_descriptions(const loaded_module& eboot, const std::uint32_t table, const std::vector<std::string>& texts, const std::size_t count) {
    std::vector<std::string> out;
    for (std::size_t index = 0; index < count; index++) {
        const auto text = static_cast<std::size_t>(eboot.u16(table + 2 * static_cast<std::uint32_t>(index)));
        if (text >= texts.size()) {
            throw std::runtime_error(std::format("Gear {} has the description {} of {}", index, text, texts.size()));
        }
        out.push_back(plain_description(texts.at(text)));
    }
    return out;
}
