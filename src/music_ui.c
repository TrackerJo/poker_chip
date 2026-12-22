#include "music_ui.h"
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

static void play_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    ui->music_state.player.state = ui->music_state.player.state == PLAYING ? PAUSED : PLAYING;
    update_control_icons(ui);
}

static void next_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    ui->music_state.queue.index = (ui->music_state.queue.index + 1) % ui->music_state.queue.count;
    ui->music_state.track = mock_tracks[ui->music_state.queue.index];
    update_control_icons(ui);
}

static void prev_icon_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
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
}

static void volume_down_pressed(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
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

    lv_obj_set_size(ui->progress_bar, ui->music_state.player.elapsedSeconds / ui->music_state.track.durationSeconds * 100, 4);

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
}

static void music_ui_loaded(lv_event_t *event)
{
    MusicUi *ui = lv_event_get_user_data(event);
    fprintf(stderr, "Music screen loaded\n");
    reset_music_ui(ui);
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

void create_disconnected_view(MusicUi *ui)
{
    ui->disconnected_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->disconnected_view, true);

    lv_obj_t *title = create_label(ui->disconnected_view, "Not Connected!");
    lv_obj_set_width(title, 180);
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -32);

    lv_obj_t *subtitle = create_label(ui->disconnected_view, "Please connect to phone to use this app!");
    lv_obj_set_width(subtitle, 180);
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(subtitle, 2, 0);
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, 32);
}

void create_none_view(MusicUi *ui)
{
    ui->none_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->none_view, true);

    lv_obj_t *title = create_label(ui->none_view, "No Music Playing!");
    lv_obj_set_width(title, 180);
    lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -32);

    lv_obj_t *subtitle = create_label(ui->none_view, "Start playing music on a connected device!");
    lv_obj_set_width(subtitle, 180);
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(subtitle, 2, 0);
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, 32);
}

void create_loading_view(MusicUi *ui)
{
    ui->loading_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->loading_view, true);

    lv_obj_t *subtitle = create_label(ui->loading_view, "Loading music...");
    lv_obj_set_width(subtitle, 180);
    lv_label_set_long_mode(subtitle, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(subtitle, 2, 0);
    lv_obj_align(subtitle, LV_ALIGN_CENTER, 0, 0);
}

void create_player_view(MusicUi *ui)
{
    ui->player_view = create_view(ui->screens->music);
    lv_obj_set_hidden(ui->player_view, true);

    ui->title_label = create_label(ui->player_view, "[Title]");
    lv_obj_set_width(ui->title_label, 180);
    lv_label_set_long_mode(ui->title_label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(ui->title_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->title_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(ui->title_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->title_label, 2, 0);
    lv_obj_align(ui->title_label, LV_ALIGN_CENTER, 0, -60);

    ui->subtitle_label = create_label(ui->player_view, "[Album] • [Artist]");
    lv_obj_set_width(ui->subtitle_label, 180);
    lv_label_set_long_mode(ui->subtitle_label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    lv_obj_set_style_text_align(ui->subtitle_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->subtitle_label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ui->subtitle_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->subtitle_label, 2, 0);
    lv_obj_align(ui->subtitle_label, LV_ALIGN_CENTER, 0, -36);

    lv_obj_t *controls_row = lv_obj_create(ui->player_view);
    lv_obj_remove_style_all(controls_row);
    lv_obj_set_clickable(controls_row, false);
    lv_obj_set_scrollable(controls_row, false);
    lv_obj_set_size(controls_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(controls_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(controls_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(controls_row, 8, 0);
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
    lv_obj_set_style_pad_column(progress_row, 4, 0);
    lv_obj_align(progress_row, LV_ALIGN_CENTER, 0, 32);

    ui->current_time_label = create_label(progress_row, "00:00");
    lv_label_set_long_mode(ui->current_time_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(ui->current_time_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->current_time_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui->current_time_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->current_time_label, 2, 0);
    lv_obj_set_width(ui->current_time_label, 44);

    lv_obj_t *bar_back = lv_obj_create(progress_row);
    lv_obj_remove_style_all(bar_back);
    lv_obj_set_size(bar_back, 100, 4);
    lv_obj_set_style_bg_color(bar_back, lv_color_hex(RING), 0);
    lv_obj_set_style_bg_opa(bar_back, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(bar_back, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_clickable(bar_back, false);

    ui->progress_bar = lv_obj_create(bar_back);
    lv_obj_remove_style_all(ui->progress_bar);
    lv_obj_set_size(ui->progress_bar, 70, 4);
    lv_obj_set_style_bg_color(ui->progress_bar, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(ui->progress_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ui->progress_bar, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_clickable(ui->progress_bar, false);

    ui->total_length_label = create_label(progress_row, "99:99");
    lv_label_set_long_mode(ui->total_length_label, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(ui->total_length_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->total_length_label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(ui->total_length_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(ui->total_length_label, 2, 0);
    lv_obj_set_width(ui->total_length_label, 44);

    lv_obj_t *lower_controls_row = lv_obj_create(ui->player_view);
    lv_obj_remove_style_all(lower_controls_row);
    lv_obj_set_clickable(lower_controls_row, false);
    lv_obj_set_scrollable(lower_controls_row, false);
    lv_obj_set_size(lower_controls_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(lower_controls_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(lower_controls_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(lower_controls_row, -2, 0);
    lv_obj_align(lower_controls_row, LV_ALIGN_CENTER, 0, 64);

    ui->volume_down_icon = create_icon_button(lower_controls_row, LV_SYMBOL_VOLUME_MID, volume_down_pressed, ui, MEDIUM);

    ui->shuffle_icon = create_icon_button(lower_controls_row, LV_SYMBOL_SHUFFLE, shuffle_icon_pressed, ui, MEDIUM);
    ui->shuffle_indicator = lv_obj_create(ui->shuffle_icon);
    lv_obj_remove_style_all(ui->shuffle_indicator);
    lv_obj_set_clickable(ui->shuffle_indicator, false);
    lv_obj_set_size(ui->shuffle_indicator, 4, 4);
    lv_obj_set_style_radius(ui->shuffle_indicator, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui->shuffle_indicator, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(ui->shuffle_indicator, LV_OPA_COVER, 0);
    lv_obj_align(ui->shuffle_indicator, LV_ALIGN_CENTER, 0, 15);

    ui->repeat_icon = lv_button_create(lower_controls_row);
    lv_obj_remove_style_all(ui->repeat_icon);
    lv_obj_set_size(ui->repeat_icon, ICON_BUTTON_MEDIUM_SIZE, ICON_BUTTON_MEDIUM_SIZE);
    lv_obj_add_event_cb(ui->repeat_icon, repeat_icon_pressed, LV_EVENT_CLICKED, ui);

    ui->repeat_glyph = lv_image_create(ui->repeat_icon);
    lv_obj_set_style_image_recolor_opa(ui->repeat_glyph, LV_OPA_COVER, 0);
    lv_obj_center(ui->repeat_glyph);

    ui->repeat_indicator = lv_obj_create(ui->repeat_icon);
    lv_obj_remove_style_all(ui->repeat_indicator);
    lv_obj_set_clickable(ui->repeat_indicator, false);
    lv_obj_set_size(ui->repeat_indicator, 4, 4);
    lv_obj_set_style_radius(ui->repeat_indicator, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui->repeat_indicator, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(ui->repeat_indicator, LV_OPA_COVER, 0);
    lv_obj_align(ui->repeat_indicator, LV_ALIGN_CENTER, 0, 15);

    ui->volume_up_icon = create_icon_button(lower_controls_row, LV_SYMBOL_VOLUME_MAX, volume_up_pressed, ui, MEDIUM);

    update_control_icons(ui);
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
    home_hold_attach(&ui->home_hold, face, screens);

    lv_obj_add_event_cb(screen, music_ui_loaded, LV_EVENT_SCREEN_LOADED, ui);
}
