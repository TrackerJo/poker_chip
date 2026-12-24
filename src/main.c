#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <curl/curl.h>

#include "score_ui.h"
#include "game_state.h"
#include "home_ui.h"
#include "game_select_ui.h"
#include "welcome_ui.h"
#include "add_player_ui.h"
#include "retro_app_ui.h"
#include "music_ui.h"
#include "music_service.h"
#include "nfc_service.h"
#include "nfc_ui.h"

#ifndef POKER_CHIP_RETRO_FEED_DIR
#define POKER_CHIP_RETRO_FEED_DIR "retro-feed-data"
#endif

static void open_screen(lv_obj_t *destination, uint32_t dissolve_ms)
{
    if (dissolve_ms != 0 && welcome_ui_dissolve_to(destination, dissolve_ms))
        return;

    lv_screen_load(destination);
}

int main(void)
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    GameState game = {0};
    ScoreUi score_ui = {.game = &game};

    SDL_SetMainReady();
    lv_init();

    lv_display_t *display = lv_sdl_window_create(DISPLAY_SIZE, DISPLAY_SIZE);
    if (display == NULL)
    {
        fprintf(stderr, "Unable to open the poker chip display.\n");
        return EXIT_FAILURE;
    }

    UiScreens screens = {
        .welcome = lv_display_get_screen_active(display),
        .home = lv_obj_create(NULL),
        .game_select = lv_obj_create(NULL),
        .add_player = lv_obj_create(NULL),
        .score = lv_obj_create(NULL),
        .retro = lv_obj_create(NULL),
        .music = lv_obj_create(NULL),
        .nfc = lv_obj_create(NULL),
        .open_screen = open_screen,
    };
    score_ui_create(&score_ui, &screens);
    AddPlayerUi add_player_ui = {.game = &game};
    add_player_ui_create(&add_player_ui, &screens);
    home_ui_create(&screens);
    game_select_ui_create(&screens, &game, &score_ui);
    welcome_ui_create(&screens);

    MusicState mock_state = {
        .isConnected = true,
        .isLoadingTrack = false,
        .hasTrack = true,
        .track = {
            .title = "Frog on the Floor",
            .album = "10,000 gecs",
            .artist = "100 gecs",
            .durationSeconds = 161},
        .queue = {.count = 3, .index = 0},
        .player = {.elapsedSeconds = 5},
        .supportedCommands = {TOGGLE_PLAY_PAUSE, NEXT_TRACK, PREVIOUS_TRACK, ADVANCE_REPEAT_MODE, ADVANCE_SHUFFLE_MODE, VOLUME_DOWN, VOLUME_UP}};
    MusicUi music_ui = {.screens = &screens, .music_state = mock_state};

    music_ui_create(&music_ui, &screens);

    NFCUi nfc_ui = {.screens = &screens};
    nfc_ui_create(&nfc_ui, &screens);
    RetroAppUi retro_ui;
    const char *feed_directory = getenv("POKER_CHIP_RETRO_FEED_DIR");
    retro_app_ui_create(&retro_ui, &screens,
                        feed_directory ? feed_directory : POKER_CHIP_RETRO_FEED_DIR);

    lv_sdl_window_set_title(display, "Poker Chip");
    lv_sdl_mouse_create();

    while (lv_display_get_default() != NULL)
    {
        music_ui_check_playlists(&music_ui);
        music_ui_check_tracks(&music_ui);
        nfc_ui_check_presets(&nfc_ui);
        uint32_t delay_ms = lv_timer_handler();
        SDL_Delay(delay_ms == LV_NO_TIMER_READY ? LV_DEF_REFR_PERIOD : delay_ms);
    }
    music_service_shutdown();
    nfc_service_shutdown();

    curl_global_cleanup();
    game_destroy(&game);

    return EXIT_SUCCESS;
}
