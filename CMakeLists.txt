cmake_minimum_required(VERSION 3.13)
project(poker_chip LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)

set(CONFIG_LV_BUILD_DEMOS OFF CACHE INTERNAL "Build LVGL demos")
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE INTERNAL "Build LVGL examples")
set(CONFIG_LV_USE_THORVG OFF CACHE INTERNAL "Enable ThorVG")
add_subdirectory(lvgl)
target_link_libraries(lvgl PRIVATE SDL2::SDL2)

add_executable(main
    src/main.c
    src/home_ui.c
    src/game_select_ui.c
    src/add_player_ui.c
    src/score_ui.c
    src/scoreboard_podium_24.c
    src/card_suits_24.c
    src/card_suits_32.c
    src/card_suits_48.c
    src/game_state.c
    src/welcome_ui.c
    src/mountains.c
    src/app_icons.c
    src/components.c
    src/retro_app_ui.c
    src/retro_feed_ui.c
    src/retro_feed_files.c
    src/music_ui.c
    src/music_repeat_icons.c
)
set_target_properties(main PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin"
)
target_link_libraries(main PRIVATE lvgl SDL2::SDL2)
target_compile_definitions(main PRIVATE
    POKER_CHIP_RETRO_FEED_DIR="${PROJECT_SOURCE_DIR}/retro-feed-data"
)

add_custom_target(run COMMAND $<TARGET_FILE:main> DEPENDS main VERBATIM)

add_executable(retro_feed
    src/retro_feed_main.c
    src/retro_feed_ui.c
    src/retro_feed_files.c
)
set(RETRO_FEED_SIZE "240" CACHE STRING "Retro feed resolution: 240 or 466")
set_property(CACHE RETRO_FEED_SIZE PROPERTY STRINGS 240 466)
if(NOT RETRO_FEED_SIZE STREQUAL "240" AND NOT RETRO_FEED_SIZE STREQUAL "466")
    message(FATAL_ERROR "RETRO_FEED_SIZE must be 240 or 466")
endif()
target_compile_definitions(retro_feed PRIVATE RETRO_FEED_SIZE=${RETRO_FEED_SIZE})
set_target_properties(retro_feed PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin"
)
target_link_libraries(retro_feed PRIVATE lvgl SDL2::SDL2)

add_executable(retro_feed_test EXCLUDE_FROM_ALL
    tests/retro_feed_test.c
    src/retro_feed_ui.c
    src/retro_feed_files.c
)
target_include_directories(retro_feed_test PRIVATE src)
target_compile_definitions(retro_feed_test PRIVATE RETRO_FEED_SIZE=${RETRO_FEED_SIZE})
target_link_libraries(retro_feed_test PRIVATE lvgl SDL2::SDL2)

add_executable(retro_app_test EXCLUDE_FROM_ALL
    tests/retro_app_test.c
    src/home_ui.c
    src/components.c
    src/app_icons.c
    src/retro_app_ui.c
    src/retro_feed_ui.c
    src/retro_feed_files.c
)
target_include_directories(retro_app_test PRIVATE src)
target_link_libraries(retro_app_test PRIVATE lvgl SDL2::SDL2)
