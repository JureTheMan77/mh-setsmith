# the window program, built only when CMake finds Qt 6 Widgets
set(CMAKE_AUTOMOC ON)

# everything but the entry point, so that the tests drive the same window
add_library(setsmith_window STATIC
        app_files.cpp
        app_files.h
        background_run.h
        bowgun_attachment_boxes.cpp
        bowgun_attachment_boxes.h
        chain_places.cpp
        chain_places.h
        checked_list.cpp
        checked_list.h
        colour_refresh.cpp
        colour_refresh.h
        condition_diagram.cpp
        group_label.cpp
        group_label.h
        condition_diagram.h
        contrast_style.cpp
        contrast_style.h
        count_box.cpp
        count_box.h
        desktop_palette.cpp
        desktop_palette.h
        details_text.cpp
        details_text.h
        edit_label.cpp
        edit_label.h
        elided_label.cpp
        elided_label.h
        diagram_layout.cpp
        diagram_layout.h
        diagram_place.h
        empty_state.cpp
        empty_state.h
        flow_layout.cpp
        flow_layout.h
        have_label.cpp
        have_label.h
        money_label.cpp
        money_label.h
        monster_state.cpp
        monster_state.h
        name_length.cpp
        name_length.h
        history_button.cpp
        history_button.h
        history_buttons.cpp
        history_buttons.h
        history_direction.h
        icons.cpp
        game_icons.cpp
        skill_icons.cpp
        skill_icons.h
        slot_row.cpp
        sharpness_bar.cpp
        weapon_facts.cpp
        weapon_facts.h
        weapon_delegate.cpp
        weapon_delegate.h
        weapon_dialog.cpp
        weapon_dialog.h
        weapon_filter.cpp
        weapon_filter.h
        weapon_table_model.cpp
        weapon_table_model.h
        sharpness_bar.h
        sharpness_drawing.cpp
        sharpness_drawing.h
        note_drawing.cpp
        note_drawing.h
        notes_label.cpp
        notes_label.h
        song_words.cpp
        song_words.h
        icons.h
        game_icons.h
        skills_state.h
        slot_row.h
        snapshot_command.h
        tinted_label.cpp
        tinted_label.h
        fight_control.cpp
        fight_control.h
        fight_grid.cpp
        fight_grid.h
        fight_outcome.h
        fight_runner.cpp
        fight_runner.h
        fight_strip.cpp
        fight_strip.h
        fight_view.h
        fight_words.cpp
        fight_words.h
        monster_tile.cpp
        monster_tile.h
        iso_file.cpp
        iso_file.h
        info_card.cpp
        info_card.h
        import_runner.cpp
        import_runner.h
        main_window.cpp
        main_window.h
        notice_bar.cpp
        notice_bar.h
        notice_colours.cpp
        notice_colours.h
        notice_kind.h
        notices/limits_line.cpp
        notices/limits_line.h
        notices/progress_line.cpp
        notices/progress_line.h
        notices/text_of.cpp
        notices/text_of.h
        program_icon.cpp
        program_icon.h
        reason_line.cpp
        reason_line.h
        recolourable.h
        name_picker.cpp
        name_picker.h
        weapon_section.cpp
        weapon_section.h
        weapon_title.cpp
        weapon_title.h
        weapon_tree_view.cpp
        weapon_tree_view.h
        weapon_ways_table.cpp
        weapon_ways_table.h
        exclusion_kind.h
        exclusion_list.cpp
        exclusion_list.h
        exclusion_picker.cpp
        exclusion_picker.h
        extra_row.cpp
        extra_row.h
        extra_row_delegate.cpp
        extra_row_delegate.h
        extra_runner.cpp
        extra_runner.h
        extra_sets_panel.cpp
        extra_sets_panel.h
        extra_sets_queue.cpp
        extra_sets_queue.h
        felyne_looks.cpp
        felyne_looks.h
        card_context.h
        card_grid.cpp
        card_grid.h
        extra_skills_page.cpp
        extra_skills_page.h
        leave_out_page.cpp
        leave_out_page.h
        long_name_box.cpp
        long_name_box.h
        owned_add_dialog.cpp
        owned_add_dialog.h
        owned_delegate.cpp
        owned_delegate.h
        owned_item.h
        owned_kind.h
        owned_list_view.cpp
        owned_list_view.h
        owned_model.cpp
        owned_model.h
        amount_box.cpp
        amount_box.h
        card_colours.cpp
        card_column.cpp
        card_column.h
        chance_group.h
        column_pair.cpp
        column_pair.h
        card_colours.h
        card_parts.cpp
        card_parts.h
        card_set.h
        cost_section.cpp
        cost_section.h
        cost_table.cpp
        cost_table.h
        cost_text.cpp
        cost_text.h
        fitted_scroll_area.cpp
        fitted_scroll_area.h
        bowgun_panel.cpp
        bowgun_panel.h
        floating_ground.cpp
        floating_ground.h
        hunter_kind.h
        damage_tip.cpp
        named_item.cpp
        song_tip.cpp
        damage_words.cpp
        damage_words.h
        damage_worker.cpp
        damage_worker.h
        damage_tip.h
        song_tip.h
        part_words.cpp
        part_words.h
        pinned_head.cpp
        pinned_head.h
        plain_tip.cpp
        plain_tip.h
        key_cap.cpp
        key_cap.h
        tip_button.cpp
        tip_button.h
        tip_window.cpp
        tip_window.h
        gear_stats.cpp
        gear_stats.h
        thing_look.cpp
        thing_look.h
        thing_tip.cpp
        thing_tip.h
        window_tips.cpp
        window_tips.h
        shown_gear.cpp
        shown_gear.h
        material_item.cpp
        material_item.h
        meal_chart.cpp
        meal_chart.h
        kitchen_sheets.cpp
        kitchen_sheets.h
        sheet_source.h
        sheet_tip.cpp
        sheet_tip.h
        shown_sheet.cpp
        shown_sheet.h
        target_mark.h
        creature_details.cpp
        creature_details.h
        creature_words.cpp
        creature_words.h
        gear_details.cpp
        gear_details.h
        item_details.cpp
        item_details.h
        condition_line.h
        detail_choice.cpp
        detail_choice.h
        vendor_choices.h
        vendor_details.cpp
        vendor_details.h
        vendor_words.cpp
        vendor_words.h
        link_table.cpp
        link_table.h
        link_table_delegate.cpp
        link_table_delegate.h
        even_blocks.cpp
        even_blocks.h
        link_table_model.cpp
        link_table_model.h
        sort_key.h
        table_kind.h
        table_order.cpp
        table_order.h
        gather_column.h
        map_mark.h
        map_route.h
        spread.cpp
        spread.h
        zone_details.cpp
        zone_details.h
        zone_places.cpp
        zone_places.h
        zone_map.cpp
        zone_map.h
        zoomed_widget.cpp
        zoomed_widget.h
        zone_words.cpp
        zone_view.h
        zone_words.h
        quest_card.cpp
        quest_card.h
        quest_details.cpp
        quest_details.h
        rank_words.cpp
        rank_words.h
        reference_data.h
        reference_link.cpp
        reference_link.h
        reference_list_model.cpp
        reference_list_model.h
        reference_list_view.cpp
        reference_list_view.h
        reference_page.cpp
        reference_page.h
        reference_opener.cpp
        reference_opener.h
        reference_panel.cpp
        reference_panel.h
        reference_row_delegate.cpp
        reference_row_delegate.h
        reference_thing.cpp
        reference_thing.h
        route_arrow.cpp
        route_arrow.h
        route_chain_view.cpp
        route_chain_view.h
        route_drawing.cpp
        route_drawing.h
        source_words.cpp
        source_words.h
        sourced_details.cpp
        sourced_details.h
        table_cell.h
        weapon_family.cpp
        weapon_family.h
        mapped_details.cpp
        mapped_details.h
        thing_details.cpp
        thing_details.h
        owned_page.cpp
        owned_page.h
        owned_state.cpp
        owned_state.h
        goal_state.cpp
        goal_state.h
        saved_search_state.cpp
        saved_search_state.h
        saved_searches_page.cpp
        saved_searches_page.h
        saved_page.cpp
        saved_page.h
        saved_sets_page.cpp
        saved_sets_page.h
        rarity_colors.cpp
        ratio_label.cpp
        rarity_colors.h
        ratio_label.h
        results_view.cpp
        results_view.h
        search_card.cpp
        search_card.h
        search_form.cpp
        search_form.h
        search_runner.cpp
        search_runner.h
        set_card.cpp
        set_card.h
        set_body.cpp
        set_body.h
        missing_body.cpp
        missing_body.h
        missing_parts.cpp
        missing_parts.h
        goal_name_row.cpp
        goal_name_row.h
        found_card.cpp
        found_card.h
        missing_card.cpp
        missing_card.h
        goal_card.cpp
        goal_card.h
        way_words.cpp
        way_words.h
        window_texts.cpp
        window_texts.h)

# lrelease before Qt 6.12 has to be told that the texts have ids, a later one warns about it
set(texts_have_ids)
if (Qt6_VERSION VERSION_LESS 6.12)
    set(texts_have_ids -idbased)
endif ()
# builds texts to the file #embed takes them from, and lets source embed it
function(embed_texts target source texts name)
    set(built ${CMAKE_CURRENT_BINARY_DIR}/texts/${name}.qm)
    add_custom_command(OUTPUT ${built} COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/texts
                       COMMAND ${SETSMITH_LRELEASE} -silent ${texts_have_ids} ${CMAKE_CURRENT_SOURCE_DIR}/${texts} -qm ${built}
                       DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${texts} VERBATIM)
    target_sources(${target} PRIVATE ${built})
    set_property(SOURCE ${source} APPEND PROPERTY OBJECT_DEPENDS ${built})
    set_property(SOURCE ${source} APPEND PROPERTY COMPILE_OPTIONS --embed-dir=${CMAKE_CURRENT_BINARY_DIR}/texts)
endfunction()
embed_texts(setsmith_window window_texts.cpp texts/setsmith_en.ts setsmith_en)
target_include_directories(setsmith_window PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# the window code writes Q_SIGNALS, Q_SLOTS and Q_EMIT, the plain names stay free for other code
target_compile_definitions(setsmith_window PUBLIC QT_NO_KEYWORDS)
target_compile_options(setsmith_window PRIVATE -Wall -Wextra)
target_compile_features(setsmith_window PUBLIC cxx_std_26)
# only import_runner.cpp and fight_runner.cpp run the importer
target_link_libraries(setsmith_window PUBLIC mhfu_app Qt6::Widgets Qt6::Concurrent PRIVATE mhfu_import)
# Qt gives the code that uses it -fPIC; with LTO, GCC makes that code when it links, so the link gets -fPIC too,
# or a program that is not PIE, or is built with -fPIE, copies Qt's data (copy relocations) and crashes as it starts
if (NOT WIN32)
    target_link_options(setsmith_window INTERFACE -fPIC)
endif ()

add_executable(setsmith main.cpp)
target_compile_options(setsmith PRIVATE -Wall -Wextra)
target_compile_definitions(setsmith PRIVATE SETSMITH_VERSION="${PROJECT_VERSION}")
target_link_libraries(setsmith PRIVATE setsmith_window)
if (WIN32)
    # the icon in Explorer, messages of the system in UTF-8, and no console window beside the window
    target_sources(setsmith PRIVATE setsmith.rc ${PROJECT_SOURCE_DIR}/common/utf8.rc)
    set_target_properties(setsmith PROPERTIES WIN32_EXECUTABLE ON)
endif ()

# the window tests without game data
add_executable(setsmith_gui_tests tests/gui_tests.cpp tests/test_support.h)
target_compile_options(setsmith_gui_tests PRIVATE -Wall -Wextra ${TEST_OPTIMIZATION})
target_link_libraries(setsmith_gui_tests PRIVATE setsmith_window mhfu_test_support Qt6::Test)
embed_texts(setsmith_gui_tests tests/gui_tests.cpp tests/other_texts.ts other_texts)
add_test(NAME setsmith_gui_tests COMMAND setsmith_gui_tests)
set_tests_properties(setsmith_gui_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen ENVIRONMENT_MODIFICATION SETSMITH_DB=unset:)

# the window tests on the game data ctest builds from the ISO, skipped with 77 without it
add_executable(setsmith_gui_game_tests tests/gui_game_tests.cpp tests/quick_fights.h tests/quick_import.h tests/test_support.h)
target_compile_options(setsmith_gui_game_tests PRIVATE -Wall -Wextra ${TEST_OPTIMIZATION})
target_link_libraries(setsmith_gui_game_tests PRIVATE setsmith_window mhfu_test_support mhfu_import Qt6::Test)
# by far the longest test, so ctest -j runs its parts side by side
set(GUI_GAME_TEST_PARTS 8)
foreach (part RANGE 1 ${GUI_GAME_TEST_PARTS})
    add_test(NAME setsmith_gui_game_tests_${part} COMMAND setsmith_gui_game_tests --part ${part}/${GUI_GAME_TEST_PARTS})
    set_tests_properties(setsmith_gui_game_tests_${part} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;SETSMITH_DB=${GAME_DATA_FOR_TESTS}"
                         FIXTURES_REQUIRED game_data SKIP_RETURN_CODE 77)
endforeach ()

if (WIN32)
    # the code page of setsmith
    target_sources(setsmith_gui_tests PRIVATE ${PROJECT_SOURCE_DIR}/common/utf8.rc)
    target_sources(setsmith_gui_game_tests PRIVATE ${PROJECT_SOURCE_DIR}/common/utf8.rc)
endif ()

# with LTO, MinGW's ld takes the implicit destructor of a class with two bases for defined twice when a test and the
# class's moc file both have it
# without LTO, ld takes an inline function that the library has with LTO for defined twice, and a test file has more
# sections than an object file of Windows holds without -mbig-obj
if (MINGW)
    set_target_properties(setsmith_gui_tests setsmith_gui_game_tests PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
    foreach (tests setsmith_gui_tests setsmith_gui_game_tests)
        target_compile_options(${tests} PRIVATE -Wa,-mbig-obj)
        target_link_options(${tests} PRIVATE -Wl,--allow-multiple-definition)
    endforeach ()
endif ()

# pictures to look at, run by hand with SETSMITH_DB and SETSMITH_PICTURES, not a ctest entry
add_executable(setsmith_pictures tests/pictures.cpp tests/quick_fights.h tests/quick_import.h tests/test_support.h)
target_compile_options(setsmith_pictures PRIVATE -Wall -Wextra ${TEST_OPTIMIZATION})
target_link_libraries(setsmith_pictures PRIVATE setsmith_window mhfu_test_support mhfu_import Qt6::Test)
