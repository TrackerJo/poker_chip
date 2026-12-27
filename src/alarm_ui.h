#ifndef ALARM_UI_H
#define ALARM_UI_H

#include "components.h"
#include "alarm_service.h"

typedef struct
{
    HomeHold home_hold;
    AlarmState state;
    unsigned index;
    unsigned custom_seconds;
    unsigned displayed_seconds;
    lv_timer_t *timer;
    bool notified[MAX_ALARMS];
    bool save_failed;
    lv_obj_t *picker;
    lv_obj_t *recent[RECENT_ALARMS];
    lv_obj_t *empty;
    lv_obj_t *presets[3];
    lv_obj_t *back;
    lv_obj_t *custom;
    lv_obj_t *duration;
    lv_obj_t *start;
    lv_obj_t *adjust[4];
    lv_obj_t *active;
    lv_obj_t *title;
    lv_obj_t *position;
    lv_obj_t *minutes;
    lv_obj_t *seconds;
    lv_obj_t *previous;
    lv_obj_t *next;
    lv_obj_t *stop;
    lv_obj_t *add;
    lv_obj_t *start_break;
} AlarmUi;

void alarm_ui_create(AlarmUi *ui, const UiScreens *screens);

#endif
