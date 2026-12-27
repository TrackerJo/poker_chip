#undef NDEBUG
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "home_ui.h"
#include "alarm_ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

static void open_screen(lv_obj_t *screen, uint32_t duration)
{
    (void)duration;
    lv_screen_load(screen);
}

static void tap(lv_obj_t *button)
{
    assert(!lv_obj_is_hidden(button));
    lv_obj_send_event(button, LV_EVENT_SHORT_CLICKED, NULL);
}

int main(void)
{
    char dir[] = "/tmp/puck-alarm-XXXXXX";
    assert(mkdtemp(dir) && chdir(dir) == 0);
    SDL_SetMainReady();
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    lv_init();
    lv_display_t *display = lv_display_create(DISPLAY_SIZE, DISPLAY_SIZE);
    uint8_t draw[DISPLAY_SIZE * 20 * 2];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw, NULL, sizeof draw, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    UiScreens screens = {
        .home = lv_display_get_screen_active(display),
        .alarm = lv_obj_create(NULL),
        .open_screen = open_screen};
    home_ui_create(&screens);
    AlarmState previous = {.recent = {30, 90, 300}};
    assert(alarm_service_save(&previous));
    AlarmUi ui = {0};
    alarm_ui_create(&ui, &screens);
    lv_obj_t *icon = lv_obj_get_child(screens.home, -1);
    tap(icon);
    assert(lv_screen_active() == screens.alarm && !lv_obj_is_hidden(ui.picker));
    tap(ui.presets[0]);
    assert(ui.state.count == 1 && ui.state.items[0].seconds == 30);
    tap(ui.add);
    tap(ui.presets[1]);
    tap(ui.add);
    tap(ui.presets[2]);
    tap(ui.add);
    assert(ui.state.recent[0] == 90 && !ui.state.recent[1] && !ui.state.recent[2]);
    assert(lv_obj_is_hidden(ui.recent[1]) && lv_obj_is_hidden(ui.recent[2]));
    tap(ui.recent[0]);
    assert(ui.state.count == 4 && ui.state.items[3].seconds == 90);
    tap(ui.next);
    assert(ui.index == 0);
    tap(ui.previous);
    assert(ui.index == 3);
    tap(ui.stop);
    tap(ui.add);
    tap(lv_obj_get_child(ui.picker, -1));
    const unsigned expected[] = {240, 243, 63, 60};
    for (unsigned i = 0; i < 4; i++)
    {
        lv_obj_send_event(ui.adjust[i], LV_EVENT_LONG_PRESSED, NULL);
        lv_obj_send_event(ui.adjust[i], LV_EVENT_LONG_PRESSED_REPEAT, NULL);
        lv_obj_send_event(ui.adjust[i], LV_EVENT_LONG_PRESSED_REPEAT, NULL);
        lv_obj_send_event(ui.adjust[i], LV_EVENT_RELEASED, NULL);
        assert(ui.custom_seconds == expected[i] && lv_screen_active() == screens.alarm);
    }
    tap(ui.adjust[2]);
    assert(lv_obj_has_state(ui.start, LV_STATE_DISABLED));
    tap(ui.adjust[1]);
    tap(ui.start);
    assert(ui.state.items[ui.index].seconds == 1);
    AlarmState saved;
    alarm_service_load(&saved);
    assert(saved.count == 4 && saved.recent[0] == 1);
    assert(saved.items[3].deadline_ms == ui.state.items[3].deadline_ms);
    lv_screen_load(screens.home);
    ui.state.items[1].deadline_ms = alarm_service_now_ms() - 1;
    lv_tick_inc(250);
    lv_timer_handler();
    assert(ui.notified[1] && lv_screen_active() == screens.home);
    tap(icon);
    assert(!lv_obj_is_hidden(ui.active) && ui.index == 1);
    tap(ui.stop);
    assert(ui.state.count == 3 && ui.state.items[1].seconds == 300);
    while (ui.state.count)
        tap(ui.stop);
    tap(lv_obj_get_child(ui.picker, -2));
    assert(ui.state.items[0].mode == FOCUS && ui.state.items[0].seconds == 1500);
    ui.state.items[0].deadline_ms = alarm_service_now_ms() - 1;
    lv_tick_inc(250);
    lv_timer_handler();
    tap(ui.start_break);
    assert(ui.state.count == 1 && ui.state.items[0].mode == BREAK && ui.state.items[0].seconds == 300);
    tap(ui.stop);
    alarm_service_load(&saved);
    assert(saved.count == 0 && saved.recent[0] == 1);
    alarm_service_shutdown();
    unlink("alarms.txt");
    chdir("/");
    rmdir(dir);
    puts("Alarm checks passed.");
}
