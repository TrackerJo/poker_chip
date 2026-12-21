#include "retro_app_ui.h"
#include "retro_feed_ui.h"
#include <stdio.h>

static void show_friends(RetroAppUi *ui);

static bool show_friend(RetroAppUi *ui, const char *name)
{
    if (!ui->player_ready)
        return false;

    snprintf(ui->feed.friend_name, sizeof ui->feed.friend_name, "%s", name);
    ui->feed.next = 0;
    bool loaded = retro_feed_ui_reload(ui->screens->retro);
    lv_obj_set_hidden(ui->picker, true);
    retro_feed_ui_set_paused(ui->screens->retro, false);
    return loaded;
}

static void friend_clicked(lv_event_t *event)
{
    RetroAppUi *ui = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_target_obj(event);
    const char *name = lv_label_get_text(lv_obj_get_child(button, 0));
    show_friend(ui, name);
    lv_event_stop_bubbling(event);
}

static void caption_clicked(lv_event_t *event)
{
    show_friends(lv_event_get_user_data(event));
    lv_event_stop_bubbling(event);
}

static void show_friends(RetroAppUi *ui)
{
    home_hold_cancel(&ui->home_hold);
    if (ui->player_ready)
        retro_feed_ui_set_paused(ui->screens->retro, true);

    lv_obj_clean(ui->friend_list);
    char names[RETRO_FEED_MAX_FRIENDS][RETRO_FEED_FRIEND_NAME_SIZE];
    size_t count = retro_feed_files_friends(&ui->feed, names, RETRO_FEED_MAX_FRIENDS);
    if (count == 0) {
        lv_obj_t *empty = create_label(ui->friend_list, "No photos yet");
        lv_obj_set_width(empty, lv_pct(100));
    }
    for (size_t i = 0; i < count; i++) {
        lv_obj_t *button = lv_button_create(ui->friend_list);
        lv_obj_set_width(button, lv_pct(100));
        lv_obj_set_height(button, 36);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x193b32), 0);
        lv_obj_set_style_border_width(button, 0, 0);
        lv_obj_set_style_radius(button, 8, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_set_event_bubble(button, true);
        lv_obj_add_event_cb(button, friend_clicked, LV_EVENT_SHORT_CLICKED, ui);
        lv_obj_t *label = create_label(button, names[i]);
        lv_obj_set_style_text_letter_space(label, 0, 0);
        lv_obj_set_width(label, lv_pct(100));
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_center(label);
    }
    lv_obj_scroll_to_y(ui->friend_list, 0, LV_ANIM_OFF);
    lv_obj_set_hidden(ui->picker, false);
}

static void screen_loaded(lv_event_t *event)
{
    RetroAppUi *ui = lv_event_get_user_data(event);
    home_hold_cancel(&ui->home_hold);
    if (!ui->player_ready)
        return;

    if (ui->feed.friend_name[0] != '\0' && retro_feed_ui_reload(ui->screens->retro)) {
        lv_obj_set_hidden(ui->picker, true);
        retro_feed_ui_set_paused(ui->screens->retro, false);
        return;
    }

    char names[RETRO_FEED_MAX_FRIENDS][RETRO_FEED_FRIEND_NAME_SIZE];
    size_t count = retro_feed_files_friends(&ui->feed, names, RETRO_FEED_MAX_FRIENDS);
    for (size_t i = 0; i < count; i++) {
        if (show_friend(ui, names[i]))
            return;
    }

    show_friends(ui);
}

static void hold_started(lv_event_t *event)
{
    RetroAppUi *ui = lv_event_get_user_data(event);
    home_hold_start(&ui->home_hold, lv_event_get_indev(event));
}

static void hold_cancelled(lv_event_t *event)
{
    RetroAppUi *ui = lv_event_get_user_data(event);
    home_hold_cancel(&ui->home_hold);
}

void retro_app_ui_create(RetroAppUi *ui, const UiScreens *screens, const char *feed_directory)
{
    *ui = (RetroAppUi){
        .screens = screens,
        .feed = { .directory = feed_directory },
    };
    lv_obj_t *screen = screens->retro;
    ui->player_ready = retro_feed_ui_create(screen, retro_feed_files_next, &ui->feed, 8000);
    if (!ui->player_ready) {
        lv_obj_set_style_bg_color(screen, lv_color_hex(0x729adb), 0);
        lv_obj_t *error = create_label(screen, "Unable to load Retro");
        lv_obj_center(error);
    }

    ui->picker = lv_obj_create(screen);
    lv_obj_remove_style_all(ui->picker);
    lv_obj_set_size(ui->picker, DISPLAY_SIZE, DISPLAY_SIZE);
    lv_obj_set_style_bg_color(ui->picker, lv_color_hex(0x729adb), 0);
    lv_obj_set_style_bg_opa(ui->picker, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ui->picker, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_scrollable(ui->picker, false);
    lv_obj_set_event_bubble(ui->picker, true);

    lv_obj_t *title = create_label(ui->picker, "Friends");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 28);

    ui->friend_list = lv_obj_create(ui->picker);
    lv_obj_remove_style_all(ui->friend_list);
    lv_obj_set_size(ui->friend_list, 174, 128);
    lv_obj_align(ui->friend_list, LV_ALIGN_TOP_MID, 0, 58);
    lv_obj_set_flex_flow(ui->friend_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(ui->friend_list, 6, 0);
    lv_obj_set_event_bubble(ui->friend_list, true);

    home_hold_create(&ui->home_hold, screen, screens);
    lv_obj_add_event_cb(screen, hold_started, LV_EVENT_LONG_PRESSED, ui);
    lv_obj_add_event_cb(screen, hold_cancelled, LV_EVENT_RELEASED, ui);
    lv_obj_add_event_cb(screen, hold_cancelled, LV_EVENT_PRESS_LOST, ui);
    lv_obj_add_event_cb(screen, hold_cancelled, LV_EVENT_SCREEN_UNLOADED, ui);
    lv_obj_add_event_cb(screen, hold_cancelled, LV_EVENT_SCROLL_BEGIN, ui);
    lv_obj_add_event_cb(screen, screen_loaded, LV_EVENT_SCREEN_LOADED, ui);
    if (ui->player_ready) {
        retro_feed_ui_set_caption_action(screen, caption_clicked, ui);
        retro_feed_ui_set_paused(screen, true);
    }
    lv_obj_set_hidden(ui->picker, true);
}
