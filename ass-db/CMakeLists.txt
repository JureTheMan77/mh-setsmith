# writing the database file, apart so that the tests can link it
add_library(mhfu_ass_db_output STATIC
        sql/database.cpp
        sql/database.h)
target_include_directories(mhfu_ass_db_output PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_ass_db_output PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_ass_db_output PUBLIC mhfu_common)
target_compile_features(mhfu_ass_db_output PUBLIC cxx_std_26)

# reading the game and building the model, apart so that the tests can build a model from made up game data
add_library(mhfu_ass_db_model STATIC
        util/bytes.cpp
        iso/iso_error.cpp
        iso/iso_image.cpp
        iso/data_bin.cpp
        iso/text_archive.cpp
        game/armor_upgrade.cpp
        game/body_reader.cpp
        game/combination_reader.cpp
        game/description_reader.cpp
        game/felyne_shop.cpp
        game/loaded_module.cpp
        game/monster_reader.cpp
        game/quest_file.cpp
        game/shot_reader.cpp
        game/skeleton_reader.cpp
        game/song_reader.cpp
        game/animation_reader.cpp
        game/move_list.cpp
        game/move_reader.cpp
        game/icon_sheet.cpp
        game/save_keys.cpp
        game/weapon_draw.cpp
        game/weapon_properties.cpp
        game/game_reader.cpp
        model/model.cpp)
target_include_directories(mhfu_ass_db_model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_ass_db_model PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_ass_db_model PUBLIC mhfu_common)
target_compile_features(mhfu_ass_db_model PUBLIC cxx_std_26)

# reading the game and writing the database in one call, with the schema built in, for both programs
add_library(mhfu_import STATIC
        import/import_game.h
        import/importer.cpp
        import/importer.h
        import/line_stream.cpp
        import/line_stream.h
        sql/statements.cpp
        sql/statements.h)
target_include_directories(mhfu_import PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_import PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_import PUBLIC mhfu_common mhfu_ass_db_model mhfu_ass_db_output)
target_compile_features(mhfu_import PUBLIC cxx_std_26)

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
