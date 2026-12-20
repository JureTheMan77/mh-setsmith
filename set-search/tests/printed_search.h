//
// the search as the command line runs it, the found sets and the work go to the standard output
//

#ifndef MHFU_SET_SEARCH_TESTS_PRINTED_SEARCH_H
#define MHFU_SET_SEARCH_TESTS_PRINTED_SEARCH_H
#include <iostream>

#include "data_structures/game_data.h"
#include "search_logic/console_listener.h"
#include "search_logic/search.h"
#include "search_logic/search_request.h"
#include "search_logic/search_result.h"

namespace tests {
    inline search_logic::search_result printed_search(const data_structures::game_data& data, const search_logic::search_request& request, const unsigned int workers) {
        search_logic::console_listener listener(std::cout);
        return search_logic::search::find_solutions(data, request, workers, listener);
    }
} // tests

#endif //MHFU_SET_SEARCH_TESTS_PRINTED_SEARCH_H
