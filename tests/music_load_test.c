#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <string.h>
#include "music_ui.h"
#include "music_service.h"
#include "simulator/api.h"

static long status;
static const char *response;

long bridge_get(const char *url, char *body, size_t capacity)
{
    assert(strlen(response) < capacity);
    strcpy(body, response);
    return status;
}

void bridge_request(const char *url, const char *json)
{
    assert(0 && "Browsing should never start playback");
}

static void click(lv_obj_t *object)
{
    lv_obj_send_event(object, LV_EVENT_SHORT_CLICKED, NULL);
}

static void wait_for_load(MusicUi *ui)
{
    for (int i = 0; i < 2000; i++)
    {
        music_ui_check_playlists(ui);
        music_ui_check_tracks(ui);
        if (ui->tracks.state != PLAYLISTS_LOADING && ui->playlists.state != PLAYLISTS_LOADING)
            return;
        SDL_Delay(1);
    }
    assert(0 && "Worker timed out");
}

int main(void)
{
    SDL_SetMainReady();
    lv_init();
    lv_display_t *display = lv_display_create(DISPLAY_SIZE, DISPLAY_SIZE);
    UiScreens screens = {.home = lv_display_get_screen_active(display), .music = lv_obj_create(NULL)};
    MusicUi ui = {.music_state = {.isConnected = true, .hasTrack = true,
        .track = {.title = "Song", .artist = "Artist", .album = "Album", .durationSeconds = 120}}};
    music_ui_create(&ui, &screens);
    status = 401;
    response = "{}";
    lv_screen_load(screens.music);
    wait_for_load(&ui);
    assert(!lv_obj_is_hidden(ui.player_view));
    click(ui.playlist_icon);
    assert(!lv_obj_is_hidden(ui.load_message_view));
    assert(!strcmp(lv_label_get_text(ui.load_message_title), "Sign in to Spotify"));
    lv_obj_t *back = lv_obj_get_child(ui.load_message_view, 2);
    click(back);
    assert(!lv_obj_is_hidden(ui.player_view));
    click(ui.playlist_icon);

    status = 200;
    response = "{\"items\":[{\"name\":\"Podcasts\",\"uri\":\"spotify:playlist:0123456789ABCDEFGHIJKL\"}]}";
    click(ui.load_action);
    wait_for_load(&ui);
    assert(!lv_obj_is_hidden(ui.playlists_view));
    lv_obj_t *row = lv_obj_get_child(ui.playlists_list, 0);
    const long codes[] = {0, 401, 403, 404, 429, 502, 200};
    const MusicLoadError errors[] = {MUSIC_ERROR_CONNECTION, MUSIC_ERROR_SIGN_IN, MUSIC_ERROR_ACCESS,
        MUSIC_ERROR_UNAVAILABLE, MUSIC_ERROR_RATE_LIMIT, MUSIC_ERROR_SPOTIFY, MUSIC_ERROR_LOAD};
    response = "{}";
    for (size_t i = 0; i < sizeof codes / sizeof *codes; i++)
    {
        status = codes[i];
        click(row);
        wait_for_load(&ui);
        assert(ui.tracks.error == errors[i]);
        assert(!lv_obj_is_hidden(ui.load_message_view));
        lv_obj_update_layout(screens.music);
        assert(lv_obj_get_width(ui.load_message_title) <= 370);
        assert(lv_obj_get_height(ui.load_message_detail) <= 120);
        click(back);
        assert(!lv_obj_is_hidden(ui.playlists_view));
    }

    status = 401;
    click(row);
    wait_for_load(&ui);
    status = 200;
    response = "{\"items\":[],\"nextOffset\":10}";
    click(ui.load_action);
    wait_for_load(&ui);
    assert(!strcmp(lv_label_get_text(lv_obj_get_child(ui.load_action, 0)), "Next"));
    response = "{\"items\":[{\"title\":\"Episode\",\"artist\":\"Show\",\"position\":10}]}";
    click(ui.load_action);
    wait_for_load(&ui);
    assert(ui.track_offset == 10 && ui.tracks.count == 1);
    assert(!lv_obj_is_hidden(ui.tracks_view));
    music_service_shutdown();
    lv_deinit();
    return 0;
}
