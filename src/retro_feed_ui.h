#ifndef RETRO_FEED_UI_H
#define RETRO_FEED_UI_H

#include "lvgl.h"
#include "retro_feed_format.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Called on the LVGL thread. Read a prepared RGB565 frame from local storage;
 * perform network transfers separately. Pixels use native-endian RGB565. */
typedef bool (*RetroFeedLoad)(void *context, uint8_t *pixels, size_t capacity,
                             char *caption, size_t caption_capacity);

/* Deleting parent releases the player, timer, and its two frame buffers.
 * context must remain alive for as long as parent. Frame buffers require
 * 230,400 bytes at 240px or 868,624 bytes at 466px. */
bool retro_feed_ui_create(lv_obj_t *parent, RetroFeedLoad load, void *context,
                         uint32_t interval_ms);
void retro_feed_ui_set_paused(lv_obj_t *parent, bool paused);
bool retro_feed_ui_reload(lv_obj_t *parent);
void retro_feed_ui_set_caption_action(lv_obj_t *parent, lv_event_cb_t callback, void *context);

#endif
