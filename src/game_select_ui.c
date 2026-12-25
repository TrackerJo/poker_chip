#include "game_select_ui.h"
#include "components.h"
#include "game_settings.h"

typedef struct
{
    const UiScreens *screens;
    GameState *game;
    ScoreUi *score_ui;
    const GameSettings *settings;
} GameSelection;

static const struct
{
    const char *label;
    GameKind kind;
} games[] = {
    {"Euchre", EUCHRE},
    {"Oh Hell", OH_HELL},
    {"Pinochle", PINOCHLE},
    {"Cribbage", CRIBBAGE},
    {"Score Counter", GAME_POINT_COUNTER},
};

static void open_game(lv_event_t *event)
{
    const GameSelection *selection = lv_event_get_user_data(event);
    if (!game_start(selection->game, selection->settings))
    {
        return;
    }
    score_ui_load(selection->score_ui);
    selection->screens->open_screen(selection->screens->add_player, 0);
}

void game_select_ui_create(const UiScreens *screens, GameState *game, ScoreUi *score_ui)
{
    lv_obj_t *screen = screens->game_select;
    lv_obj_t *face = create_round_screen_background(screen);

    lv_obj_t *title = create_label(screen, "Select a game");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_letter_space(title, 0, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 58);

    lv_obj_t *list = lv_obj_create(screen);
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, 326, 240);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(list, LV_RADIUS_CIRCLE, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, lv_color_hex(RING), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(list, 12, 0);
    lv_obj_set_style_pad_column(list, 16, 0);
    lv_obj_align(list, LV_ALIGN_CENTER, 0, 8);
    lv_obj_set_gesture_bubble(list, true);
    lv_obj_set_clickable(list, true);
    home_hold_add_target(&home_hold, list);

    static GameSelection selections[sizeof games / sizeof games[0]];
    for (size_t i = 0; i < sizeof games / sizeof games[0]; i++)
    {
        selections[i] = (GameSelection){
            .screens = screens,
            .game = game,
            .score_ui = score_ui,
            .settings = game_settings_for_kind(games[i].kind),
        };
        lv_obj_t *button = create_button(list, games[i].label, open_game, &selections[i]);
        lv_obj_set_size(button, 148, 70);
        lv_obj_set_style_pad_all(button, 0, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(RING), 0);
        lv_obj_t *label = lv_obj_get_child(button, 0);
        lv_obj_set_width(label, 132);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    }
    home_hold_attach(&home_hold, face, screens);
}
