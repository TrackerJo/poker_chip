#ifndef VOICE_UI_H
#define VOICE_UI_H

#include "components.h"
#include "voice_types.h"

typedef struct
{
    HomeHold home_hold;
    FriendCollection friends;
    VoiceInbox inbox;
    const VoiceNote *playing;
    lv_timer_t *timer;
    lv_obj_t *alert;
    uint32_t alert_started;
    lv_obj_t *title;
    lv_obj_t *status;
    lv_obj_t *avatars;
    lv_obj_t *previous;
    lv_obj_t *next;
    size_t offset;
    bool selected[MAX_FRIENDS];
    lv_obj_t *record;
    lv_obj_t *pause;
    lv_obj_t *stop;
    lv_obj_t *preview;
    lv_obj_t *cancel;
    lv_obj_t *send;
    bool paused;
    bool picking;
} VoiceUi;

void voice_ui_create(VoiceUi *ui, const UiScreens *screens);

#endif
