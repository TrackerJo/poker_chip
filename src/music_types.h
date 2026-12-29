#ifndef MUSIC_TYPES_H
#define MUSIC_TYPES_H

#include <stdbool.h>
#include <stddef.h>

#define MAX_PLAYLISTS 10
#define MAX_PLAYLIST_TRACKS 10

typedef enum
{
    PLAYING,
    PAUSED,
    REWINDING,
    FAST_FORWARDING
} PlayerState;

typedef enum
{
    OFF,
    ONE,
    ALL
} Mode;

typedef enum
{
    PLAY,
    PAUSE,
    TOGGLE_PLAY_PAUSE,
    NEXT_TRACK,
    PREVIOUS_TRACK,
    VOLUME_UP,
    VOLUME_DOWN,
    ADVANCE_REPEAT_MODE,
    ADVANCE_SHUFFLE_MODE,
    SKIP_FORWARD,
    SKIP_BACKWARD,
    LIKE_TRACK,
    DISLIKE_TRACK,
    BOOKMARK_TRACK
} Command;

typedef struct
{
    char *name;
    PlayerState state;
    float rate;
    float elapsedSeconds;
    float volume;
} MusicPlayer;

typedef struct
{
    char *title;
    char *artist;
    char *album;
    float durationSeconds;
} Track;

typedef struct
{
    int index;
    int count;
    Mode shuffleMode;
    Mode repeatMode;
} Queue;

typedef struct
{
    bool isConnected;
    bool isLoadingTrack;
    bool hasTrack;
    MusicPlayer player;
    Track track;
    Queue queue;
    Command supportedCommands[14];
} MusicState;

typedef enum
{
    PLAYLISTS_IDLE,
    PLAYLISTS_LOADING,
    PLAYLISTS_READY,
    PLAYLISTS_ERROR
} MusicLoadState;

typedef enum
{
    MUSIC_ERROR_NONE,
    MUSIC_ERROR_CONNECTION,
    MUSIC_ERROR_SIGN_IN,
    MUSIC_ERROR_ACCESS,
    MUSIC_ERROR_UNAVAILABLE,
    MUSIC_ERROR_RATE_LIMIT,
    MUSIC_ERROR_SPOTIFY,
    MUSIC_ERROR_LOAD
} MusicLoadError;

typedef struct
{
    char name[128];
    char uri[64];
} Playlist;

typedef struct
{
    MusicLoadState state;
    MusicLoadError error;
    int offset, next_offset;
    Playlist items[MAX_PLAYLISTS];
    size_t count;
} PlaylistCollection;

typedef struct
{
    char title[128];
    char artist[128];
    int position;
} PlaylistTrack;

typedef struct
{
    MusicLoadState state;
    MusicLoadError error;
    PlaylistTrack items[MAX_PLAYLIST_TRACKS];
    size_t count;
    int next_offset;
} TrackCollection;

#endif
