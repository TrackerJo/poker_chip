#include "music_ui.h"
#include "music_service.h"
#include <stdio.h>

LV_IMAGE_DECLARE(music_repeat);
LV_IMAGE_DECLARE(music_repeat_one);

const Track mock_tracks[3] = {{.title = "Frog on the Floor",
                               .album = "10,000 gecs",
                               .artist = "100 gecs",
                               .durationSeconds = 161},
                              {.title = "Good Life",
                               .album = "Detonate",
                               .artist = "Bohnes",
                               .durationSeconds = 182},
                              {.title = "DELETED",
                               .album = "ARE YOU EVER COMING BACK?",
                               .artist = "vaultboy",
                               .durationSeconds = 204}};
static void reset_music_ui(MusicUi *ui);
static void show_playlists(MusicUi *ui);
static void update_control_icons(MusicUi *ui);
static void show_tracks(MusicUi *ui);

static void play_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (klippy_enabled()) {
        music_service_control(ui->music_state.player.state == PLAYING ? "pause" : "play", NULL);
        return;
    }
    ui->music_state.player.state = ui->music_state.player.state == PLAYING ? PAUSED : PLAYING;
    update_control_icons(ui);
}

static void next_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (klippy_enabled()) {
        music_service_control("next", NULL);
        return;
    }
    ui->music_state.queue.index = (ui->music_state.queue.index + 1) % ui->music_state.queue.count;
    ui->music_state.track = mock_tracks[ui->music_state.queue.index];
    update_control_icons(ui);
}

static void prev_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (klippy_enabled()) {
        music_service_control("previous", NULL);
        return;
    }
    if (ui->music_state.queue.index == 0)
    {
        ui->music_state.queue.index = ui->music_state.queue.count;
    }
    ui->music_state.queue.index = (ui->music_state.queue.index - 1) % ui->music_state.queue.count;
    ui->music_state.track = mock_tracks[ui->music_state.queue.index];
    update_control_icons(ui);
}

static void volume_up_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (klippy_enabled()) {
        char v[8];
        snprintf(v, sizeof v, "%d", (int)LV_CLAMP(0, ui->music_state.player.volume + 5, 100));
        music_service_control("volume", v);
        return;
    }
}

static void volume_down_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (klippy_enabled()) {
        char v[8];
        snprintf(v, sizeof v, "%d", (int)LV_CLAMP(0, ui->music_state.player.volume - 5, 100));
        music_service_control("volume", v);
        return;
    }
}

void music_ui_check_playlists(MusicUi *ui)
{
    if (lv_screen_active() == ui->screens->music && klippy_player(&ui->music_state))
        update_control_icons(ui);
    if (!music_service_check_playlists(&ui->playlists))
    {
        return;
    }

    if (lv_screen_active() == ui->screens->music &&
        !lv_obj_is_hidden(ui->loading_playlists_view))
    {
        show_playlists(ui);
    }
}

void music_ui_check_tracks(MusicUi *ui)
{
    if (!music_service_check_tracks(&ui->tracks))
    {
        return;
    }

    if (lv_screen_active() == ui->screens->music &&
        !lv_obj_is_hidden(ui->loading_tracks_view))
    {
        show_tracks(ui);
    }
}

static void playlist_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);

    if (ui->playlists.state == PLAYLISTS_IDLE)
        music_service_fetch_playlists(&ui->playlists);
    show_playlists(ui);
}

static void update_repeat_icon(MusicUi *ui)
{
    Mode mode = ui->music_state.queue.repeatMode;
    lv_color_t color = lv_color_hex(mode == OFF ? 0x344D78 : 0xFFFFFF);
    lv_image_set_src(ui->repeat_glyph, mode == ONE ? &music_repeat_one : &music_repeat);
    lv_obj_set_style_image_recolor(ui->repeat_glyph, color, 0);
    lv_obj_set_hidden(ui->repeat_indicator, mode == OFF);
}

static void repeat_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (klippy_enabled()) {
        music_service_control("repeat", ui->music_state.queue.repeatMode == OFF ? "\"context\"" : ui->music_state.queue.repeatMode == ALL ? "\"track\"" : "\"off\"");
        return;
    }
    Mode *mode = &ui->music_state.queue.repeatMode;

    switch (*mode)
    {
    case OFF:
        *mode = ALL;
        break;
    case ALL:
        *mode = ONE;
        break;
    case ONE:
        *mode = OFF;
        break;
    }
    update_control_icons(ui);
}

static void update_shuffle_icon(MusicUi *ui)
{
    Mode mode = ui->music_state.queue.shuffleMode;
    lv_color_t color = lv_color_hex(mode == OFF ? 0x344D78 : 0xFFFFFF);
    lv_obj_t *label = lv_obj_get_child(ui->shuffle_icon, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_hidden(ui->shuffle_indicator, mode == OFF);
}

static void shuffle_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (klippy_enabled()) {
        music_service_control("shuffle", ui->music_state.queue.shuffleMode == OFF ? "true" : "false");
        return;
    }
    Mode *mode = &ui->music_state.queue.shuffleMode;

    switch (*mode)
    {
    case OFF:
        *mode = ALL;
        break;
    case ALL:
        *mode = ONE;
        break;
    case ONE:
        *mode = OFF;
        break;
    }
    update_control_icons(ui);
}

static bool has_command(const Command *commands, Command value)
{
    for (size_t i = 0; i < 14; i++)
    {
        if (commands[i] == value)
        {
            return true;
        }
    }
    return false;
}

static void update_control_icons(MusicUi *ui)
{
    MusicState state = ui->music_state;
    if (has_command(state.supportedCommands, TOGGLE_PLAY_PAUSE))
    {
        lv_obj_set_hidden(ui->play_icon, false);
    }
    else
    {
        if (state.player.state == PAUSED)
        {
            if (has_command(state.supportedCommands, PLAY))
            {
                lv_obj_set_hidden(ui->play_icon, false);
            }
            else
            {
                lv_obj_set_hidden(ui->play_icon, true);
            }
        }
        else
        {
            if (has_command(state.supportedCommands, PAUSE))
            {
                lv_obj_set_hidden(ui->play_icon, false);
            }
            else
            {
                lv_obj_set_hidden(ui->play_icon, true);
            }
        }
    }

    if (has_command(state.supportedCommands, NEXT_TRACK))
    {
        lv_obj_set_hidden(ui->next_icon, false);
    }
    else
    {
        lv_obj_set_hidden(ui->next_icon, true);
    }

    if (has_command(state.supportedCommands, PREVIOUS_TRACK))
    {
        lv_obj_set_hidden(ui->previous_icon, false);
    }
    else
    {
        lv_obj_set_hidden(ui->previous_icon, true);
    }

    if (has_command(state.supportedCommands, ADVANCE_SHUFFLE_MODE))
    {
        lv_obj_set_hidden(ui->shuffle_icon, false);
    }
    else
    {
        lv_obj_set_hidden(ui->shuffle_icon, true);
    }

    if (has_command(state.supportedCommands, ADVANCE_REPEAT_MODE))
    {
        lv_obj_set_hidden(ui->repeat_icon, false);
    }
    else
    {
        lv_obj_set_hidden(ui->repeat_icon, true);
    }

    if (has_command(state.supportedCommands, VOLUME_UP))
    {
        lv_obj_set_hidden(ui->volume_up_icon, false);
    }
    else
    {
        lv_obj_set_hidden(ui->volume_up_icon, true);
    }

    if (has_command(state.supportedCommands, VOLUME_DOWN))
    {
        lv_obj_set_hidden(ui->volume_down_icon, false);
    }
    else
    {
        lv_obj_set_hidden(ui->volume_down_icon, true);
    }

    lv_label_set_text(ui->title_label, ui->music_state.track.title);
    lv_label_set_text_fmt(ui->subtitle_label, "%s • %s",
                          ui->music_state.track.album,
                          ui->music_state.track.artist);

    int total_minutes = ui->music_state.track.durationSeconds / 60;
    int total_seconds = ui->music_state.track.durationSeconds - total_minutes * 60;
    lv_label_set_text_fmt(ui->total_length_label, "%.2d:%.2d",
                          total_minutes,
                          total_seconds);

    int current_minutes = ui->music_state.player.elapsedSeconds / 60;
    int current_seconds = ui->music_state.player.elapsedSeconds - current_minutes * 60;
    lv_label_set_text_fmt(ui->current_time_label, "%.2d:%.2d",
                          current_minutes,
                          current_seconds);

    lv_obj_set_size(ui->progress_bar, ui->music_state.player.elapsedSeconds / ui->music_state.track.durationSeconds * 194, 8);

    update_repeat_icon(ui);
    update_shuffle_icon(ui);

    lv_obj_t *play_icon_label = lv_obj_get_child(ui->play_icon, 0);
    lv_label_set_text(play_icon_label, state.player.state == PLAYING ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
}

static void reset_music_ui(MusicUi *ui)
{
    lv_obj_set_hidden(ui->player_view, true);
    lv_obj_set_hidden(ui->none_view, true);
    lv_obj_set_hidden(ui->loading_view, true);
    lv_obj_set_hidden(ui->disconnected_view, true);
    lv_obj_set_hidden(ui->loading_playlists_view, true);
    lv_obj_set_hidden(ui->playlists_view, true);
    lv_obj_set_hidden(ui->loading_tracks_view, true);
    lv_obj_set_hidden(ui->tracks_view, true);
    lv_obj_set_hidden(ui->load_message_view, true);
}

static void music_ui_loaded(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    fprintf(stderr, "Music screen loaded\n");
    reset_music_ui(ui);
    music_service_fetch_playlists(&ui->playlists);
    if (!ui->music_state.isConnected)
    {

        lv_obj_set_hidden(ui->disconnected_view, false);
    }
    else if (ui->music_state.isLoadingTrack)
    {
        lv_obj_set_hidden(ui->loading_view, false);
    }
    else if (!ui->music_state.hasTrack)
    {
        lv_obj_set_hidden(ui->none_view, false);
    }
    else
    {
        update_repeat_icon(ui);
        lv_obj_set_hidden(ui->player_view, false);
    }
}

static void track_selected(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);

    lv_obj_t *row = lv_event_get_current_target(event);

    PlaylistTrack *track = lv_obj_get_user_data(row);

    if (!music_service_play_playlist(
            ui->selected_playlist->uri,
            track->position))
    {
        fprintf(stderr, "Failed to start track command\n");
    }
}

static void open_tracks(MusicUi *ui, Playlist *playlist, int offset);
static void page_more(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (!lv_obj_is_hidden(ui->tracks_view))
        open_tracks(ui, ui->selected_playlist, ui->tracks.next_offset);
    else {
        ui->playlists.offset = ui->playlists.next_offset;
        ui->playlists.state = PLAYLISTS_IDLE;
        music_service_fetch_playlists(&ui->playlists);
        show_playlists(ui);
    }
}

static void build_tracks_list(MusicUi *ui)
{
    if (ui->tracks_list != NULL)
    {
        lv_obj_delete(ui->tracks_list);
    }

    lv_obj_t *list = lv_obj_create(ui->tracks_view);
    ui->tracks_list = list;
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, 326, 225);
    lv_obj_align(list, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(list, 8, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_clickable(list, true);
    home_hold_add_target(&ui->home_hold, list);

    for (size_t index = 0; index < ui->tracks.count; index++)
    {
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_remove_style_all(row);
        lv_obj_set_clickable(row, true);
        lv_obj_set_scrollable(row, false);
        lv_obj_set_size(row, lv_pct(100), 62);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(LIGHT_BLUE), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);

        PlaylistTrack *track = &ui->tracks.items[index];

        lv_obj_set_user_data(row, track);

        lv_obj_add_event_cb(
            row,
            track_selected,
            LV_EVENT_SHORT_CLICKED,
            ui);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, ui->tracks.items[index].title);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_24, 0);
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(name, lv_pct(90));
        lv_obj_set_style_text_color(name, lv_color_hex(DARK_BLUE_TEXT), 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);
    }
    if (ui->tracks.next_offset > 0)
        create_button(list, "More", page_more, ui);
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
}

static void show_load_message(MusicUi *ui, bool tracks, MusicLoadError error)
{
    const char *title;
    const char *detail;
    const char *action = "Retry";
    switch (error)
    {
    case MUSIC_ERROR_SIGN_IN:
        title = "Sign in to Spotify";
        detail = music_service_connection_help(error);
        break;
    case MUSIC_ERROR_CONNECTION:
        title = "No connection";
        detail = music_service_connection_help(error);
        break;
    case MUSIC_ERROR_SPOTIFY:
        title = "Spotify error";
        detail = "Check your internet\nconnection or try\nagain later.";
        break;
    case MUSIC_ERROR_ACCESS:
        title = "Access denied";
        detail = "Check your Spotify\naccount and playlist\npermissions.";
        break;
    case MUSIC_ERROR_UNAVAILABLE:
        title = "Unavailable";
        detail = tracks ? "Spotify couldn't open\nthis playlist. Try\nanother one."
                        : "Spotify couldn't find\nyour playlists.";
        break;
    case MUSIC_ERROR_RATE_LIMIT:
        title = "Please wait";
        detail = "Spotify is limiting\nrequests. Try again\nin a little while.";
        break;
    case MUSIC_ERROR_NONE:
        action = "Refresh";
        title = tracks ? "No playable items" : "No playlists";
        detail = tracks ? "No songs or episodes\nare available here."
                        : "Save a playlist in\nSpotify, then refresh.";
        if (tracks && ui->tracks.next_offset > ui->track_offset)
        {
            action = "Next";
            detail = "No playable items on\nthis page. Try the\nnext page.";
        }
        break;
    default:
        title = "Couldn't load";
        detail = tracks ? "Try loading the songs\nand episodes again."
                        : "Try loading your\nplaylists again.";
        break;
    }

    reset_music_ui(ui);
    ui->browsing_tracks = tracks;
    lv_label_set_text(ui->load_message_title, title);
    lv_label_set_text(ui->load_message_detail, detail);
    lv_label_set_text(lv_obj_get_child(ui->load_action, 0), action);
    lv_obj_set_hidden(ui->load_message_view, false);
}

static void open_tracks(MusicUi *ui, Playlist *playlist, int offset)
{
    ui->selected_playlist = playlist;
    ui->track_offset = offset;
    if (!music_service_fetch_tracks(&ui->tracks, playlist->uri, offset))
    {
        show_load_message(ui, true, MUSIC_ERROR_LOAD);
        return;
    }
    show_tracks(ui);
}

static void load_action_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    if (ui->browsing_tracks)
    {
        int offset = ui->track_offset;
        if (ui->tracks.state == PLAYLISTS_READY && ui->tracks.next_offset > offset)
            offset = ui->tracks.next_offset;
        open_tracks(ui, ui->selected_playlist, offset);
    }
    else
    {
        ui->playlists.state = PLAYLISTS_IDLE;
        music_service_fetch_playlists(&ui->playlists);
        show_playlists(ui);
    }
}

static void load_back_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    reset_music_ui(ui);
    lv_obj_set_hidden(ui->browsing_tracks ? ui->playlists_view : ui->player_view, false);
}

static void create_load_message_view(MusicUi *ui)
{
    lv_obj_t *view = create_view(ui->screens->music);
    ui->load_message_view = view;
    lv_obj_set_hidden(view, true);

    ui->load_message_title = create_label(view, "");
    lv_obj_set_style_text_font(ui->load_message_title, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_letter_space(ui->load_message_title, 0, 0);
    lv_obj_set_style_text_color(ui->load_message_title, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_align(ui->load_message_title, LV_ALIGN_CENTER, 0, -97);

    ui->load_message_detail = create_label(view, "");
    lv_obj_set_style_text_letter_space(ui->load_message_detail, 0, 0);
    lv_obj_set_style_text_line_space(ui->load_message_detail, 6, 0);
    lv_obj_set_style_text_color(ui->load_message_detail, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_align(ui->load_message_detail, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *back = create_button_with_color(view, "Back", load_back_pressed, ui,
                                              lv_color_hex(DARK_BLUE_TEXT));
    ui->load_action = create_button(view, "Retry", load_action_pressed, ui);
    lv_obj_t *buttons[] = {back, ui->load_action};
    for (int i = 0; i < 2; i++)
    {
        lv_obj_t *button = buttons[i];
        lv_obj_set_size(button, 148, 70);
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(i ? DARK_BLUE : LIGHT_BLUE), 0);
        lv_obj_align(button, LV_ALIGN_CENTER, i ? 82 : -82, 105);
    }
}

static void show_tracks(MusicUi *ui)
{
    reset_music_ui(ui);

    switch (ui->tracks.state)
    {
    case PLAYLISTS_LOADING:
        lv_obj_set_hidden(ui->loading_tracks_view, false);
        break;

    case PLAYLISTS_READY:
        if (ui->tracks.count == 0)
        {
            show_load_message(ui, true, MUSIC_ERROR_NONE);
            break;
        }
        lv_label_set_text(
            ui->tracks_title,
            ui->selected_playlist->name);

        build_tracks_list(ui);

        lv_obj_set_hidden(ui->tracks_view, false);
        break;

    case PLAYLISTS_ERROR:
        show_load_message(ui, true, ui->tracks.error);
        break;

    case PLAYLISTS_IDLE:
        lv_obj_set_hidden(ui->playlists_view, false);
        break;
    }
}

static void hide_tracks(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);

    reset_music_ui(ui);

    lv_obj_set_hidden(ui->playlists_view, false);
}

static void play_playlist(lv_event_t *event)
{
    const char *uri = lv_event_get_user_data(event);

    if (!music_service_play_playlist(uri, 0))
    {
        fprintf(stderr, "Failed to start playlist command\n");
    }
}

static void playlist_selected(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);

    lv_obj_t *row = lv_event_get_current_target(event);

    Playlist *playlist = lv_obj_get_user_data(row);

    open_tracks(ui, playlist, 0);
}

static void build_playlists_list(MusicUi *ui)
{
    if (ui->playlists_list != NULL)
    {
        lv_obj_delete(ui->playlists_list);
    }

    lv_obj_t *list = lv_obj_create(ui->playlists_view);
    ui->playlists_list = list;
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, 326, 225);
    lv_obj_align(list, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(list, 8, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_clickable(list, true);
    home_hold_add_target(&ui->home_hold, list);

    for (size_t index = 0; index < ui->playlists.count; index++)
    {
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_remove_style_all(row);
        lv_obj_set_clickable(row, true);
        lv_obj_set_scrollable(row, false);
        lv_obj_set_size(row, lv_pct(100), 62);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(LIGHT_BLUE), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_user_data(row, &ui->playlists.items[index]);
        lv_obj_add_event_cb(
            row,
            playlist_selected,
            LV_EVENT_SHORT_CLICKED,
            ui);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, ui->playlists.items[index].name);
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(name, lv_pct(80));
        lv_obj_set_style_text_color(name, lv_color_hex(DARK_BLUE_TEXT), 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);

        lv_obj_t *play = create_custom_icon_button(row, LV_SYMBOL_PLAY, play_playlist, ui->playlists.items[index].uri,
                                                   lv_color_hex(DARK_BLUE_TEXT), REGULAR);
        lv_obj_set_size(play, 78, 62);
        lv_obj_align(play, LV_ALIGN_RIGHT_MID, 0, 0);
        lv_obj_set_event_bubble(play, false);
    }
    if (ui->playlists.next_offset > 0)
        create_button(list, "More", page_more, ui);
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
}

static void show_playlists(MusicUi *ui)
{
    reset_music_ui(ui);

    switch (ui->playlists.state)
    {
    case PLAYLISTS_LOADING:
        lv_obj_set_hidden(ui->loading_playlists_view, false);
        break;

    case PLAYLISTS_READY:
        if (ui->playlists.count == 0)
        {
            show_load_message(ui, false, MUSIC_ERROR_NONE);
            break;
        }

        build_playlists_list(ui);
        lv_obj_set_hidden(ui->playlists_view, false);
        break;

    case PLAYLISTS_ERROR:
        show_load_message(ui, false, ui->playlists.error);
        break;

    case PLAYLISTS_IDLE:
        lv_obj_set_hidden(ui->player_view, false);
        break;
    }
}

static void hide_playlists(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    lv_obj_set_hidden(ui->playlists_view, true);
    lv_obj_set_hidden(ui->player_view, false);
}

void create_disconnected_view(MusicUi *ui)
{
    ui->disconnected_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->disconnected_view, true);

    lv_obj_t *title = create_label(ui->disconnected_view, "Not Connected!");
    lv_obj_set_width(title, 350);
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(title, 4, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -62);

    lv_obj_t *subtitle = create_label(ui->disconnected_view, "Please connect to phone to use this app!");
    lv_obj_set_width(subtitle, 350);
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(subtitle, 4, 0);
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, 62);
}

void create_none_view(MusicUi *ui)
{
    ui->none_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->none_view, true);

    lv_obj_t *title = create_label(ui->none_view, "No Music Playing!");
    lv_obj_set_width(title, 350);
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(title, 4, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -62);

    lv_obj_t *subtitle = create_label(ui->none_view, "Start playing music on a connected device!");
    lv_obj_set_width(subtitle, 350);
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(subtitle, 4, 0);
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, 62);
}

void create_loading_view(MusicUi *ui)
{
    ui->loading_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->loading_view, true);

    lv_obj_t *subtitle = create_label(ui->loading_view, "Loading music...");
    lv_obj_set_width(subtitle, 350);
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(subtitle, 4, 0);
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, 0);
}

void create_player_view(MusicUi *ui)
{
    ui->player_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->player_view, true);

    ui->title_label = create_label(ui->player_view, "[Title]");
    lv_obj_set_width(ui->title_label, 340);
    lv_label_set_long_mode(ui->title_label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(ui->title_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->title_label, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(ui->title_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->title_label, 0, 0);
    lv_obj_align(ui->title_label, LV_ALIGN_CENTER, 0, -116);

    ui->subtitle_label = create_label(ui->player_view, "[Album] • [Artist]");
    lv_obj_set_width(ui->subtitle_label, 350);
    lv_label_set_long_mode(ui->subtitle_label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(ui->subtitle_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->subtitle_label, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(ui->subtitle_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->subtitle_label, 0, 0);
    lv_obj_align(ui->subtitle_label, LV_ALIGN_CENTER, 0, -70);

    lv_obj_t *controls_row = lv_obj_create(ui->player_view);
    lv_obj_remove_style_all(controls_row);
    lv_obj_set_clickable(controls_row, false);
    lv_obj_set_scrollable(controls_row, false);
    lv_obj_set_size(controls_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(controls_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(controls_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(controls_row, 16, 0);
    lv_obj_align(controls_row, LV_ALIGN_CENTER, 0, 0);

    ui->previous_icon = create_icon_button(controls_row, LV_SYMBOL_PREV, prev_icon_pressed, ui, LARGE);
    ui->play_icon = create_icon_button(controls_row, LV_SYMBOL_PAUSE, play_icon_pressed, ui, LARGE);
    ui->next_icon = create_icon_button(controls_row, LV_SYMBOL_NEXT, next_icon_pressed, ui, LARGE);

    lv_obj_t *progress_row = lv_obj_create(ui->player_view);
    lv_obj_remove_style_all(progress_row);
    lv_obj_set_clickable(progress_row, false);
    lv_obj_set_scrollable(progress_row, false);
    lv_obj_set_size(progress_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(progress_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(progress_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(progress_row, 8, 0);
    lv_obj_align(progress_row, LV_ALIGN_CENTER, 0, 62);

    ui->current_time_label = create_label(progress_row, "00:00");
    lv_label_set_long_mode(ui->current_time_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(ui->current_time_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->current_time_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(ui->current_time_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->current_time_label, 4, 0);
    lv_obj_set_width(ui->current_time_label, 85);

    lv_obj_t *bar_back = lv_obj_create(progress_row);
    lv_obj_remove_style_all(bar_back);
    lv_obj_set_size(bar_back, 194, 8);
    lv_obj_set_style_bg_color(bar_back, lv_color_hex(RING), 0);
    lv_obj_set_style_bg_opa(bar_back, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bar_back, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_clickable(bar_back, false);

    ui->progress_bar = lv_obj_create(bar_back);
    lv_obj_remove_style_all(ui->progress_bar);
    lv_obj_set_size(ui->progress_bar, 136, 8);
    lv_obj_set_style_bg_color(ui->progress_bar, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(ui->progress_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ui->progress_bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_clickable(ui->progress_bar, false);

    ui->total_length_label = create_label(progress_row, "99:99");
    lv_label_set_long_mode(ui->total_length_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(ui->total_length_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->total_length_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(ui->total_length_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->total_length_label, 4, 0);
    lv_obj_set_width(ui->total_length_label, 85);

    lv_obj_t *lower_controls_row = lv_obj_create(ui->player_view);
    lv_obj_remove_style_all(lower_controls_row);
    lv_obj_set_clickable(lower_controls_row, false);
    lv_obj_set_scrollable(lower_controls_row, false);
    lv_obj_set_size(lower_controls_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(lower_controls_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(lower_controls_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(lower_controls_row, -4, 0);
    lv_obj_align(lower_controls_row, LV_ALIGN_CENTER, 0, 124);

    ui->volume_down_icon = create_icon_button(lower_controls_row, LV_SYMBOL_VOLUME_MID, volume_down_pressed, ui, MEDIUM);

    ui->shuffle_icon = create_icon_button(lower_controls_row, LV_SYMBOL_SHUFFLE, shuffle_icon_pressed, ui, MEDIUM);
    ui->shuffle_indicator = lv_obj_create(ui->shuffle_icon);
    lv_obj_remove_style_all(ui->shuffle_indicator);
    lv_obj_set_clickable(ui->shuffle_indicator, false);
    lv_obj_set_size(ui->shuffle_indicator, 8, 8);
    lv_obj_set_style_radius(ui->shuffle_indicator, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui->shuffle_indicator, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(ui->shuffle_indicator, LV_OPA_COVER, 0);
    lv_obj_align(ui->shuffle_indicator, LV_ALIGN_CENTER, 0, 29);

    ui->repeat_icon = lv_button_create(lower_controls_row);
    lv_obj_remove_style_all(ui->repeat_icon);
    lv_obj_set_size(ui->repeat_icon, ICON_BUTTON_MEDIUM_SIZE, ICON_BUTTON_MEDIUM_SIZE);
    lv_obj_add_event_cb(ui->repeat_icon, repeat_icon_pressed, LV_EVENT_SHORT_CLICKED, ui);

    ui->repeat_glyph = lv_image_create(ui->repeat_icon);
    lv_obj_set_style_image_recolor_opa(ui->repeat_glyph, LV_OPA_COVER, 0);
    lv_obj_center(ui->repeat_glyph);

    ui->repeat_indicator = lv_obj_create(ui->repeat_icon);
    lv_obj_remove_style_all(ui->repeat_indicator);
    lv_obj_set_clickable(ui->repeat_indicator, false);
    lv_obj_set_size(ui->repeat_indicator, 8, 8);
    lv_obj_set_style_radius(ui->repeat_indicator, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui->repeat_indicator, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(ui->repeat_indicator, LV_OPA_COVER, 0);
    lv_obj_align(ui->repeat_indicator, LV_ALIGN_CENTER, 0, 29);

    ui->volume_up_icon = create_icon_button(lower_controls_row, LV_SYMBOL_VOLUME_MAX, volume_up_pressed, ui, MEDIUM);

    ui->playlist_icon = create_icon_button(ui->player_view, LV_SYMBOL_LIST, playlist_pressed, ui, REGULAR);
    lv_obj_align(ui->playlist_icon, LV_ALIGN_CENTER, 0, 179);
    update_control_icons(ui);
}

void create_loading_playlists_view(MusicUi *ui)
{
    ui->loading_playlists_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->loading_playlists_view, true);

    lv_obj_t *label = create_label(
        ui->loading_playlists_view, "Loading playlists...");
    lv_obj_center(label);
}

void create_playlists_view(MusicUi *ui)
{
    ui->playlists_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->playlists_view, true);

    lv_obj_t *label = create_label(
        ui->playlists_view, "Playlists");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 62);

    lv_obj_t *back = create_icon_button(ui->playlists_view, LV_SYMBOL_LEFT, hide_playlists, ui, REGULAR);
    lv_obj_align(back, LV_ALIGN_CENTER, 0, 134);
}

void create_loading_tracks_view(MusicUi *ui)
{
    ui->loading_tracks_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->loading_tracks_view, true);

    lv_obj_t *label = create_label(
        ui->loading_tracks_view, "Loading tracks...");
    lv_obj_center(label);
}

void create_tracks_view(MusicUi *ui)
{
    ui->tracks_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->tracks_view, true);

    ui->tracks_title = create_label(
        ui->tracks_view, "Tracks");
    lv_obj_set_width(ui->tracks_title, 311);
    lv_label_set_long_mode(ui->tracks_title, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);

    lv_obj_align(ui->tracks_title, LV_ALIGN_TOP_MID, 0, 62);

    lv_obj_t *back = create_icon_button(ui->tracks_view, LV_SYMBOL_LEFT, hide_tracks, ui, REGULAR);
    lv_obj_align(back, LV_ALIGN_CENTER, 0, 134);
}

void music_ui_create(MusicUi *ui, const UiScreens *screens)
{
    ui->screens = screens;
    lv_obj_t *screen = screens->music;
    lv_obj_t *face = create_round_screen_background(screen);

    lv_display_t *display = lv_obj_get_display(screen);
    int32_t diameter = LV_MIN(lv_display_get_horizontal_resolution(display),
                              lv_display_get_vertical_resolution(display));

    create_player_view(ui);
    create_disconnected_view(ui);
    create_none_view(ui);
    create_loading_view(ui);
    create_loading_playlists_view(ui);
    create_playlists_view(ui);
    create_loading_tracks_view(ui);
    create_tracks_view(ui);
    create_load_message_view(ui);
    home_hold_attach(&ui->home_hold, face, screens);

    lv_obj_add_event_cb(screen, music_ui_loaded, LV_EVENT_SCREEN_LOADED, ui);
}
