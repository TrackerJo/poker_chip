#include "home_ui.h"
#include "components.h"

LV_IMAGE_DECLARE(point_counter_icon);

static void open_game_select(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->game_select, 0);
}

static void open_retro(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->retro, 0);
}

void home_ui_create(const UiScreens *screens)
{
    lv_obj_t *screen = screens->home;
    create_round_screen_background(screen);
    lv_obj_t *icon = create_app_icon(screen, &point_counter_icon, open_game_select, (void *)screens);
    lv_obj_align(icon, LV_ALIGN_CENTER, -38, -8);

    lv_obj_t *score_label = create_label(screen, "Score");
    lv_obj_align(score_label, LV_ALIGN_CENTER, -38, 25);

    lv_obj_t *retro_icon = create_icon_button_with_color(screen, LV_SYMBOL_IMAGE,
                                      open_retro, (void *)screens, lv_color_hex(0x173b31));
    lv_obj_set_size(retro_icon, 32, 32);
    lv_obj_set_style_radius(retro_icon, 8, 0);
    lv_obj_set_style_bg_color(retro_icon, lv_color_hex(0xb9dfba), 0);
    lv_obj_set_style_bg_opa(retro_icon, LV_OPA_COVER, 0);
    lv_obj_set_style_opa(retro_icon, LV_OPA_70, LV_STATE_PRESSED);
    lv_obj_align(retro_icon, LV_ALIGN_CENTER, 38, -8);
    lv_obj_t *retro_label = create_label(screen, "Retro");
    lv_obj_align(retro_label, LV_ALIGN_CENTER, 38, 25);
}
