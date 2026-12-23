#ifndef MUSIC_UI_H
#define MUSIC_UI_H

#include "components.h"
#include "music_types.h"

typedef struct
{
    const UiScreens *screens;
    MusicState music_state;
    HomeHold home_hold;
    PlaylistCollection playlists;
    Playlist *selected_playlist;
    TrackCollection tracks;
    lv_obj_t *player_view;
    lv_obj_t *none_view;
    lv_obj_t *loading_view;
    lv_obj_t *disconnected_view;
    lv_obj_t *loading_playlists_view;
    lv_obj_t *playlists_view;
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
    lv_obj_t *playlist_icon;
    lv_obj_t *playlists_list;
    lv_obj_t *loading_tracks_view;
    lv_obj_t *tracks_view;
    lv_obj_t *tracks_list;
    lv_obj_t *tracks_title;
    lv_obj_t *load_message_view;
    lv_obj_t *load_message_title;
    lv_obj_t *load_message_detail;
    lv_obj_t *load_action;
    bool browsing_tracks;
    int track_offset;

} MusicUi;

void music_ui_create(MusicUi *ui, const UiScreens *screens);

void music_ui_check_playlists(MusicUi *ui);

void music_ui_check_tracks(MusicUi *ui);

#endif
