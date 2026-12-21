#ifndef MUSIC_UI_H
#define MUSIC_UI_H

#include "components.h"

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
    ADVANCE_REPEAT_MODE,
    ADVANCE_SHUFFLE_MODE,
    SKIP_FORWARD,
    SKIP_BACKWARD,
    LIKE_TRACK,
    DISLIKE_TRACK,
    BOOKMARK_TRACK
} Commands;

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
    MusicPlayer player;
    Track track;
    Queue queue;
    Commands supportedCommands[14];
} MusicState;

typedef struct
{
    const UiScreens *screens;
    MusicState musicState;
    HomeHold home_hold;

} MusicUi;

void music_ui_create(MusicUi *ui, const UiScreens *screens);

#endif
