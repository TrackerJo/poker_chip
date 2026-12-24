#ifndef COMPONENTS_H
#define COMPONENTS_H

#include "ui_screens.h"

#define BACKGROUND 0x729adb
#define RING 0x5084df
#define DARK_BLUE 0x152E52
#define LIGHT_BLUE 0xDCE9FF
#define DARK_BLUE_TEXT 0x12274A

typedef struct
{
    const UiScreens *screens;
    lv_obj_t *ring;
    lv_indev_t *input;
} HomeHold;

typedef enum {
    REGULAR, MEDIUM, LARGE
} BUTTON_SIZE;

#define ICON_BUTTON_MEDIUM_SIZE 86

void home_hold_attach(HomeHold *hold, lv_obj_t *target, const UiScreens *screens);
void home_hold_add_target(HomeHold *hold, lv_obj_t *target);
void home_hold_create(HomeHold *hold, lv_obj_t *screen, const UiScreens *screens);
void home_hold_start(HomeHold *hold, lv_indev_t *input);
void home_hold_cancel(HomeHold *hold);
lv_obj_t *create_round_screen_background(lv_obj_t *screen);

lv_obj_t *create_app_icon(lv_obj_t *parent, const lv_image_dsc_t *source,
                          lv_event_cb_t callback, void *data);

lv_obj_t *create_custom_icon_button(lv_obj_t *parent, const char *icon,
                                    lv_event_cb_t callback, void *data, lv_color_t color, BUTTON_SIZE size);

lv_obj_t *create_icon_button(lv_obj_t *parent, const char *icon,
                             lv_event_cb_t callback, void *data, BUTTON_SIZE size);

lv_obj_t *create_button_with_color(lv_obj_t *parent, const char *text,
                                   lv_event_cb_t callback, void *data, lv_color_t color);

lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                        lv_event_cb_t callback, void *data);

lv_obj_t *create_label(lv_obj_t *parent, const char *text);

lv_obj_t *create_face(lv_obj_t *screen);

lv_obj_t *create_view(lv_obj_t *screen);

#endif
