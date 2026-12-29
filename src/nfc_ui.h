#ifndef NFC_UI_H
#define NFC_UI_H

#include "components.h"
#include "nfc_types.h"

typedef struct
{
    const UiScreens *screens;
    HomeHold home_hold;
    PresetCollection presets;
    lv_obj_t *loading_presets_view;
    bool preview_open;
    uint32_t last_check;
    lv_obj_t *presets_view;
    lv_obj_t *presets_list;
    lv_obj_t *presets_title;
    lv_obj_t *load_message_view;
    lv_obj_t *load_message_title;
    lv_obj_t *load_message_detail;
    lv_obj_t *load_action;

} NFCUi;

void nfc_ui_create(NFCUi *ui, const UiScreens *screens);

void nfc_ui_check_presets(NFCUi *ui);


#endif
