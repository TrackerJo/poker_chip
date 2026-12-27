#include "alarm_ui.h"

#include <string.h>

static const unsigned presets[] = {30, 60, 300};

static bool is_preset(unsigned seconds)
{
    for (unsigned i = 0; i < sizeof presets / sizeof presets[0]; i++)
        if (seconds == presets[i])
            return true;
    return false;
}

static void show_view(AlarmUi *ui, lv_obj_t *view)
{
    lv_obj_set_hidden(ui->picker, view != ui->picker);
    lv_obj_set_hidden(ui->custom, view != ui->custom);
    lv_obj_set_hidden(ui->active, view != ui->active);
}

static void set_duration(lv_obj_t *label, unsigned seconds)
{
    lv_label_set_text_fmt(label, "%02u:%02u", seconds / 60, seconds % 60);
}

static void show_picker(AlarmUi *ui)
{
    show_view(ui, ui->picker);
    lv_obj_set_hidden(ui->back, !ui->state.count);
    lv_label_set_text(ui->empty, ui->save_failed ? "Changes not saved" : "No recent alarms");
    lv_obj_set_hidden(ui->empty, !ui->save_failed && ui->state.recent[0] != 0);
    unsigned count = 0;
    while (!ui->save_failed && count < RECENT_ALARMS && ui->state.recent[count])
        count++;
    for (unsigned i = 0; i < RECENT_ALARMS; i++)
    {
        lv_obj_set_hidden(ui->recent[i], i >= count);
        if (i < count)
        {
            set_duration(lv_obj_get_child(ui->recent[i], 0), ui->state.recent[i]);
            lv_obj_align(ui->recent[i], LV_ALIGN_CENTER, ((int)i * 2 + 1 - (int)count) * 55, -82);
        }
    }
}

static unsigned seconds_left(const Alarm *alarm, int64_t now)
{
    int64_t left = alarm->deadline_ms - now;
    return left <= 0 ? 0 : (unsigned)((LV_MIN(left, alarm->seconds * 1000) + 999) / 1000);
}

static void show_active(AlarmUi *ui)
{
    show_view(ui, ui->active);
    const Alarm *alarm = &ui->state.items[ui->index];
    unsigned seconds = seconds_left(alarm, alarm_service_now_ms());
    ui->displayed_seconds = seconds;
    const char *title = alarm->mode == FOCUS ? "Focus" : alarm->mode == BREAK ? "Break" : "Alarm";
    lv_label_set_text(ui->title, seconds ? title : alarm->mode == FOCUS ? "Focus done" :
                      alarm->mode == BREAK ? "Break done" : "Time's up");
    lv_label_set_text_fmt(ui->minutes, "%02u", seconds / 60);
    lv_label_set_text_fmt(ui->seconds, "%02u", seconds % 60);
    if (ui->save_failed)
        lv_label_set_text(ui->position, "Changes not saved");
    else
        lv_label_set_text_fmt(ui->position, "%02u:%02u    /    %u of %u",
                              alarm->seconds / 60, alarm->seconds % 60, ui->index + 1, ui->state.count);
    lv_obj_set_hidden(ui->previous, ui->state.count < 2);
    lv_obj_set_hidden(ui->next, ui->state.count < 2);
    lv_label_set_text(lv_obj_get_child(ui->stop, 0), seconds ? "Cancel" : "Dismiss");
    bool offer_break = !seconds && alarm->mode == FOCUS;
    lv_obj_set_hidden(ui->start_break, !offer_break);
    lv_obj_set_hidden(ui->add, offer_break || ui->state.count == MAX_ALARMS);
}

static void update_alarms(lv_timer_t *timer)
{
    AlarmUi *ui = lv_timer_get_user_data(timer);
    int64_t now = alarm_service_now_ms();
    bool ring = false;
    for (unsigned i = 0; i < ui->state.count; i++)
    {
        if (!ui->notified[i] && ui->state.items[i].deadline_ms <= now)
        {
            if (!ring && !lv_obj_is_hidden(ui->active))
                ui->index = i;
            ui->notified[i] = true;
            ring = true;
        }
    }
    if (ring)
        alarm_service_chime();
    if (!lv_obj_is_hidden(ui->active) && lv_screen_active() == ui->home_hold.screens->alarm &&
        (ring || seconds_left(&ui->state.items[ui->index], now) != ui->displayed_seconds))
        show_active(ui);
}

static void open_alarms(lv_event_t *event)
{
    AlarmUi *ui = lv_event_get_user_data(event);
    if (!ui->state.count)
    {
        show_picker(ui);
        return;
    }
    for (unsigned i = 0; i < ui->state.count; i++)
    {
        if (ui->state.items[i].deadline_ms <= alarm_service_now_ms())
        {
            ui->index = i;
            break;
        }
    }
    show_active(ui);
}

static void save_changes(AlarmUi *ui)
{
    ui->save_failed = !alarm_service_save(&ui->state);
    if (ui->state.count)
    {
        lv_timer_resume(ui->timer);
        show_active(ui);
    }
    else
    {
        lv_timer_pause(ui->timer);
        show_picker(ui);
    }
}

static void start_alarm(AlarmUi *ui, unsigned seconds, AlarmMode mode)
{
    AlarmState *state = &ui->state;
    if (mode != BREAK)
    {
        if (state->count == MAX_ALARMS || !seconds)
            return;
        ui->index = state->count++;
    }
    if (mode == COUNTDOWN && !is_preset(seconds))
    {
        unsigned i = 0;
        while (i < RECENT_ALARMS - 1 && state->recent[i] != seconds)
            i++;
        memmove(state->recent + 1, state->recent, i * sizeof state->recent[0]);
        state->recent[0] = seconds;
    }
    state->items[ui->index] = (Alarm){alarm_service_now_ms() + seconds * 1000, seconds, mode};
    ui->notified[ui->index] = false;
    save_changes(ui);
}

static void quick_start(lv_event_t *event)
{
    AlarmUi *ui = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_current_target(event);
    for (unsigned i = 0; i < RECENT_ALARMS; i++)
        if (button == ui->recent[i])
            start_alarm(ui, ui->state.recent[i], COUNTDOWN);
    for (unsigned i = 0; i < sizeof presets / sizeof presets[0]; i++)
        if (button == ui->presets[i])
            start_alarm(ui, presets[i], COUNTDOWN);
}

static void pomodoro(lv_event_t *event)
{
    AlarmUi *ui = lv_event_get_user_data(event);
    if (lv_event_get_current_target(event) == ui->start_break)
        start_alarm(ui, BREAK_SECONDS, BREAK);
    else
        start_alarm(ui, FOCUS_SECONDS, FOCUS);
}

static void stop_alarm(lv_event_t *event)
{
    AlarmUi *ui = lv_event_get_user_data(event);
    AlarmState *state = &ui->state;
    state->count--;
    unsigned remaining = state->count - ui->index;
    memmove(state->items + ui->index, state->items + ui->index + 1, remaining * sizeof(Alarm));
    memmove(ui->notified + ui->index, ui->notified + ui->index + 1, remaining * sizeof(bool));
    if (ui->index == state->count && ui->index)
        ui->index--;
    save_changes(ui);
}

static void change_alarm(lv_event_t *event)
{
    AlarmUi *ui = lv_event_get_user_data(event);
    unsigned count = ui->state.count;
    unsigned step = lv_event_get_current_target(event) == ui->next ? 1 : count - 1;
    ui->index = (ui->index + step) % count;
    show_active(ui);
}

static void pick_alarm(lv_event_t *event)
{
    show_picker(lv_event_get_user_data(event));
}

static void refresh_duration(AlarmUi *ui)
{
    set_duration(ui->duration, ui->custom_seconds);
    lv_obj_set_state(ui->start, LV_STATE_DISABLED, !ui->custom_seconds);
}

static void custom_alarm(lv_event_t *event)
{
    AlarmUi *ui = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_current_target(event);
    if (button == ui->start)
    {
        start_alarm(ui, ui->custom_seconds, COUNTDOWN);
        return;
    }
    refresh_duration(ui);
    show_view(ui, ui->custom);
}

static void adjust_time(lv_event_t *event)
{
    AlarmUi *ui = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_current_target(event);
    unsigned minutes = ui->custom_seconds / 60;
    unsigned seconds = ui->custom_seconds % 60;
    if (button == ui->adjust[0])
        minutes = (minutes + 1) % 100;
    if (button == ui->adjust[1])
        seconds = (seconds + 1) % 60;
    if (button == ui->adjust[2])
        minutes = (minutes + 99) % 100;
    if (button == ui->adjust[3])
        seconds = (seconds + 59) % 60;
    ui->custom_seconds = minutes * 60 + seconds;
    refresh_duration(ui);
}

static lv_obj_t *label(lv_obj_t *view, const char *text, int x, int y, const lv_font_t *font)
{
    lv_obj_t *obj = create_label(view, text);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_letter_space(obj, 0, 0);
    lv_obj_align(obj, LV_ALIGN_CENTER, x, y);
    return obj;
}

static lv_obj_t *button(AlarmUi *ui, lv_obj_t *view, const char *text, lv_event_cb_t callback,
                        int x, int y, int width, bool light)
{
    lv_obj_t *obj = create_button_with_color(view, text, callback, ui,
                                             light ? lv_color_hex(DARK_BLUE_TEXT) : lv_color_white());
    lv_obj_set_size(obj, width, 58);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_radius(obj, 29, 0);
    lv_obj_set_style_shadow_width(obj, 0, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(light ? LIGHT_BLUE : DARK_BLUE), 0);
    lv_obj_set_style_text_font(obj, &lv_font_montserrat_24, 0);
    lv_obj_align(obj, LV_ALIGN_CENTER, x, y);
    if (callback == adjust_time)
    {
        lv_obj_add_event_cb(obj, callback, LV_EVENT_LONG_PRESSED, ui);
        lv_obj_add_event_cb(obj, callback, LV_EVENT_LONG_PRESSED_REPEAT, ui);
    }
    else
        home_hold_add_target(&ui->home_hold, obj);
    return obj;
}

static lv_obj_t *arrow(AlarmUi *ui, lv_obj_t *view, const char *icon, lv_event_cb_t callback, int x, int y)
{
    lv_obj_t *obj = create_icon_button(view, icon, callback, ui, MEDIUM);
    lv_obj_set_size(obj, 62, 68);
    lv_obj_align(obj, LV_ALIGN_CENTER, x, y);
    home_hold_add_target(&ui->home_hold, obj);
    return obj;
}

void alarm_ui_create(AlarmUi *ui, const UiScreens *screens)
{
    lv_obj_t *face = create_round_screen_background(screens->alarm);
    ui->picker = create_view(screens->alarm);
    ui->custom = create_view(screens->alarm);
    ui->active = create_view(screens->alarm);
    home_hold_attach(&ui->home_hold, face, screens);

    lv_obj_t *view = ui->picker;
    label(view, "Recent", 0, -143, &lv_font_montserrat_28);
    ui->back = arrow(ui, view, LV_SYMBOL_LEFT, open_alarms, -99, -139);
    ui->empty = label(view, "No recent alarms", 0, -82, &lv_font_montserrat_24);
    for (unsigned i = 0; i < RECENT_ALARMS; i++)
        ui->recent[i] = button(ui, view, "", quick_start, 0, -82, 102, true);
    const char *names[] = {"30 sec", "1 min", "5 min"};
    for (int i = 0; i < 3; i++)
        ui->presets[i] = button(ui, view, names[i], quick_start, (i - 1) * 124, -6, 116, false);
    button(ui, view, "Pomodoro", pomodoro, 0, 68, 268, false);
    button(ui, view, "Custom", custom_alarm, 0, 138, 208, true);

    view = ui->custom;
    ui->custom_seconds = 60;
    label(view, "Min : Sec", 0, -151, &lv_font_montserrat_28);
    ui->duration = label(view, "", 0, -14, &lv_font_montserrat_40);
    lv_obj_set_style_text_letter_space(ui->duration, 10, 0);
    for (int i = 0; i < 4; i++)
        ui->adjust[i] = button(ui, view, i < 2 ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS,
                               adjust_time, i % 2 ? 53 : -53, i < 2 ? -85 : 55, 86, true);
    button(ui, view, "Back", pick_alarm, -62, 132, 116, true);
    ui->start = button(ui, view, "Start", custom_alarm, 62, 132, 116, false);

    view = ui->active;
    ui->title = label(view, "", 0, -137, &lv_font_montserrat_32);
    ui->minutes = label(view, "", -72, -37, &ui_display_94);
    label(view, ":", 0, -37, &lv_font_montserrat_40);
    ui->seconds = label(view, "", 72, -37, &ui_display_94);
    ui->previous = arrow(ui, view, LV_SYMBOL_LEFT, change_alarm, -169, -32);
    ui->next = arrow(ui, view, LV_SYMBOL_RIGHT, change_alarm, 169, -32);
    ui->position = label(view, "", 0, 47, &lv_font_montserrat_24);
    ui->stop = button(ui, view, "", stop_alarm, -72, 115, 136, true);
    ui->add = button(ui, view, LV_SYMBOL_PLUS " Add", pick_alarm, 72, 115, 136, false);
    ui->start_break = button(ui, view, "Break", pomodoro, 72, 115, 136, false);

    alarm_service_load(&ui->state);
    unsigned count = 0;
    for (unsigned i = 0; i < RECENT_ALARMS; i++)
    {
        unsigned seconds = ui->state.recent[i];
        if (seconds && !is_preset(seconds))
            ui->state.recent[count++] = seconds;
    }
    while (count < RECENT_ALARMS)
        ui->state.recent[count++] = 0;
    show_view(ui, ui->active);
    lv_obj_add_event_cb(screens->alarm, open_alarms, LV_EVENT_SCREEN_LOAD_START, ui);
    ui->timer = lv_timer_create(update_alarms, 200, ui);
    if (!ui->state.count)
        lv_timer_pause(ui->timer);
}
