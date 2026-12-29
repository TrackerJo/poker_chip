// Driven by klippy/test/relay.dart with the real simulator adapter.
#undef NDEBUG
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "music_service.h"
#include "simulator/api.h"

// Any attempt to use the desktop HTTP bridge fails the test.
void bridge_request(const char *url, const char *body) { abort(); }
long bridge_get(const char *url, char *body, size_t capacity) { abort(); }

static void wait_for_title(const char *expected)
{
    MusicState state = {0};
    for (int i = 0; i < 1000; ++i) {
        if (klippy_player(&state) && !strcmp(state.track.title, expected)) {
            assert(state.player.state == PLAYING);
            return;
        }
        SDL_Delay(10);
    }
    assert(0 && "Timed out waiting for confirmed playback");
}

int main(void)
{
    SDL_SetMainReady();
    assert(klippy_enabled());
    PlaylistCollection lists = {0};
    music_service_fetch_playlists(&lists);
    for (int i = 0; i < 1000 && !music_service_check_playlists(&lists); ++i)
        SDL_Delay(10);
    assert(lists.state == PLAYLISTS_READY && lists.count == 1);
    assert(!strcmp(lists.items[0].uri, "spotify:playlist:fixture"));
    TrackCollection tracks = {0};
    assert(music_service_fetch_tracks(&tracks, lists.items[0].uri, 10));
    for (int i = 0; i < 1000 && !music_service_check_tracks(&tracks); ++i)
        SDL_Delay(10);
    assert(tracks.state == PLAYLISTS_READY && tracks.count == 1);
    assert(tracks.items[0].position == 11 && tracks.next_offset == 12);
    assert(music_service_play_playlist(lists.items[0].uri, tracks.items[0].position));
    wait_for_title("Selected");
    assert(music_service_control("next", NULL));
    wait_for_title("Skipped once");
    music_service_shutdown();
    return 0;
}
