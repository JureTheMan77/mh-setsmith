# what the window program needs and can be checked without a window
add_library(mhfu_app STATIC
        damage/added_shots.cpp
        damage/added_shots.h
        damage/aim_book.cpp
        damage/aim_book.h
        damage/aim_search.cpp
        damage/aim_search.h
        damage/aim_ways.cpp
        damage/aim_ways.h
        damage/shot_rules.h
        damage/aimed_hits.h
        damage/ammo.h
        damage/arrow.h
        damage/attack_answer.cpp
        damage/attack_answer.h
        damage/attack_contact.h
        damage/attacker.h
        damage/best_cycle.cpp
        damage/best_cycle.h
        damage/best_shares.cpp
        damage/best_shares.h
        damage/blade_bar.h
        damage/blade_chain.cpp
        damage/blade_chain.h
        damage/blade_fight.cpp
        damage/blade_minutes.cpp
        damage/blade_fight.h
        damage/blade_plans.cpp
        damage/blade_plans.h
        damage/blade_search.cpp
        damage/blade_search.h
        damage/blade_rates.cpp
        damage/blade_rates.h
        damage/blade_steps.cpp
        damage/blade_steps.h
        damage/blade_wear.cpp
        damage/blade_wear.h
        damage/blast.h
        damage/bomb_flight.h
        damage/bomb_landing.cpp
        damage/bomb_landing.h
        damage/body_part.cpp
        damage/body_part.h
        damage/body_motion.h
        damage/body_sphere.h
        damage/body_stance.h
        damage/bow_shots.cpp
        damage/bow_shots.h
        damage/bowgun_shots.cpp
        damage/bowgun_shots.h
        damage/chain.h
        damage/chosen_shares.h
        damage/class_factor.h
        damage/class_plan.cpp
        damage/class_plan.h
        damage/damage_part.h
        damage/damage_parts.cpp
        damage/damage_parts.h
        damage/damage_result.h
        damage/damage_source.h
        damage/damage_split.h
        damage/dual_blades_plan.cpp
        damage/dual_blades_plan.h
        damage/course_result.h
        damage/dose_rate.h
        damage/fight_course.cpp
        damage/fight_course.h
        damage/fight_phase.h
        damage/fight_plan.h
        damage/fight_rows.cpp
        damage/fight_rows.h
        damage/fired_shots.h
        damage/flight.h
        damage/flight_drift.h
        damage/flight_kind.h
        damage/flying_shot.cpp
        damage/flying_shot.h
        damage/five_minutes.cpp
        damage/five_minutes.h
        damage/gauge_mix.cpp
        damage/gauge_mix.h
        damage/gunlance_plan.cpp
        damage/gunlance_plan.h
        damage/hit.cpp
        damage/low_health.cpp
        damage/hit.h
        damage/hit_kind.h
        damage/hunt_rank.h
        damage/long_sword_plan.cpp
        damage/long_sword_plan.h
        damage/lost_time.h
        damage/hit_run.h
        damage/mixed_fight.cpp
        damage/mixed_fight.h
        damage/monster_list.cpp
        damage/monster_list.h
        damage/monster_poison.h
        damage/monster_rage.h
        damage/monster_status.h
        damage/option_rates.h
        damage/shooter.cpp
        damage/shooter.h
        damage/status_counter.cpp
        damage/status_counter.h
        damage/status_kind.h
        damage/strongest_hit.cpp
        damage/strongest_hit.h
        damage/move_book.cpp
        damage/move_book.h
        damage/move_edge.h
        damage/move_hit.h
        damage/move_next.h
        damage/named_moves.cpp
        damage/named_moves.h
        damage/point.h
        damage/part_break.h
        damage/poison.cpp
        damage/poison.h
        damage/rank_effect.h
        damage/recital.cpp
        damage/recital.h
        damage/shell_deviation.h
        damage/shell_search.cpp
        damage/shell_search.h
        damage/shared_work.cpp
        damage/shared_work.h
        damage/shell_shape.h
        damage/shot_aim.h
        damage/shot_book.h
        damage/shot_chance.h
        damage/shot_damage.cpp
        damage/shot_damage.h
        damage/shot_flight.cpp
        damage/shot_flight.h
        damage/shot_hit.h
        damage/shot_range.h
        damage/shot_reach.cpp
        damage/shot_reach.h
        damage/song.h
        damage/song_effects.cpp
        damage/song_effects.h
        damage/song_plan.cpp
        damage/song_plan.h
        damage/stamina.cpp
        damage/stamina.h
        damage/stance.h
        damage/step_book.cpp
        damage/step_book.h
        damage/swing.h
        damage/target.h
        damage/target_choice.cpp
        damage/target_choice.h
        damage/target_part.h
        damage/usual_hits.cpp
        damage/usual_hits.h
        damage/threshold_ids.h
        damage/weapon_move.h
        damage/whetstone_stop.cpp
        damage/whetstone_stop.h
        damage/whetstone_use.h
        fights/fight_pace.h
        fights/fight_queue.cpp
        fights/fight_queue.h
        game_data_status/game_data_state.h
        game_data_status/game_data_summary.h
        game_data_status/inspect.cpp
        game_data_status/inspect.h
        notices/notice_subject.h
        notices/notice_text.h
        notices/problem.h
        notices/problem_of.cpp
        notices/problem_of.h
        reference/chance_row.h
        reference/creature_break.h
        reference/creature_gain.h
        reference/creature_page.h
        reference/creature_part.h
        reference/creature_route.cpp
        reference/creature_route.h
        reference/creature_status.h
        reference/farm_place.h
        reference/farm_row.h
        reference/felyne_skill_row.h
        reference/food_kind.h
        reference/gather_change.h
        reference/gather_point.h
        reference/gather_share.h
        reference/gather_way.h
        reference/gift_deed.h
        reference/gift_reason.h
        reference/gift_row.h
        reference/guide_rank.h
        reference/health_range.h
        reference/hit_need.h
        reference/ingredient_row.h
        reference/item_facts.h
        reference/kitchen_table.h
        reference/offer_row.h
        reference/material_source.h
        reference/material_use.h
        reference/meal_effect.h
        reference/meal_row.h
        reference/named_value.h
        reference/picture_spot.h
        reference/quest_creature.h
        reference/quest_route.h
        reference/quest_giver.h
        reference/quest_page.h
        reference/quest_reward.h
        reference/quest_sign.h
        reference/quest_target.h
        reference/quest_terms.h
        reference/quest_texts.h
        reference/quest_type.h
        reference/rank_filter.h
        reference/reference_book.cpp
        reference/reference_book.h
        reference/reference_catalog.cpp
        reference/reference_catalog.h
        reference/reference_entry.h
        reference/reference_history.cpp
        reference/reference_history.h
        reference/reference_hits.h
        reference/reference_place.h
        reference/reference_subject.h
        reference/reward_kind.h
        reference/route_nest.h
        reference/route_sleep.h
        reference/route_stay.h
        reference/route_stop.h
        reference/route_turn.h
        reference/route_way.h
        reference/zone_route.h
        reference/shop_row.h
        reference/source_way.h
        reference/supply_row.h
        reference/trenya_item.h
        reference/trenya_row.h
        reference/unlock_rule.h
        reference/veggie_spot.h
        reference/veggie_trade.h
        reference/vendor.h
        reference/vendor_book.cpp
        reference/vendor_book.h
        reference/villager.h
        reference/weak_elements.cpp
        reference/weak_elements.h
        reference/zone_creature.h
        reference/zone_page.cpp
        reference/zone_page.h
        reference/game_picture.h
        save_game/aes128.cpp
        save_game/aes128.h
        save_game/box_entry.h
        save_game/hunter_block.cpp
        save_game/hunter_block.h
        save_game/owned_from_save.cpp
        save_game/owned_from_save.h
        save_game/psp_keys.h
        save_game/save_error.h
        save_game/save_unlock.cpp
        save_game/save_unlock.h
        save_game/sha1.cpp
        save_game/sha1.h
        save_game/unlocked_save.h
        search_session/combination_book.cpp
        search_session/bowgun_upgrade.h
        search_session/cost_option.h
        search_session/cost_row.h
        search_session/material_need.h
        search_session/cost_gap.h
        search_session/set_cost.h
        search_session/set_costing.cpp
        search_session/set_costing.h
        search_session/weapon_choice.cpp
        search_session/weapon_choice.h
        search_session/attribute_name.cpp
        search_session/attribute_name.h
        search_session/attribute_value.h
        search_session/bow_coatings.h
        search_session/bow_shot.h
        search_session/bowgun_stats.h
        search_session/weapon_attribute.h
        search_session/weapon_damage.cpp
        search_session/weapon_damage.h
        search_session/weapon_in_set.cpp
        search_session/weapon_in_set.h
        search_session/weapon_sharpness.h
        search_session/weapon_shells.h
        search_session/weapon_stats.h
        search_session/weapon_values.h
        search_session/weapon_way.h
        search_session/weapon_ways.cpp
        search_session/weapon_ways.h
        search_session/weapon_words.cpp
        search_session/weapon_words.h
        search_session/weapon_tree_layout.cpp
        search_session/weapon_tree_layout.h
        search_session/weapon_tree_node.h
        search_session/combination_book.h
        search_session/decoration_placement.cpp
        search_session/decoration_placement.h
        search_session/extra_combination.h
        search_session/extra_progress.cpp
        search_session/extra_progress.h
        search_session/extra_result.h
        search_session/extra_sets.h
        search_session/find_extra.cpp
        search_session/find_extra.h
        search_session/form_choices.cpp
        search_session/goal_progress.cpp
        search_session/goal_progress.h
        search_session/form_choices.h
        search_session/live_results.cpp
        search_session/live_results.h
        search_session/ammo_clips.cpp
        search_session/ammo_clips.h
        search_session/coating_kind.h
        search_session/item_combination.h
        search_session/item_combinations.cpp
        search_session/item_combinations.h
        search_session/description_book.cpp
        search_session/description_book.h
        search_session/material_uses.h
        search_session/weapon_upgrade_recipe.h
        search_session/loaded_ammo.h
        search_session/loaded_game.cpp
        search_session/loaded_game.h
        search_session/material_entry.h
        search_session/name_group.h
        search_session/playable_songs.cpp
        search_session/playable_songs.h
        search_session/key_items.cpp
        search_session/key_items.h
        search_session/obtained_items.cpp
        search_session/obtained_items.h
        search_session/out_of_reach.cpp
        search_session/out_of_reach.h
        search_session/run_search.cpp
        search_session/run_search.h
        search_session/save_cipher_data.h
        search_session/search_session.cpp
        search_session/search_session.h
        search_session/set_overview.cpp
        search_session/set_overview.h
        search_session/gear_ref.h
        search_session/smithy_book.cpp
        search_session/smithy_book.h
        search_session/smithy_recipe.h
        search_session/skill_group.h
        search_session/skill_groups.cpp
        search_session/skill_groups.h
        search_session/skill_look.cpp
        search_session/skill_look.h
        search_session/stoppable_listener.cpp
        search_session/stoppable_listener.h
        user_data/condition_edit.cpp
        user_data/condition_edit.h
        user_data/condition_group.h
        user_data/condition_leaf.h
        user_data/condition_tree.cpp
        user_data/condition_tree.h
        user_data/chosen_monster.cpp
        user_data/chosen_monster.h
        user_data/hunted_monster.h
        user_data/conversion.cpp
        user_data/conversion.h
        user_data/cost_choices.cpp
        user_data/cost_choices.h
        user_data/cost_row_kind.h
        user_data/cost_way.h
        user_data/goal_content.cpp
        user_data/goal_conversion.cpp
        user_data/goal_conversion.h
        user_data/goal_content.h
        user_data/goal_records.cpp
        user_data/goal_records.h
        user_data/goal_set.h
        user_data/hunter_progress.h
        user_data/missing_name.h
        user_data/named_choices.cpp
        user_data/named_choices.h
        user_data/named_piece_way.h
        user_data/named_row_way.h
        user_data/named_weapon_path.h
        user_data/resolved_goal.h
        user_data/resolved_search.h
        user_data/current_search.cpp
        user_data/current_search.h
        user_data/save_source.h
        user_data/newer_file_error.h
        user_data/owned_armor.h
        user_data/owned_decoration.h
        user_data/owned_list.h
        user_data/owned_material.h
        user_data/owned_records.cpp
        user_data/owned_records.h
        user_data/owned_weapon.h
        user_data/saved_search.h
        user_data/saved_searches.cpp
        user_data/saved_searches.h
        user_data/saved_set.h
        user_data/search_conditions.cpp
        user_data/search_conditions.h
        user_data/search_summary.h
        user_data/store_rows.cpp
        user_data/store_rows.h
        user_data/user_file.cpp
        user_data/user_file.h
        user_data/threshold_choice.cpp
        user_data/threshold_choice.h
        user_data/weapon_path.h
        user_data/weapon_paths.cpp
        user_data/weapon_paths.h)
target_include_directories(mhfu_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mhfu_app PRIVATE -Wall -Wextra)
# only notices/problem_of.cpp reads the error types of the ISO and of SQLite
target_link_libraries(mhfu_app PUBLIC mhfu_core PRIVATE mhfu_import SQLite3::SQLite3)
target_compile_features(mhfu_app PUBLIC cxx_std_26)

# a made up save, ISO and game for the tests of the app and the window
add_library(mhfu_test_support STATIC
        tests/support/later_fights.cpp
        tests/support/later_fights.h
        tests/support/made_up_game.cpp
        tests/support/made_up_game.h
        tests/support/made_up_iso.cpp
        tests/support/made_up_iso.h
        tests/support/made_up_save.cpp
        tests/support/made_up_save.h
        tests/support/test_choice.h)
target_include_directories(mhfu_test_support PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/tests)
target_compile_options(mhfu_test_support PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_test_support PUBLIC mhfu_app PRIVATE mhfu_import)
target_compile_features(mhfu_test_support PUBLIC cxx_std_26)

# a real save against what fucl read from it, run by hand, not a ctest entry
add_executable(mhfu_save_check tests/save_check.cpp)
target_compile_options(mhfu_save_check PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_save_check PRIVATE mhfu_app)

add_executable(mhfu_app_tests tests/app_tests.cpp)
target_compile_options(mhfu_app_tests PRIVATE -Wall -Wextra ${TEST_OPTIMIZATION})
# split into parts for LTO, the program has two sections of the same name with MinGW's GCC
if (MINGW)
    target_link_options(mhfu_app_tests PRIVATE -flto-partition=none)
endif ()
target_link_libraries(mhfu_app_tests PRIVATE mhfu_app mhfu_test_support mhfu_import SQLite3::SQLite3)
add_test(NAME mhfu_app_tests COMMAND mhfu_app_tests)
# the checks against the game data, skipped with 77 when there is no ISO
# ctest -j runs the parts side by side
set(APP_GAME_TEST_PARTS 4)
foreach (part RANGE 1 ${APP_GAME_TEST_PARTS})
    add_test(NAME mhfu_app_game_tests_${part} COMMAND mhfu_app_tests --game --part ${part}/${APP_GAME_TEST_PARTS})
    set_tests_properties(mhfu_app_game_tests_${part} PROPERTIES FIXTURES_REQUIRED game_data ENVIRONMENT SETSMITH_DB=${GAME_DATA_FOR_TESTS} SKIP_RETURN_CODE 77)
endforeach ()

# the damage against a monster, optimized: with LTO its game tests take half as long again with -O0
add_executable(mhfu_damage_tests tests/damage_tests.cpp)
target_compile_options(mhfu_damage_tests PRIVATE -Wall -Wextra)
target_link_libraries(mhfu_damage_tests PRIVATE mhfu_app mhfu_test_support)
add_test(NAME mhfu_damage_tests COMMAND mhfu_damage_tests)
set(DAMAGE_GAME_TEST_PARTS 32)
foreach (part RANGE 1 ${DAMAGE_GAME_TEST_PARTS})
    add_test(NAME mhfu_damage_game_tests_${part} COMMAND mhfu_damage_tests --game --part ${part}/${DAMAGE_GAME_TEST_PARTS})
    set_tests_properties(mhfu_damage_game_tests_${part} PROPERTIES FIXTURES_REQUIRED game_data ENVIRONMENT SETSMITH_DB=${GAME_DATA_FOR_TESTS} SKIP_RETURN_CODE 77)
endforeach ()
