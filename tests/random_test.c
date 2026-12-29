#undef NDEBUG
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "home_ui.h"
#include "app_icons.h"
#include "random_ui.h"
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

static void tap(lv_obj_t *button)
{
    assert(!lv_obj_is_hidden(button));
    lv_obj_send_event(button, LV_EVENT_SHORT_CLICKED, NULL);
}

static void run(RandomUi *ui)
{
    tap(ui->action);
    assert(ui->running);
    RandomMode mode = ui->mode;
    tap(ui->action);
    tap(ui->next);
    assert(ui->mode == mode);
    lv_tick_inc(300);
    lv_timer_handler();
    assert(ui->running);
    lv_tick_inc(2000);
    lv_timer_handler();
    assert(!ui->running);
}

int main(void)
{
    SDL_SetMainReady();
    lv_init();
    lv_display_t *display = lv_display_create(DISPLAY_SIZE, DISPLAY_SIZE);
    uint8_t draw[DISPLAY_SIZE * 20 * 2];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw, NULL, sizeof draw, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    UiScreens screens = {
        .home = lv_display_get_screen_active(display),
        .random = lv_obj_create(NULL),
        .open_screen = open_screen};
    home_ui_create(&screens);
    RandomUi ui = {0};
    random_ui_create(&ui, &screens);
    lv_obj_t *icon = lv_obj_get_child(screens.home, 5);
    assert(lv_image_get_src(lv_obj_get_child(icon, 0)) == &random_icon);
    tap(icon);
    assert(lv_screen_active() == screens.random);
    tap(ui.minus);
    assert(ui.dice_count == 1);

    /* The resting silhouette should be identical for every front face. */
    lv_draw_buf_t *buf = lv_canvas_get_draw_buf(ui.canvas);
    const uint16_t *pixels = (const uint16_t *)buf->data;
    uint16_t background = lv_color_to_u16(lv_color_hex(BACKGROUND));
    size_t count = buf->data_size / sizeof(*pixels);
    bool *silhouette = malloc(count * sizeof(*silhouette));
    assert(silhouette);
    for (size_t i = 0; i < count; i++)
        silhouette[i] = pixels[i] != background;
    for (int face = 2; face <= 6; face++)
    {
        ui.dice[0] = face;
        tap(ui.plus);
        tap(ui.minus);
        for (size_t i = 0; i < count; i++)
            assert(silhouette[i] == (pixels[i] != background));
    }
    free(silhouette);
    run(&ui);
    for (int i = 0; i < MAX_DICE; i++)
        tap(ui.plus);
    assert(ui.dice_count == MAX_DICE);
    for (int trial = 0; trial < 6; trial++)
    {
        run(&ui);
        int total = 0;
        for (int i = 0; i < MAX_DICE; i++)
        {
            assert(ui.dice[i] >= 1 && ui.dice[i] <= 6);
            total += ui.dice[i];
        }
        char expected[20];
        snprintf(expected, sizeof expected, "Total: %d", total);
        assert(!strcmp(lv_label_get_text(ui.result), expected));
    }
    tap(ui.next);
    assert(ui.mode == RANDOM_COIN && lv_obj_is_hidden(ui.plus));
    run(&ui);
    assert(!strcmp(lv_label_get_text(ui.result), ui.coin ? "Tails" : "Heads"));
    tap(ui.next);
    assert(ui.mode == RANDOM_SPINNER);
    for (int i = 0; i < 12; i++)
        tap(ui.minus);
    assert(ui.sections == 2);
    for (int i = 0; i < 12; i++)
        tap(ui.plus);
    assert(ui.sections == 12);
    run(&ui);
    assert(ui.sector >= 0 && ui.sector < ui.sections);
    assert(atoi(lv_label_get_text(ui.result)) == ui.sector + 1);
    tap(ui.next);
    assert(ui.mode == RANDOM_DICE);
    tap(ui.canvas);
    assert(ui.running);
    lv_screen_load(screens.home);
    assert(!ui.running);
    lv_deinit();
    return 0;
}
