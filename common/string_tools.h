//
// String helpers both programs need. Created by jure on 21. 02. 26.
//

#ifndef MHFU_STRING_TOOLS_H
#define MHFU_STRING_TOOLS_H
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace util {
    class string_tools {
    public:
        // the database collation ignores case, so comparing names in C++ has to ignore it too
        static std::string to_lower_ascii(const std::string& value);
        static std::string trim(const std::string& value);
        // "Defense +20" gives 20 and "Health -30" gives -30, because the database holds the amount only in the name
        static std::optional<int> trailing_signed_number(const std::string& text);
        // a string literal for SQLite, a quote is doubled and a backslash stays as it is
        static std::string sql_literal(const std::string& value);
        // lower case of UTF-8 text for ASCII, Latin-1 and Latin Extended-A letters, the rest passes unchanged
        [[nodiscard]] static std::string fold_case(std::string_view text);
        // well formed UTF-8: no truncated or overlong sequence, no surrogate, nothing past U+10FFFF
        [[nodiscard]] static bool is_valid_utf8(std::string_view text);
        // one to four bytes, the caller passes a code point that is no surrogate and not past U+10FFFF
        static void append_utf8(std::string& out, char32_t code_point);
        // a path as UTF-8 text for messages and for SQLite, also on Windows
        [[nodiscard]] static std::string path_text(const std::filesystem::path& path);
        // "--db=x" gives "--db" and "x", "--db" gives "--db" and no value
        [[nodiscard]] static std::pair<std::string, std::optional<std::string>> split_option(std::string_view argument);
    };
} // util

#endif //MHFU_STRING_TOOLS_H
