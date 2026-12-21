#include "music_ui.h"

void music_ui_create(MusicUi *ui, const UiScreens *screens)
{
    ui->screens = screens;
    lv_obj_t *screen = screens->music;
    lv_obj_t *face = create_round_screen_background(screen);

    lv_display_t *display = lv_obj_get_display(screen);
    int32_t diameter = LV_MIN(lv_display_get_horizontal_resolution(display),
                              lv_display_get_vertical_resolution(display));
    home_hold_attach(&ui->home_hold, face, screens);

}
