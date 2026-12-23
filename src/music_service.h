#ifndef MUSIC_SERVICE_H
#define MUSIC_SERVICE_H

#include "music_types.h"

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
