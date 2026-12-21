#include "retro_feed_ui.h"
#include "retro_feed_files.h"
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

static void snapshot(lv_obj_t *screen, const char *path)
{
    uint8_t *pixels = malloc(RETRO_FEED_BYTES);
    assert(pixels);
    lv_draw_buf_t buffer;
    assert(lv_draw_buf_init(&buffer, RETRO_FEED_SIZE, RETRO_FEED_SIZE, LV_COLOR_FORMAT_RGB565,
                            RETRO_FEED_SIZE * 2, pixels, RETRO_FEED_BYTES) == LV_RESULT_OK);
    assert(lv_snapshot_take_to_draw_buf(screen, LV_COLOR_FORMAT_RGB565, &buffer) == LV_RESULT_OK);
    assert(buffer.data[(RETRO_FEED_SIZE / 2 * RETRO_FEED_SIZE + RETRO_FEED_SIZE / 2) * 2] || buffer.data[(RETRO_FEED_SIZE / 2 * RETRO_FEED_SIZE + RETRO_FEED_SIZE / 2) * 2 + 1]);
    assert(buffer.data[0] == 0 && buffer.data[1] == 0);
    FILE *file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n%d %d\n255\n", RETRO_FEED_SIZE, RETRO_FEED_SIZE);
    for (size_t i = 0; i < RETRO_FEED_SIZE * RETRO_FEED_SIZE; i++) {
        uint16_t value;
        memcpy(&value, buffer.data + i * 2, sizeof value);
        uint8_t rgb[3] = { ((value >> 11) & 31) * 255 / 31,
                           ((value >> 5) & 63) * 255 / 63,
                           (value & 31) * 255 / 31 };
        assert(fwrite(rgb, 1, sizeof rgb, file) == sizeof rgb);
    }
    fclose(file);
    free(pixels);
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    RetroFeedFiles feed = { .directory = argv[1] };
    uint8_t *frame = malloc(RETRO_FEED_BYTES);
    assert(frame);
    char caption[96];
    assert(!retro_feed_files_next(&feed, frame, 10, caption, sizeof caption));
    assert(retro_feed_files_next(&feed, frame, RETRO_FEED_BYTES, caption, sizeof caption));
    assert(strstr(caption, "1 / 3"));
    char friends[RETRO_FEED_MAX_FRIENDS][RETRO_FEED_FRIEND_NAME_SIZE];
    assert(retro_feed_files_friends(&feed, friends, RETRO_FEED_MAX_FRIENDS) == 3);
    snprintf(feed.friend_name, sizeof feed.friend_name, "%s", friends[1]);
    assert(retro_feed_files_next(&feed, frame, RETRO_FEED_BYTES, caption, sizeof caption));
    assert(strstr(caption, "2 / 3"));
    assert(retro_feed_files_next(&feed, frame, RETRO_FEED_BYTES, caption, sizeof caption));
    assert(strstr(caption, "2 / 3"));
    snprintf(feed.friend_name, sizeof feed.friend_name, "missing friend");
    assert(!retro_feed_files_next(&feed, frame, RETRO_FEED_BYTES, caption, sizeof caption));
    feed.friend_name[0] = '\0';
    feed.next = 0;
    lv_init();
    lv_display_t *display = lv_display_create(RETRO_FEED_SIZE, RETRO_FEED_SIZE);
    assert(display);
    uint8_t *draw = malloc(RETRO_FEED_SIZE * 20 * 2);
    assert(draw);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw, NULL, RETRO_FEED_SIZE * 20 * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    lv_obj_t *screen = lv_display_get_screen_active(display);
    assert(retro_feed_ui_create(screen, retro_feed_files_next, &feed, 1000));
    lv_obj_t *label = lv_obj_get_child(screen, 1);
    assert(strstr(lv_label_get_text(label), "1 / 3"));
    snapshot(screen, argv[2]);
    lv_tick_inc(1010);
    lv_timer_handler();
    assert(strstr(lv_label_get_text(label), "2 / 3"));
    lv_tick_inc(1010);
    lv_timer_handler();
    assert(strstr(lv_label_get_text(label), "3 / 3"));
    lv_tick_inc(1010);
    lv_timer_handler();
    assert(strstr(lv_label_get_text(label), "1 / 3"));
    feed.directory = "/missing-retro-feed-test-directory";
    lv_tick_inc(1010);
    lv_timer_handler();
    assert(strstr(lv_label_get_text(label), "1 / 3"));
    lv_display_delete(display);
    lv_deinit();
    free(draw);
    free(frame);
    puts("C checks passed: frame loading, rotation, wraparound, missing-feed retention, and cleanup.");
    return 0;
}
