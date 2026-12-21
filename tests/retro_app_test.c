#include "retro_app_ui.h"
#include "home_ui.h"
#include "retro_feed_ui.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void released_pointer(lv_indev_t *input, lv_indev_data_t *data)
{
    (void)input;
    data->state = LV_INDEV_STATE_RELEASED;
}

static void snapshot(lv_obj_t *screen, const char *path)
{
    uint8_t *pixels = malloc(DISPLAY_SIZE * DISPLAY_SIZE * 2);
    assert(pixels);
    lv_draw_buf_t buffer;
    assert(lv_draw_buf_init(&buffer, DISPLAY_SIZE, DISPLAY_SIZE, LV_COLOR_FORMAT_RGB565,
                           DISPLAY_SIZE * 2, pixels, DISPLAY_SIZE * DISPLAY_SIZE * 2) == LV_RESULT_OK);
    assert(lv_snapshot_take_to_draw_buf(screen, LV_COLOR_FORMAT_RGB565, &buffer) == LV_RESULT_OK);
    FILE *file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n%d %d\n255\n", DISPLAY_SIZE, DISPLAY_SIZE);
    for (size_t i = 0; i < DISPLAY_SIZE * DISPLAY_SIZE; i++) {
        uint16_t value;
        memcpy(&value, buffer.data + i * 2, 2);
        uint8_t rgb[] = { ((value >> 11) & 31) * 255 / 31,
                          ((value >> 5) & 63) * 255 / 63, (value & 31) * 255 / 31 };
        assert(fwrite(rgb, 1, 3, file) == 3);
    }
    fclose(file);
    free(pixels);
}

int main(int argc, char **argv)
{
    assert(argc == 4);
    lv_init();
    lv_display_t *display = lv_display_create(DISPLAY_SIZE, DISPLAY_SIZE);
    assert(display);
    uint8_t draw[DISPLAY_SIZE * 20 * 2];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw, NULL, sizeof draw, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    UiScreens screens = {
        .home = lv_display_get_screen_active(display),
        .game_select = lv_obj_create(NULL),
        .retro = lv_obj_create(NULL),
        .open_screen = open_screen,
    };
    home_ui_create(&screens);
    RetroAppUi retro;
    retro_app_ui_create(&retro, &screens, argv[1]);
    lv_obj_t *caption = lv_obj_get_child(screens.retro, 1);
    assert(strstr(lv_label_get_text(caption), "1 / 3"));
    lv_tick_inc(9000);
    lv_timer_handler();
    assert(strstr(lv_label_get_text(caption), "1 / 3"));
    snapshot(screens.home, argv[2]);
    lv_obj_send_event(lv_obj_get_child(screens.home, 3), LV_EVENT_CLICKED, NULL);
    assert(lv_display_get_screen_active(display) == screens.retro);
    assert(lv_obj_is_hidden(retro.picker));
    assert(!strcmp(retro.feed.friend_name, "Demo 1 / 3"));
    snapshot(screens.retro, argv[3]);
    lv_obj_send_event(caption, LV_EVENT_SHORT_CLICKED, NULL);
    assert(!lv_obj_is_hidden(retro.picker));
    assert(lv_obj_get_child_count(retro.friend_list) == 3);
    char picker_snapshot[1024];
    snprintf(picker_snapshot, sizeof picker_snapshot, "%s.friends.ppm", argv[3]);
    snapshot(screens.retro, picker_snapshot);
    lv_obj_send_event(lv_obj_get_child(retro.friend_list, 0), LV_EVENT_SHORT_CLICKED, NULL);
    assert(lv_obj_is_hidden(retro.picker));
    assert(!strcmp(retro.feed.friend_name, "Demo 1 / 3"));
    snapshot(screens.retro, argv[3]);
    lv_obj_send_event(screens.retro, LV_EVENT_SHORT_CLICKED, NULL);
    assert(strstr(lv_label_get_text(caption), "1 / 3"));
    lv_obj_send_event(caption, LV_EVENT_SHORT_CLICKED, NULL);
    assert(!lv_obj_is_hidden(retro.picker));
    lv_obj_send_event(lv_obj_get_child(retro.friend_list, 1), LV_EVENT_SHORT_CLICKED, NULL);
    assert(!strcmp(retro.feed.friend_name, "Demo 2 / 3"));
    assert(strstr(lv_label_get_text(caption), "2 / 3"));
    assert(lv_obj_get_child(screens.retro, 3) == retro.home_hold.ring);
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, released_pointer);
    const lv_event_code_t cancel_events[] = {
        LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST, LV_EVENT_GESTURE, LV_EVENT_SCROLL_BEGIN,
    };
    for (size_t i = 0; i < sizeof cancel_events / sizeof cancel_events[0]; i++) {
        lv_obj_send_event(screens.retro, LV_EVENT_LONG_PRESSED, pointer);
        assert(retro.home_hold.input == pointer);
        lv_obj_send_event(screens.retro, cancel_events[i], pointer);
        assert(retro.home_hold.input == NULL);
    }
    lv_obj_send_event(screens.retro, LV_EVENT_LONG_PRESSED, pointer);
    lv_screen_load(screens.game_select);
    lv_tick_inc(1100);
    lv_timer_handler();
    assert(retro.home_hold.input == NULL);
    assert(lv_display_get_screen_active(display) == screens.game_select);
    lv_screen_load(screens.retro);

    lv_obj_send_event(screens.retro, LV_EVENT_LONG_PRESSED, pointer);
    lv_timer_handler();
    lv_tick_inc(1100);
    lv_timer_handler();
    assert(lv_display_get_screen_active(display) == screens.home);
    lv_tick_inc(9000);
    lv_timer_handler();
    assert(strstr(lv_label_get_text(caption), "2 / 3"));
    lv_obj_send_event(lv_obj_get_child(screens.home, 1), LV_EVENT_CLICKED, NULL);
    assert(lv_display_get_screen_active(display) == screens.game_select);
    lv_screen_load(screens.retro);
    assert(lv_obj_is_hidden(retro.picker));
    assert(!strcmp(retro.feed.friend_name, "Demo 2 / 3"));
    assert(strstr(lv_label_get_text(caption), "2 / 3"));
    lv_obj_send_event(caption, LV_EVENT_SHORT_CLICKED, NULL);
    assert(!lv_obj_is_hidden(retro.picker));
    lv_obj_send_event(lv_obj_get_child(retro.friend_list, 2), LV_EVENT_SHORT_CLICKED, NULL);
    lv_tick_inc(8010);
    lv_timer_handler();
    assert(strstr(lv_label_get_text(caption), "3 / 3"));
    snprintf(retro.feed.friend_name, sizeof retro.feed.friend_name, "missing friend");
    assert(!retro_feed_ui_reload(screens.retro));
    assert(lv_obj_is_hidden(lv_obj_get_child(screens.retro, 0)));
    assert(!strcmp(lv_label_get_text(caption), "Photos unavailable"));
    lv_screen_load(screens.home);
    lv_screen_load(screens.retro);
    assert(lv_obj_is_hidden(retro.picker));
    assert(!strcmp(retro.feed.friend_name, "Demo 1 / 3"));
    retro.feed.directory = "/missing-retro-feed-test-directory";
    lv_screen_load(screens.home);
    lv_screen_load(screens.retro);
    assert(!lv_obj_is_hidden(retro.picker));
    assert(lv_obj_get_child_count(retro.friend_list) == 1);
    assert(!strcmp(lv_label_get_text(lv_obj_get_child(retro.friend_list, 0)), "No photos yet"));
    lv_display_delete(display);
    lv_deinit();
    puts("App checks passed: direct launch, remembered friend, selection, hold-to-home, and missing-feed fallback.");
    return 0;
}
