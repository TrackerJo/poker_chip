#include "retro_feed_ui.h"
#include <stdlib.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

static uint8_t *allocate_frame(void)
{
#ifdef ESP_PLATFORM
    return heap_caps_malloc(RETRO_FEED_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    return malloc(RETRO_FEED_BYTES);
#endif
}

typedef struct {
    lv_obj_t *image;
    lv_obj_t *caption;
    lv_timer_t *timer;
    lv_image_dsc_t frame;
    uint8_t *buffers[2];
    unsigned active;
    RetroFeedLoad load;
    void *context;
    bool has_frame;
    bool paused;
} RetroFeedUi;

static void advance(RetroFeedUi *ui)
{
    unsigned next = 1 - ui->active;
    char caption[96] = {0};
    if (!ui->load(ui->context, ui->buffers[next], RETRO_FEED_BYTES,
                  caption, sizeof caption))
        return;

    caption[sizeof caption - 1] = '\0';
    ui->active = next;
    ui->frame.data = ui->buffers[next];
    lv_image_set_src(ui->image, &ui->frame);
    lv_obj_set_hidden(ui->image, false);
    lv_obj_invalidate(ui->image);
    lv_label_set_text(ui->caption, caption);
    ui->has_frame = true;
}

static void tick(lv_timer_t *timer)
{
    advance(lv_timer_get_user_data(timer));
}

static void tapped(lv_event_t *event)
{
    RetroFeedUi *ui = lv_event_get_user_data(event);
    if (ui->paused)
        return;

    advance(ui);
    lv_timer_reset(ui->timer);
}

static void screen_loaded(lv_event_t *event)
{
    RetroFeedUi *ui = lv_event_get_user_data(event);
    ui->paused = false;
    if (!ui->has_frame)
        advance(ui);

    lv_timer_resume(ui->timer);
    lv_timer_reset(ui->timer);
}

static void screen_unloaded(lv_event_t *event)
{
    RetroFeedUi *ui = lv_event_get_user_data(event);
    ui->paused = true;
    lv_timer_pause(ui->timer);
}

static void destroyed(lv_event_t *event)
{
    RetroFeedUi *ui = lv_event_get_user_data(event);
    lv_obj_set_user_data(lv_event_get_target_obj(event), NULL);
    lv_timer_delete(ui->timer);
    free(ui->buffers[0]);
    free(ui->buffers[1]);
    free(ui);
}

void retro_feed_ui_set_paused(lv_obj_t *parent, bool paused)
{
    RetroFeedUi *ui = lv_obj_get_user_data(parent);
    if (ui == NULL)
        return;

    ui->paused = paused;
    if (paused) {
        lv_timer_pause(ui->timer);
    }
    else {
        lv_timer_resume(ui->timer);
        lv_timer_reset(ui->timer);
    }
}

bool retro_feed_ui_reload(lv_obj_t *parent)
{
    RetroFeedUi *ui = lv_obj_get_user_data(parent);
    if (ui == NULL)
        return false;

    ui->has_frame = false;
    lv_obj_set_hidden(ui->image, true);
    lv_label_set_text(ui->caption, "Photos unavailable");
    advance(ui);
    lv_timer_reset(ui->timer);
    return ui->has_frame;
}

void retro_feed_ui_set_caption_action(lv_obj_t *parent, lv_event_cb_t callback, void *context)
{
    RetroFeedUi *ui = lv_obj_get_user_data(parent);
    if (ui == NULL)
        return;

    lv_obj_set_clickable(ui->caption, true);
    lv_obj_set_event_bubble(ui->caption, true);
    lv_obj_add_event_cb(ui->caption, callback, LV_EVENT_SHORT_CLICKED, context);
}

bool retro_feed_ui_create(lv_obj_t *parent, RetroFeedLoad load, void *context,
                         uint32_t interval_ms)
{
    if (parent == NULL || load == NULL || interval_ms < 500)
        return false;

    RetroFeedUi *ui = calloc(1, sizeof *ui);
    if (ui == NULL)
        return false;

    ui->buffers[0] = allocate_frame();
    ui->buffers[1] = allocate_frame();
    if (!ui->buffers[0] || !ui->buffers[1]) {
        free(ui->buffers[0]);
        free(ui->buffers[1]);
        free(ui);
        return false;
    }

    ui->load = load;
    ui->context = context;
    ui->frame = (lv_image_dsc_t){
        .header.magic = LV_IMAGE_HEADER_MAGIC,
        .header.cf = LV_COLOR_FORMAT_RGB565,
        .header.w = RETRO_FEED_SIZE,
        .header.h = RETRO_FEED_SIZE,
        .header.stride = RETRO_FEED_SIZE * 2,
        .data_size = RETRO_FEED_BYTES,
    };

    lv_obj_remove_style_all(parent);
    lv_obj_set_style_bg_color(parent, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(parent, LV_RADIUS_CIRCLE, 0);
    /* Frames already have black circular corners. Runtime corner clipping
     * would allocate an ARGB layer larger than this project's LVGL heap. */
    lv_obj_set_scrollable(parent, false);

    ui->image = lv_image_create(parent);
    lv_obj_center(ui->image);
    lv_obj_set_hidden(ui->image, true);
    lv_obj_set_clickable(ui->image, false);

    ui->caption = lv_label_create(parent);
    lv_label_set_text(ui->caption, "Waiting for photos");
    lv_obj_set_width(ui->caption, RETRO_FEED_SIZE * 2 / 3);
    lv_obj_set_style_text_align(ui->caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(ui->caption, lv_color_white(), 0);
    lv_obj_set_style_bg_color(ui->caption, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(ui->caption, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(ui->caption, 5, 0);
    lv_obj_align(ui->caption, LV_ALIGN_BOTTOM_MID, 0, -RETRO_FEED_SIZE * 28 / 240);
    lv_obj_set_clickable(ui->caption, false);

    ui->timer = lv_timer_create(tick, interval_ms, ui);
    lv_obj_set_user_data(parent, ui);
    lv_obj_add_event_cb(parent, tapped, LV_EVENT_SHORT_CLICKED, ui);
    lv_obj_add_event_cb(parent, screen_loaded, LV_EVENT_SCREEN_LOADED, ui);
    lv_obj_add_event_cb(parent, screen_unloaded, LV_EVENT_SCREEN_UNLOADED, ui);
    lv_obj_add_event_cb(parent, destroyed, LV_EVENT_DELETE, ui);
    advance(ui);
    if (lv_display_get_screen_active(lv_obj_get_display(parent)) != parent) {
        ui->paused = true;
        lv_timer_pause(ui->timer);
    }
    return true;
}
