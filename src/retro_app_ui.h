#ifndef RETRO_APP_UI_H
#define RETRO_APP_UI_H

#include "components.h"
#include "retro_feed_files.h"

typedef struct {
    const UiScreens *screens;
    RetroFeedFiles feed;
    HomeHold home_hold;
    lv_obj_t *picker;
    lv_obj_t *friend_list;
    bool player_ready;
} RetroAppUi;

void retro_app_ui_create(RetroAppUi *ui, const UiScreens *screens, const char *feed_directory);

#endif
