#ifndef UI_SCREENS_H
#define UI_SCREENS_H

#include "lvgl.h"

LV_FONT_DECLARE(ui_display_94);

enum { DISPLAY_SIZE = 466 };


typedef struct {
    lv_obj_t *home;
    lv_obj_t *game_select;
    lv_obj_t *add_player;
    lv_obj_t *score;
    lv_obj_t *welcome;
    lv_obj_t *retro;
    lv_obj_t *music;
    lv_obj_t *random;
    lv_obj_t *nfc;
    lv_obj_t *voice;
    lv_obj_t *alarm;
    void (*open_screen)(lv_obj_t *destination, uint32_t dissolve_ms);
    lv_event_cb_t open_score;
    void *open_score_data;
} UiScreens;

#endif
