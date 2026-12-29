#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <curl/curl.h>

#include "score_ui.h"
#include "game_state.h"
#include "home_ui.h"
#include "game_select_ui.h"
#include "welcome_ui.h"
#include "add_player_ui.h"
#include "retro_app_ui.h"
#include "music_ui.h"
#include "random_ui.h"
#include "music_service.h"
#include "nfc_service.h"
#include "score_service.h"
#include "nfc_ui.h"
#include "alarm_ui.h"
#include "voice_ui.h"
#include "voice_service.h"

#ifndef POKER_CHIP_RETRO_FEED_DIR
#define POKER_CHIP_RETRO_FEED_DIR "retro-feed-data"
#endif

static void open_screen(lv_obj_t *destination, uint32_t dissolve_ms)
{
    if (dissolve_ms != 0 && welcome_ui_dissolve_to(destination, dissolve_ms))
        return;

    lv_screen_load(destination);
}

typedef struct
{
    ScoreUi *ui;
    AlarmUi *alarms;
    GameState saved_game;
    bool resume_allowed;
    bool open_requested;
} ScoreAppLaunch;

static void open_score_app(lv_event_t *event)
{
    ScoreAppLaunch *launch = lv_event_get_user_data(event);
    const UiScreens *screens = launch->ui->screens;
    if (launch->ui->session_active)
    {
        screens->open_screen(screens->score, 0);
        return;
    }

    launch->open_requested = true;
    launch->resume_allowed = false;
    if (launch->saved_game.load_state != SCORES_LOADING)
    {
        game_destroy(&launch->saved_game);
        score_service_fetch_game(&launch->saved_game);
    }
}

static void check_saved_game(ScoreAppLaunch *launch)
{
    GameState *saved = &launch->saved_game;
    if (saved->load_state == SCORES_IDLE)
        return;

    ScoreUi *ui = launch->ui;
    const UiScreens *screens = ui->screens;
    lv_obj_t *current = lv_screen_active();
    if (current != screens->welcome && current != screens->home)
        launch->resume_allowed = false;
    if (current != screens->home)
        launch->open_requested = false;

    if (saved->load_state == SCORES_LOADING && !score_service_check_game(saved))
        return;

    bool requested = launch->open_requested;
    bool resume = launch->resume_allowed && ui->game->settings == NULL;
    launch->open_requested = false;
    launch->resume_allowed = false;

    if (saved->load_state == SCORES_READY && saved->settings != NULL && (requested || resume))
    {
        game_destroy(ui->game);
        *ui->game = *saved;
        *saved = (GameState){0};
        score_ui_load(ui);
        screens->open_screen(screens->score, 0);
        return;
    }

    game_destroy(saved);
    if (requested)
        screens->open_screen(screens->game_select, 0);
    else if (resume && launch->alarms->state.count)
        screens->open_screen(screens->alarm, 0);
}

static int SDLCALL watch_wake(void *data, SDL_Event *event)
{
    if (event->type == SDL_APP_DIDENTERFOREGROUND ||
        (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_RESTORED))
        SDL_AtomicSet(data, 1);
    return 1;
}

static void resume_session(ScoreAppLaunch *launch)
{
    const UiScreens *screens = launch->ui->screens;
    if (launch->ui->session_active)
        screens->open_screen(screens->score, 0);
    else if (launch->saved_game.load_state == SCORES_IDLE && launch->alarms->state.count)
        screens->open_screen(screens->alarm, 0);
}

int main(void)
{
    curl_global_init(CURL_GLOBAL_DEFAULT);
    GameState game = {0};
    ScoreUi score_ui = {.game = &game};
    AlarmUi alarm_ui = {0};
    ScoreAppLaunch score_launch = {.alarms = &alarm_ui, .ui = &score_ui, .resume_allowed = true};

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
        .random = lv_obj_create(NULL),
        .music = lv_obj_create(NULL),
        .alarm = lv_obj_create(NULL),
        .voice = lv_obj_create(NULL),
        .nfc = lv_obj_create(NULL),
        .open_screen = open_screen,
        .open_score = open_score_app,
        .open_score_data = &score_launch,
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

    uint32_t seed = (uint32_t)time(NULL) ^ (uint32_t)SDL_GetPerformanceCounter();
    lv_rand_set_seed(seed ? seed : 1);
    RandomUi random_ui = {0};
    random_ui_create(&random_ui, &screens);

    alarm_ui_create(&alarm_ui, &screens);
    VoiceUi voice_ui = {0};
    voice_ui_create(&voice_ui, &screens);

    NFCUi nfc_ui = {.screens = &screens};
    nfc_ui_create(&nfc_ui, &screens);
    RetroAppUi retro_ui;
    const char *feed_directory = getenv("POKER_CHIP_RETRO_FEED_DIR");
    retro_app_ui_create(&retro_ui, &screens,
                        feed_directory ? feed_directory : POKER_CHIP_RETRO_FEED_DIR);

    lv_sdl_window_set_title(display, "Poker Chip");
    lv_sdl_mouse_create();
    score_service_fetch_game(&score_launch.saved_game);

    SDL_atomic_t wake = {0};
    SDL_AddEventWatch(watch_wake, &wake);
    while (lv_display_get_default() != NULL)
    {
        if (SDL_AtomicSet(&wake, 0))
            resume_session(&score_launch);
        check_saved_game(&score_launch);
        music_ui_check_playlists(&music_ui);
        music_ui_check_tracks(&music_ui);
        nfc_ui_check_presets(&nfc_ui);
        score_ui_check_storage(&score_ui);
        uint32_t delay_ms = lv_timer_handler();
        SDL_Delay(delay_ms == LV_NO_TIMER_READY ? LV_DEF_REFR_PERIOD : delay_ms);
    }
    SDL_DelEventWatch(watch_wake, &wake);
    alarm_service_shutdown();
    voice_service_reset();
    music_service_shutdown();
    nfc_service_shutdown();
    score_service_shutdown();

    curl_global_cleanup();
    game_destroy(&score_launch.saved_game);
    game_destroy(&game);

    return EXIT_SUCCESS;
}
