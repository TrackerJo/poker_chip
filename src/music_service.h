#ifndef MUSIC_SERVICE_H
#define MUSIC_SERVICE_H

#include "music_types.h"

bool klippy_enabled(void);
bool klippy_player(MusicState *state);
long klippy_request(const char *json, char *body, size_t size);
bool music_service_control(const char *command, const char *value);
void music_service_fetch_playlists(PlaylistCollection *playlists);

bool music_service_check_playlists(PlaylistCollection *playlists);

// Platform-specific recovery instructions for the current music connection.
const char *music_service_connection_help(MusicLoadError error);

void music_service_shutdown(void);

bool music_service_play_playlist(const char *uri, int position);

bool music_service_fetch_tracks(
    TrackCollection *tracks,
    const char *playlist_uri,
    int offset);

bool music_service_check_tracks(
    TrackCollection *tracks);

#endif
