find_package(Threads REQUIRED)

# writing the database file, apart so that the tests can link it
add_library(mhfu_ass_db_output STATIC
        sql/database.cpp
        sql/database.h)
target_include_directories(mhfu_ass_db_output PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_ass_db_output PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_ass_db_output PUBLIC mhfu_common)
target_compile_features(mhfu_ass_db_output PUBLIC cxx_std_26)

# runs code of the game, the results must be the same on every system
add_library(mhfu_allegrex STATIC
        allegrex/exact_math.cpp
        allegrex/exact_math.h
        allegrex/machine.cpp
        allegrex/machine.h
        allegrex/vector_unit.cpp
        allegrex/vector_unit.h)
target_include_directories(mhfu_allegrex PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_allegrex PRIVATE -Wall -Wextra -ffp-contract=off)
target_compile_features(mhfu_allegrex PUBLIC cxx_std_26)

add_executable(mhfu_allegrex_tests tests/allegrex_tests.cpp)
target_compile_options(mhfu_allegrex_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_allegrex_tests PRIVATE mhfu_allegrex)
add_test(NAME mhfu_allegrex_tests COMMAND mhfu_allegrex_tests)

# reading the game and building the model, apart so that the tests can build a model from made up game data
add_library(mhfu_ass_db_model STATIC
        util/bytes.cpp
        iso/iso_error.cpp
        iso/iso_image.cpp
        iso/data_bin.cpp
        iso/text_archive.cpp
        game/armor_upgrade.cpp
        game/attack_contacts.cpp
        game/body_reader.cpp
        game/break_reader.cpp
        game/carve_reader.cpp
        game/chance_list.cpp
        game/creature_reader.cpp
        game/map_reader.cpp
        game/combination_reader.cpp
        game/description_reader.cpp
        game/clear_bits.cpp
        game/event_quests.cpp
        game/farm_reader.cpp
        game/felyne_shop.cpp
        game/gift_reader.cpp
        game/hit_reach.cpp
        game/hunter_moves.cpp
        game/item_record.cpp
        game/job_runner.cpp
        game/kitchen_reader.cpp
        game/loaded_module.cpp
        game/area_ground.cpp
        game/monster_attacks.cpp
        game/monster_fight.cpp
        game/monster_files.cpp
        game/monster_motion.cpp
        game/monster_program.cpp
        game/monster_quests.cpp
        game/monster_reader.cpp
        game/monster_state_reader.cpp
        game/pose_reader.cpp
        game/progress_reader.cpp
        game/nest_reader.cpp
        game/program_memory.cpp
        game/quest_content.cpp
        game/quest_file.cpp
        game/quest_card.cpp
        game/quest_sheet.cpp
        game/route_chain.cpp
        game/route_chances.cpp
        game/route_reader.cpp
        game/route_summary.cpp
        game/script_watch.cpp
        game/shop_reader.cpp
        game/shot_reader.cpp
        game/skeleton_reader.cpp
        game/sleep_orders.cpp
        game/song_reader.cpp
        game/trenya_reader.cpp
        game/veggie_reader.cpp
        game/weighted_list.cpp
        game/animation_reader.cpp
        game/move_list.cpp
        game/move_reader.cpp
        game/icon_sheet.cpp
        game/save_keys.cpp
        game/weapon_draw.cpp
        game/weapon_properties.cpp
        game/game_reader.cpp
        model/guide_tables.cpp
        model/model.cpp)
target_include_directories(mhfu_ass_db_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_ass_db_model PRIVATE -Wall -Wextra -ffp-contract=off)
target_link_libraries(mhfu_ass_db_model PUBLIC mhfu_common mhfu_allegrex)
target_compile_features(mhfu_ass_db_model PUBLIC cxx_std_26)

add_executable(mhfu_attack_contacts_tests tests/attack_contacts_tests.cpp)
target_compile_options(mhfu_attack_contacts_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_attack_contacts_tests PRIVATE mhfu_ass_db_model)
add_test(NAME mhfu_attack_contacts_tests COMMAND mhfu_attack_contacts_tests)

# the game's own code moves the monsters, so this one needs the ISO and the game data for the tests, it skips itself without them
add_executable(mhfu_monster_fight_tests tests/monster_fight_tests.cpp)
target_include_directories(mhfu_monster_fight_tests PRIVATE ${PROJECT_SOURCE_DIR}/set-search/tests)
target_compile_options(mhfu_monster_fight_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_monster_fight_tests PRIVATE mhfu_ass_db_model Threads::Threads)
add_test(NAME mhfu_monster_fight_tests COMMAND mhfu_monster_fight_tests)
set_tests_properties(mhfu_monster_fight_tests PROPERTIES FIXTURES_REQUIRED game_data ENVIRONMENT SETSMITH_DB=${GAME_DATA_FOR_TESTS} SKIP_RETURN_CODE 77)

add_executable(mhfu_hit_reach_tests tests/hit_reach_tests.cpp)
target_compile_options(mhfu_hit_reach_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_hit_reach_tests PRIVATE mhfu_ass_db_model)
add_test(NAME mhfu_hit_reach_tests COMMAND mhfu_hit_reach_tests)
set_tests_properties(mhfu_hit_reach_tests PROPERTIES SKIP_RETURN_CODE 77)

add_executable(mhfu_guide_tests tests/guide_tests.cpp)
target_compile_options(mhfu_guide_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_guide_tests PRIVATE mhfu_ass_db_model)
add_test(NAME mhfu_guide_tests COMMAND mhfu_guide_tests)
set_tests_properties(mhfu_guide_tests PROPERTIES SKIP_RETURN_CODE 77)

add_executable(mhfu_nest_tests tests/nest_tests.cpp)
target_compile_options(mhfu_nest_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_nest_tests PRIVATE mhfu_ass_db_model)
add_test(NAME mhfu_nest_tests COMMAND mhfu_nest_tests)
set_tests_properties(mhfu_nest_tests PROPERTIES SKIP_RETURN_CODE 77)

add_executable(mhfu_route_tests tests/route_tests.cpp)
target_compile_options(mhfu_route_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_route_tests PRIVATE mhfu_ass_db_model)
add_test(NAME mhfu_route_tests COMMAND mhfu_route_tests)
set_tests_properties(mhfu_route_tests PROPERTIES SKIP_RETURN_CODE 77)

# reading the game and writing the database in one call, with the schema built in, for both programs
add_library(mhfu_import STATIC
        import/import_game.h
        import/importer.cpp
        import/importer.h
        import/line_stream.cpp
        import/line_stream.h
        import/monster_fights.cpp
        import/monster_fights.h
        sql/statements.cpp
        sql/statements.h)
target_include_directories(mhfu_import PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_import PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_import PUBLIC mhfu_common mhfu_ass_db_model mhfu_ass_db_output)
target_compile_features(mhfu_import PUBLIC cxx_std_26)

add_executable(mhfu_later_fights_tests tests/later_fights_tests.cpp)
target_compile_options(mhfu_later_fights_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_later_fights_tests PRIVATE mhfu_import)
add_test(NAME mhfu_later_fights_tests COMMAND mhfu_later_fights_tests)
set_tests_properties(mhfu_later_fights_tests PROPERTIES FIXTURES_REQUIRED game_data ENVIRONMENT SETSMITH_DB=${GAME_DATA_FOR_TESTS} SKIP_RETURN_CODE 77)

add_executable(setsmith-import main.cpp)
if (WIN32)
    # paths with any letters in the arguments and the environment
    target_sources(setsmith-import PRIVATE ${PROJECT_SOURCE_DIR}/common/utf8.rc)
endif ()

# the ISO is looked for beside the project, so the path must not depend on the working directory
target_compile_definitions(setsmith-import PRIVATE
        MHFU_PROJECT_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(setsmith-import PRIVATE -Wall -Wextra)
target_link_libraries(setsmith-import PRIVATE mhfu_import)
