#include "voice_ui.h"
#include "voice_service.h"
#include "friend_service.h"

#include <string.h>

#define AVATARS_PER_PAGE 3
#define RECORD_RED 0xDA354B

static void show_inbox(VoiceUi *ui, const char *message);

static void set_icon(lv_obj_t *button, const char *icon)
{
    lv_label_set_text(lv_obj_get_child(button, 0), icon);
}

static size_t selected_friends(VoiceUi *ui, unsigned *ids)
{
    size_t count = 0;
    for (size_t i = 0; i < ui->friends.count; i++)
    {
        if (ui->selected[i])
            ids[count++] = ui->friends.items[i].id;
    }
    return count;
}

static void set_selected(lv_obj_t *avatar, bool selected)
{
    lv_obj_t *circle = lv_obj_get_child(avatar, 0);
    lv_obj_set_style_border_width(circle, selected ? 4 : 0, 0);
    lv_obj_set_style_bg_color(circle, lv_color_hex(selected ? 0x18725F : DARK_BLUE), 0);
}

static void avatar_pressed(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    lv_obj_t *avatar = lv_event_get_current_target(event);
    size_t index = ui->offset + lv_obj_get_index(avatar);
    if (ui->picking)
    {
        ui->selected[index] = !ui->selected[index];
        set_selected(avatar, ui->selected[index]);
        unsigned ids[MAX_FRIENDS];
        size_t count = selected_friends(ui, ids);
        lv_obj_set_state(ui->send, LV_STATE_DISABLED, !count);
        lv_label_set_text_fmt(ui->status, "%u selected", (unsigned)count);
        return;
    }

    const VoiceNote *note = &ui->inbox.items[index];
    if (!voice_service_play(note))
    {
        lv_label_set_text(ui->status, "Can't play note");
        return;
    }
    ui->playing = note;
    lv_label_set_text(ui->title, "Playing");
    lv_label_set_text(ui->status, friend_service_find(&ui->friends, note->sender_id)->name);
    lv_obj_set_hidden(ui->record, true);
    lv_obj_set_hidden(ui->stop, false);
    lv_obj_align(ui->stop, LV_ALIGN_CENTER, 0, 110);
    lv_timer_resume(ui->timer);
}

static void build_avatars(VoiceUi *ui)
{
    lv_obj_t *list = ui->avatars;
    lv_obj_clean(list);
    size_t count = ui->picking ? ui->friends.count : ui->inbox.count;
    size_t end = LV_MIN(count, ui->offset + AVATARS_PER_PAGE);
    lv_obj_set_hidden(ui->previous, !ui->offset);
    lv_obj_set_hidden(ui->next, end == count);
    lv_obj_set_width(list, (end - ui->offset) * 104);
    lv_obj_set_hidden(list, !count);
    for (size_t i = ui->offset; i < end; i++)
    {
        const Friend *person = ui->picking ? &ui->friends.items[i] :
            friend_service_find(&ui->friends, ui->inbox.items[i].sender_id);
        lv_obj_t *avatar = lv_button_create(list);
        lv_obj_remove_style_all(avatar);
        lv_obj_set_size(avatar, 104, 120);
        lv_obj_add_event_cb(avatar, avatar_pressed, LV_EVENT_SHORT_CLICKED, ui);
        home_hold_add_target(&ui->home_hold, avatar);
        lv_obj_set_style_opa(avatar, LV_OPA_70, LV_STATE_PRESSED);

        lv_obj_t *circle = lv_obj_create(avatar);
        lv_obj_remove_style_all(circle);
        lv_obj_set_clickable(circle, false);
        lv_obj_set_scrollable(circle, false);
        lv_obj_set_size(circle, 80, 80);
        lv_obj_align(circle, LV_ALIGN_TOP_MID, 0, 2);
        lv_obj_set_style_bg_opa(circle, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(circle, lv_color_hex(DARK_BLUE), 0);
        lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_color(circle, lv_color_white(), 0);
        if (ui->picking)
            set_selected(avatar, ui->selected[i]);
        else
            lv_obj_set_style_border_width(circle, 4, 0);

        lv_obj_t *initial = create_label(circle, person->name);
        lv_label_cut_text(initial, 1, sizeof person->name);
        lv_obj_set_style_text_font(initial, &lv_font_montserrat_40, 0);
        lv_obj_set_style_text_letter_space(initial, 0, 0);
        lv_obj_center(initial);

        lv_obj_t *name = create_label(avatar, person->name);
        lv_obj_set_width(name, 100);
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_letter_space(name, 0, 0);
        lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -6);
    }
}

static void change_page(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    if (lv_event_get_current_target(event) == ui->next)
        ui->offset += AVATARS_PER_PAGE;
    else
        ui->offset -= AVATARS_PER_PAGE;
    build_avatars(ui);
}

static void show_inbox(VoiceUi *ui, const char *message)
{
    voice_service_reset();
    lv_timer_pause(ui->timer);
    ui->playing = NULL;
    ui->picking = false;
    ui->offset = 0;
    ui->inbox.count = 0;
    if (!friend_service_fetch_friends(&ui->friends))
        message = "Can't load friends";
    else if (!voice_service_fetch_pending(&ui->inbox, &ui->friends))
        message = "Can't load notes";

    lv_label_set_text(ui->title, "Voice notes");
    lv_label_set_text(ui->status, message ? message : ui->inbox.count ? "Tap to listen" : "No unread notes");
    lv_obj_set_hidden(ui->record, false);
    lv_obj_set_hidden(ui->pause, true);
    lv_obj_set_hidden(ui->stop, true);
    lv_obj_set_hidden(ui->preview, true);
    lv_obj_set_hidden(ui->send, true);
    lv_obj_set_hidden(ui->cancel, true);
    build_avatars(ui);
    lv_obj_align(ui->record, LV_ALIGN_CENTER, 0, ui->inbox.count ? 110 : 18);
}

static void finish_recording(VoiceUi *ui)
{
    voice_service_stop();
    lv_timer_pause(ui->timer);
    if (!voice_service_duration_ms())
    {
        show_inbox(ui, "No audio captured");
        return;
    }
    friend_service_fetch_friends(&ui->friends);
    ui->picking = true;
    ui->offset = 0;
    memset(ui->selected, 0, sizeof ui->selected);
    lv_label_set_text(ui->title, "Send to");
    lv_label_set_text(ui->status, ui->friends.count ? "Select friends" : "No friends");
    lv_obj_set_hidden(ui->pause, true);
    lv_obj_set_hidden(ui->stop, true);
    lv_obj_set_hidden(ui->preview, false);
    set_icon(ui->preview, LV_SYMBOL_PLAY);
    lv_obj_set_hidden(ui->send, false);
    lv_obj_set_state(ui->send, LV_STATE_DISABLED, true);
    build_avatars(ui);
}

static void update_voice(lv_timer_t *timer)
{
    VoiceUi *ui = lv_timer_get_user_data(timer);
    if (ui->playing || ui->picking)
    {
        if (voice_service_playing())
            return;
        voice_service_stop();
        lv_timer_pause(timer);
        if (ui->playing)
            show_inbox(ui, voice_service_mark_read(ui->playing) ? NULL : "Still unread");
        else
            set_icon(ui->preview, LV_SYMBOL_PLAY);
        return;
    }

    unsigned seconds = voice_service_duration_ms() / 1000;
    lv_label_set_text_fmt(ui->status, "0:%02u / 0:%02u", seconds, VOICE_MAX_SECONDS);
    if (seconds >= VOICE_MAX_SECONDS)
        finish_recording(ui);
}

static void record_pressed(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    if (!voice_service_start_recording())
    {
        lv_label_set_text(ui->status, "Mic unavailable");
        return;
    }
    ui->paused = false;
    lv_label_set_text(ui->title, "Recording");
    lv_obj_set_hidden(ui->avatars, true);
    lv_obj_set_hidden(ui->next, true);
    lv_obj_set_hidden(ui->previous, true);
    lv_obj_set_hidden(ui->record, true);
    lv_obj_set_hidden(ui->pause, false);
    lv_obj_set_hidden(ui->stop, false);
    lv_obj_set_hidden(ui->cancel, false);
    lv_obj_align(ui->stop, LV_ALIGN_CENTER, 62, 0);
    set_icon(ui->pause, LV_SYMBOL_PAUSE);
    lv_timer_resume(ui->timer);
    update_voice(ui->timer);
}

static void pause_pressed(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    ui->paused = !ui->paused;
    voice_service_pause(ui->paused);
    lv_label_set_text(ui->title, ui->paused ? "Paused" : "Recording");
    set_icon(ui->pause, ui->paused ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE);
}

static void stop_pressed(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    if (ui->playing)
        show_inbox(ui, NULL);
    else
        finish_recording(ui);
}

static void preview_pressed(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    if (voice_service_playing())
    {
        voice_service_stop();
        update_voice(ui->timer);
    }
    else if (voice_service_play(NULL))
    {
        set_icon(ui->preview, LV_SYMBOL_STOP);
        lv_timer_resume(ui->timer);
    }
    else
        lv_label_set_text(ui->status, "Can't play note");
}

static void cancel_pressed(lv_event_t *event)
{
    show_inbox(lv_event_get_user_data(event), NULL);
}

static bool same_friends(const FriendCollection *a, const FriendCollection *b)
{
    if (a->count != b->count) return false;
    for (size_t i = 0; i < a->count; i++)
        if (a->items[i].id != b->items[i].id ||
            strcmp(a->items[i].name, b->items[i].name)) return false;
    return true;
}

static void send_pressed(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    unsigned ids[MAX_FRIENDS];
    size_t count = selected_friends(ui, ids);
    FriendCollection current;
    if (!friend_service_fetch_friends(&current) || !same_friends(&ui->friends, &current))
    {
        finish_recording(ui);
        lv_label_set_text(ui->status, "Check recipients again");
        return;
    }
    if (voice_service_save(ids, count))
        show_inbox(ui, "Queued");
    else
        lv_label_set_text(ui->status, "Save failed. Retry");
}

static void open_alert(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    const UiScreens *screens = ui->home_hold.screens;
    lv_obj_set_hidden(ui->alert, true);
    // Never navigate away from a recording, a game or another active task.
    if (lv_screen_active() == screens->home)
        screens->open_screen(screens->voice, 0);
}

static void poll_inbox(lv_timer_t *timer)
{
    VoiceUi *ui = lv_timer_get_user_data(timer);
    const UiScreens *screens = ui->home_hold.screens;
    bool idle = lv_screen_active() == screens->voice &&
        !ui->playing && !ui->picking && lv_timer_get_paused(ui->timer);
    FriendCollection current;
    friend_service_fetch_friends(&current);
    if (lv_screen_active() == screens->voice && !same_friends(&ui->friends, &current))
    {
        if (idle) show_inbox(ui, NULL);
        else if (ui->picking)
        {
            finish_recording(ui);
            lv_label_set_text(ui->status, "Check recipients again");
        }
        else if (ui->playing && !friend_service_find(&current, ui->playing->sender_id))
            show_inbox(ui, NULL);
    }

    if (!lv_obj_is_hidden(ui->alert))
    {
        if (lv_tick_elaps(ui->alert_started) >= 2500 || !current.count)
            lv_obj_set_hidden(ui->alert, true);
        return;
    }
    if (lv_screen_active() == screens->voice && !idle) return;
    if (!voice_service_take_alert(&current)) return;
    if (idle) show_inbox(ui, NULL);
    ui->alert_started = lv_tick_get();
    lv_obj_set_hidden(ui->alert, false);
}

static void voice_loaded(lv_event_t *event)
{
    show_inbox(lv_event_get_user_data(event), NULL);
}

static void voice_unloaded(lv_event_t *event)
{
    VoiceUi *ui = lv_event_get_user_data(event);
    lv_timer_pause(ui->timer);
    voice_service_reset();
}

static lv_obj_t *round_button(lv_obj_t *screen, VoiceUi *ui, const char *icon,
                              lv_event_cb_t callback, int x, int y, uint32_t color)
{
    lv_obj_t *button = create_icon_button(screen, icon, callback, ui, MEDIUM);
    lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(color), 0);
    lv_obj_set_style_opa(button, LV_OPA_70, LV_STATE_PRESSED);
    lv_obj_set_style_opa(button, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_align(button, LV_ALIGN_CENTER, x, y);
    return button;
}

void voice_ui_create(VoiceUi *ui, const UiScreens *screens)
{
    lv_obj_t *screen = screens->voice;
    lv_obj_t *face = create_round_screen_background(screen);
    ui->title = create_label(screen, "");
    lv_obj_set_style_text_font(ui->title, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_color(ui->title, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_set_style_text_letter_space(ui->title, 0, 0);
    lv_obj_align(ui->title, LV_ALIGN_CENTER, 0, -141);

    ui->status = create_label(screen, "");
    lv_obj_set_width(ui->status, 310);
    lv_label_set_long_mode(ui->status, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_letter_space(ui->status, 0, 0);
    lv_obj_set_style_text_font(ui->status, &lv_font_montserrat_24, 0);
    lv_obj_align(ui->status, LV_ALIGN_CENTER, 0, -96);

    ui->avatars = lv_obj_create(screen);
    lv_obj_remove_style_all(ui->avatars);
    lv_obj_set_height(ui->avatars, 120);
    lv_obj_align(ui->avatars, LV_ALIGN_CENTER, 0, -12);
    lv_obj_set_flex_flow(ui->avatars, LV_FLEX_FLOW_ROW);
    lv_obj_set_scrollable(ui->avatars, false);
    ui->previous = create_icon_button(screen, LV_SYMBOL_LEFT, change_page, ui, MEDIUM);
    ui->next = create_icon_button(screen, LV_SYMBOL_RIGHT, change_page, ui, MEDIUM);
    lv_obj_set_size(ui->previous, 44, 76);
    lv_obj_set_size(ui->next, 44, 76);
    lv_obj_align(ui->previous, LV_ALIGN_CENTER, -178, -30);
    lv_obj_align(ui->next, LV_ALIGN_CENTER, 178, -30);
    ui->record = round_button(screen, ui, "", record_pressed, 0, 90, RECORD_RED);
    lv_obj_set_size(ui->record, 104, 104);
    lv_obj_set_style_border_width(ui->record, 7, 0);
    lv_obj_set_style_border_color(ui->record, lv_color_white(), 0);
    ui->pause = round_button(screen, ui, LV_SYMBOL_PAUSE, pause_pressed, -62, 0, DARK_BLUE);
    ui->stop = round_button(screen, ui, LV_SYMBOL_STOP, stop_pressed, 62, 0, RECORD_RED);
    ui->cancel = round_button(screen, ui, LV_SYMBOL_CLOSE, cancel_pressed, 0, 106, DARK_BLUE);
    ui->preview = round_button(screen, ui, LV_SYMBOL_PLAY, preview_pressed, -104, 106, DARK_BLUE);
    ui->send = round_button(screen, ui, LV_SYMBOL_OK, send_pressed, 104, 106, DARK_BLUE);

    home_hold_attach(&ui->home_hold, face, screens);
    home_hold_add_target(&ui->home_hold, ui->avatars);
    ui->alert = create_button(lv_layer_top(), "New voice note", open_alert, ui);
    lv_obj_set_size(ui->alert, 238, 52);
    lv_obj_align(ui->alert, LV_ALIGN_CENTER, 0, -156);
    lv_obj_set_style_radius(ui->alert, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui->alert, lv_color_hex(DARK_BLUE), 0);
    lv_obj_set_style_text_font(ui->alert, &lv_font_montserrat_24, 0);
    lv_obj_set_hidden(ui->alert, true);
    lv_timer_create(poll_inbox, 500, ui);
    ui->timer = lv_timer_create(update_voice, 100, ui);
    lv_timer_pause(ui->timer);
    lv_obj_add_event_cb(screen, voice_loaded, LV_EVENT_SCREEN_LOADED, ui);
    lv_obj_add_event_cb(screen, voice_unloaded, LV_EVENT_SCREEN_UNLOAD_START, ui);
}
