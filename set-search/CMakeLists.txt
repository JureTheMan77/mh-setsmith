set(CMAKE_THREAD_PREFER_PTHREAD TRUE)
set(THREADS_PREFER_PTHREAD_FLAG TRUE)
find_package(Threads REQUIRED)

# everything except the entry point, so that the tests can link against the same code
add_library(mhfu_core STATIC
        cli/argument_parser.cpp
        cli/argument_parser.h
        cli/options.cpp
        cli/options.h
        cli/usage_error.h
        data_structures/armor_costs.cpp
        data_structures/decoration_costs.cpp
        data_structures/armor_costs.h
        data_structures/armor_piece.cpp
        data_structures/armor_piece.h
        data_structures/armor_piece_record.h
        data_structures/armor_piece_type.cpp
        data_structures/armor_piece_type.h
        data_structures/armor_set.cpp
        data_structures/armor_price.h
        data_structures/armor_set.h
        data_structures/armor_set_cost.h
        data_structures/armor_upgrade.h
        data_structures/armor_upgrade_step.h
        data_structures/bowgun_attachment.h
        data_structures/bowgun_refit.cpp
        data_structures/bowgun_refit.h
        data_structures/bowgun_refit_action.h
        data_structures/bowgun_refit_cost.h
        data_structures/bowgun_refit_step.h
        data_structures/bowgun_state.h
        data_structures/decoration.h
        data_structures/felyne_quest.h
        data_structures/game_data.cpp
        data_structures/recipe_book.cpp
        data_structures/game_data.h
        data_structures/skill_names.h
        data_structures/skill_threshold.h
        data_structures/skill_with_thresholds.h
        data_structures/material_amount.h
        data_structures/material_totals.h
        data_structures/piece_choice.h
        data_structures/piece_cost.h
        data_structures/step_kind.h
        data_structures/weapon.h
        data_structures/weapon_class.h
        data_structures/weapon_cost.h
        data_structures/weapon_draw.h
        data_structures/weapon_step.h
        data_structures/weapon_tree.cpp
        data_structures/weapon_tree.h
        db/commands.cpp
        db/commands.h
        db/controller.cpp
        db/controller.h
        search_logic/branch_search.h
        search_logic/completion_front.cpp
        search_logic/completion_front.h
        search_logic/condition_branches.cpp
        search_logic/condition_branches.h
        search_logic/decoration_combo.h
        search_logic/defence_ranking.h
        search_logic/hunter_class.h
        search_logic/hunter_sex.h
        search_logic/partial_set.h
        search_logic/piece_group.h
        search_logic/piece_pool.cpp
        search_logic/piece_pool.h
        search_logic/piece_profile.h
        search_logic/piece_range.h
        search_logic/search.cpp
        search_logic/search.h
        search_logic/exclusion_filter.cpp
        search_logic/search_bounds.cpp
        search_logic/search_bounds.h
        search_logic/search_context.h
        search_logic/result_text.cpp
        search_logic/result_text.h
        search_logic/search_result.h
        search_logic/search_listener.h
        search_logic/search_request.h
        search_logic/console_listener.cpp
        search_logic/console_listener.h
        search_logic/search_rules.cpp
        search_logic/search_rules.h
        search_logic/search_tables.h
        search_logic/solution_store.cpp
        search_logic/solution_store.h
        search_logic/stop_signal.cpp
        search_logic/stop_signal.h
        search_logic/stat_altering_skills.h
        search_logic/threshold_group.h
        search_logic/work_unit.h
)

target_include_directories(mhfu_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_core PRIVATE -Wall -Wextra)
target_compile_features(mhfu_core PUBLIC cxx_std_26)
target_link_libraries(mhfu_core PUBLIC mhfu_common PRIVATE Threads::Threads)

add_executable(setsmith-search main.cpp)
if (WIN32)
    # paths with any letters in the arguments and the environment
    target_sources(setsmith-search PRIVATE ${PROJECT_SOURCE_DIR}/common/utf8.rc)
endif ()
target_compile_options(setsmith-search PRIVATE -Wall -Wextra)
target_link_libraries(setsmith-search PRIVATE mhfu_core)

# the tests touch no database, they only exercise the pure rules and the data structures
add_executable(mhfu_tests tests/tests.cpp)
target_compile_options(mhfu_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_tests PRIVATE mhfu_core mhfu_import SQLite3::SQLite3 Threads::Threads)
add_test(NAME mhfu_tests COMMAND mhfu_tests)

# sets that are known to work in the game, so this one does need the database
# it skips itself when SETSMITH_DB is not set or names no file
add_executable(mhfu_known_sets tests/known_sets.cpp)
target_compile_options(mhfu_known_sets PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_known_sets PRIVATE mhfu_core)
add_test(NAME mhfu_known_sets COMMAND mhfu_known_sets)
set_tests_properties(mhfu_known_sets PROPERTIES FIXTURES_REQUIRED game_data ENVIRONMENT SETSMITH_DB=${GAME_DATA_FOR_TESTS} SKIP_RETURN_CODE 77)

# what the import reads for the damage against a monster
add_executable(mhfu_fight_data tests/fight_data.cpp)
target_compile_options(mhfu_fight_data PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_fight_data PRIVATE mhfu_core mhfu_import)
add_test(NAME mhfu_fight_data COMMAND mhfu_fight_data)
set_tests_properties(mhfu_fight_data PROPERTIES FIXTURES_REQUIRED game_data ENVIRONMENT SETSMITH_DB=${GAME_DATA_FOR_TESTS} SKIP_RETURN_CODE 77)

# the command line program refuses both signs of one skill, skips itself like mhfu_known_sets
add_test(NAME setsmith_search_both_signs COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:setsmith-search> -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/both_signs.cmake)
set_tests_properties(setsmith_search_both_signs PROPERTIES SKIP_REGULAR_EXPRESSION "SKIPPED" FIXTURES_REQUIRED game_data ENVIRONMENT SETSMITH_DB=${GAME_DATA_FOR_TESTS})
