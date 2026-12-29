#include "home_ui.h"
#include "app_icons.h"
#include "components.h"

static void open_game_select(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->game_select, 0);
}

static void open_music(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->music, 0);
}

static void open_random(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->random, 0);
}

static void open_voice(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->voice, 0);
}

static void open_alarm(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->alarm, 0);
}

static void open_nfc(lv_event_t *event)
{
    const UiScreens *screens = lv_event_get_user_data(event);
    screens->open_screen(screens->nfc, 0);
}

void home_ui_create(const UiScreens *screens)
{
    lv_obj_t *screen = screens->home;
    create_round_screen_background(screen);

    lv_event_cb_t open_score = screens->open_score ? screens->open_score : open_game_select;
    void *score_data = screens->open_score ? screens->open_score_data : (void *)screens;
    lv_obj_t *score_app_icon = create_app_icon(screen, &score_icon, open_score, score_data);
    lv_obj_align(score_app_icon, LV_ALIGN_CENTER, -74, -109);

    lv_obj_t *music_app_icon = create_app_icon(screen, &music_icon, open_music, (void *)screens);
    lv_obj_align(music_app_icon, LV_ALIGN_CENTER, 74, -109);

    lv_obj_t *voice_app_icon = create_app_icon(screen, &voice_notes_icon, open_voice, (void *)screens);
    lv_obj_align(voice_app_icon, LV_ALIGN_CENTER, -118, 0);

    lv_obj_t *golf_app_icon = create_app_icon(screen, &golf_icon, open_game_select, (void *)screens);
    lv_obj_align(golf_app_icon, LV_ALIGN_CENTER, 118, 0);

    if (screens->random)
    {
        lv_obj_t *random_app_icon = create_app_icon(screen, &random_icon, open_random, (void *)screens);
        lv_obj_center(random_app_icon);
    }

    lv_obj_t *nfc_app_icon = create_app_icon(screen, &nfc_icon, open_nfc, (void *)screens);
    lv_obj_align(nfc_app_icon, LV_ALIGN_CENTER, -74, 109);

    lv_obj_t *alarm_app_icon = create_app_icon(screen, &alarm_icon, open_alarm, (void *)screens);
    lv_obj_align(alarm_app_icon, LV_ALIGN_CENTER, 74, 109);
}
