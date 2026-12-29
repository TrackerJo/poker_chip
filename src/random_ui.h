#ifndef RANDOM_UI_H
#define RANDOM_UI_H

#include "components.h"

enum { MAX_DICE = 6 };

typedef enum
{
    RANDOM_DICE,
    RANDOM_COIN,
    RANDOM_SPINNER,
    RANDOM_MODE_COUNT
} RandomMode;

typedef struct
{
    HomeHold home_hold;
    lv_obj_t *title;
    lv_obj_t *canvas;
    lv_obj_t *previous;
    lv_obj_t *next;
    lv_obj_t *minus;
    lv_obj_t *plus;
    lv_obj_t *result;
    lv_obj_t *action;
    RandomMode mode;
    int dice_count;
    int sections;
    int dice[MAX_DICE];
    int previous_dice[MAX_DICE];
    int coin;
    int sector;
    int turns;
    bool running;
} RandomUi;

void random_ui_create(RandomUi *ui, const UiScreens *screens);

#endif
