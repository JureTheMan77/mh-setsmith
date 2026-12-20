//
// turns the command line into options, pure, no database and no threads
//

#ifndef MHFU_SET_SEARCH_ARGUMENT_PARSER_H
#define MHFU_SET_SEARCH_ARGUMENT_PARSER_H
#include <optional>
#include <string>
#include <vector>

#include "options.h"
// parse throws it, so whoever calls parse has to be able to catch it
#include "usage_error.h"

namespace cli {
    class argument_parser {
    public:
        static std::string usage_text();

        /**
         * the database file comes from --db, otherwise from the environment value, otherwise it is the default file
         * the environment is read by the caller, so that parsing stays pure and testable
         * returns nothing when help was asked for, throws usage_error on a bad argument
         */
        static std::optional<options> parse(const std::vector<std::string>& arguments, const std::string& database_from_environment);
    };
} // cli

#endif //MHFU_SET_SEARCH_ARGUMENT_PARSER_H
