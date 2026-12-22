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

typedef struct
{
    const UiScreens *screens;
    MusicState music_state;
    HomeHold home_hold;
    lv_obj_t *player_view;
    lv_obj_t *none_view;
    lv_obj_t *loading_view;
    lv_obj_t *disconnected_view;
    lv_obj_t *title_label;
    lv_obj_t *subtitle_label;
    lv_obj_t *play_icon;
    lv_obj_t *previous_icon;
    lv_obj_t *next_icon;
    lv_obj_t *progress_bar;
    lv_obj_t *current_time_label;
    lv_obj_t *total_length_label;
    lv_obj_t *shuffle_icon;
    lv_obj_t *repeat_icon;
    lv_obj_t *repeat_glyph;
    lv_obj_t *repeat_indicator;
    lv_obj_t *shuffle_indicator;
    lv_obj_t *volume_up_icon;
    lv_obj_t *volume_down_icon;

} MusicUi;

static void update_control_icons(MusicUi *ui);

void music_ui_create(MusicUi *ui, const UiScreens *screens);

#endif
