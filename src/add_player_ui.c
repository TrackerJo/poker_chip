#include "add_player_ui.h"
#include <string.h>

static const struct
{
    const char *label;
    const char *letters;
} name_groups[NAME_KEY_COUNT] = {
    {"A-D", "ABCD"},
    {"E-H", "EFGH"},
    {"I-L", "IJKL"},
    {"M-P", "MNOP"},
    {"Q-T", "QRST"},
    {"U-Z", "UVWXYZ"},
};

static void open_game_select(lv_event_t *event)
{
    const AddPlayerUi *ui = lv_event_get_user_data(event);
    ui->screens->open_screen(ui->screens->game_select, 0);
}

static void show_name_keys(AddPlayerUi *ui, const char *letters)
{
    ui->name_key_group = letters;
    size_t count = letters ? strlen(letters) : NAME_KEY_COUNT;
    int32_t columns = count <= 4 ? 2 : 3;
    lv_obj_t *keypad = lv_obj_get_parent(ui->name_keys[0]);
    lv_obj_update_layout(keypad);
    int32_t column_spacing = lv_obj_get_width(keypad) * 61 / 176;
    int32_t row_spacing = lv_obj_get_height(keypad) * 44 / 84;
    for (size_t i = 0; i < NAME_KEY_COUNT; i++)
    {
        lv_obj_t *key = ui->name_keys[i];
        lv_obj_set_hidden(key, i >= count);
        if (i >= count)
            continue;

        int32_t column = (int32_t)i % columns;
        int32_t row = (int32_t)i / columns;
        lv_obj_align(key, LV_ALIGN_CENTER,
                     (2 * column - columns + 1) * column_spacing / 2,
                     (2 * row - 1) * row_spacing / 2);
        lv_obj_t *label = lv_obj_get_child(key, 0);
        if (letters)
            lv_label_set_text_fmt(label, "%c", letters[i]);
        else
            lv_label_set_text(label, name_groups[i].label);
    }
    lv_label_set_text(lv_obj_get_child(ui->space_key, 0),
                      letters ? LV_SYMBOL_LEFT " A-Z" : "Space");
}

static void name_key_clicked(lv_event_t *event)
{
    AddPlayerUi *ui = lv_event_get_user_data(event);
    size_t key = (size_t)lv_obj_get_index(lv_event_get_current_target_obj(event));
    if (ui->name_key_group == NULL)
    {
        show_name_keys(ui, name_groups[key].letters);
    }
    else
    {
        lv_textarea_add_char(ui->name_input, ui->name_key_group[key]);
        show_name_keys(ui, NULL);
    }
}

static void name_space_clicked(lv_event_t *event)
{
    AddPlayerUi *ui = lv_event_get_user_data(event);
    if (ui->name_key_group != NULL)
        show_name_keys(ui, NULL);
    else
        lv_textarea_add_char(ui->name_input, ' ');
}

static void name_delete_clicked(lv_event_t *event)
{
    AddPlayerUi *ui = lv_event_get_user_data(event);
    lv_textarea_delete_char(ui->name_input);
}

static void show_player_count(AddPlayerUi *ui)
{
    lv_label_set_text_fmt(ui->status, "Players %u/%u",
                          (unsigned)ui->game->player_count, (unsigned)ui->game->settings->max_players);
}

static void refresh_actions(AddPlayerUi *ui)
{
    if (ui->game == NULL)
        return;
    if (ui->game->player_count == 0)
    {
        lv_obj_set_hidden(ui->edit_icon, true);
        lv_obj_set_hidden(ui->play_icon, true);
    }
    else
    {
        lv_obj_set_hidden(ui->edit_icon, false);
        lv_obj_set_hidden(ui->play_icon, false);
    }
    if (ui->game->settings == NULL)
        return;

    if (ui->game->player_count == ui->game->settings->max_players)
    {
        lv_obj_set_hidden(ui->add_icon, true);
    }
    else
    {
        lv_obj_set_hidden(ui->add_icon, false);
    }
}

static void show_name_entry(AddPlayerUi *ui)
{
    lv_obj_set_hidden(ui->roster_view, true);
    lv_obj_set_hidden(ui->name_view, false);
    lv_obj_clean(ui->roster_list);
    show_name_keys(ui, NULL);
    show_player_count(ui);
    refresh_actions(ui);
}

static bool add_entered_player(AddPlayerUi *ui)
{
    if (ui->game->player_count >= ui->game->settings->max_players)
    {
        lv_label_set_text(ui->status, "Roster full");
        return false;
    }

    const char *name = lv_textarea_get_text(ui->name_input);
    if (!game_add_player(ui->game, name, 0))
    {
        lv_label_set_text(ui->status, "Name required");
        return false;
    }

    lv_textarea_set_text(ui->name_input, "");
    show_name_keys(ui, NULL);
    show_player_count(ui);
    refresh_actions(ui);
    return true;
}

static void add_player_clicked(lv_event_t *event)
{
    add_entered_player(lv_event_get_user_data(event));
}

static void add_player_screen_loading(lv_event_t *event)
{
    AddPlayerUi *ui = lv_event_get_user_data(event);
    lv_textarea_set_text(ui->name_input, "");
    show_name_entry(ui);
}

static void start_scoring(lv_event_t *event)
{
    AddPlayerUi *ui = lv_event_get_user_data(event);
    const char *name = lv_textarea_get_text(ui->name_input);
    bool has_room = ui->game->player_count < ui->game->settings->max_players;
    if ((ui->game->player_count == 0 || (has_room && name[0] != '\0')) &&
        !add_entered_player(ui))
    {
        return;
    }

    if (!score_service_save_game(ui->game))
    {
        lv_label_set_text(ui->status, "Couldn't queue save");
        return;
    }
    ui->screens->open_screen(ui->screens->score, 0);
}

static lv_obj_t *create_action(lv_obj_t *view, const char *icon, int32_t x,
                               lv_event_cb_t callback, AddPlayerUi *ui)
{
    lv_obj_t *button = create_icon_button(view, icon, callback, ui, REGULAR);
    lv_obj_set_size(button, 85, 54);
    lv_obj_align(button, LV_ALIGN_CENTER, x, 134);
    return button;
}

static void show_empty_roster(AddPlayerUi *ui)
{
    lv_obj_t *label = lv_label_create(ui->roster_list);
    lv_label_set_text(label, "No players yet");
    lv_obj_set_style_text_color(label, lv_color_hex(DARK_BLUE_TEXT), 0);
}

static void remove_player_clicked(lv_event_t *event)
{
    AddPlayerUi *ui = lv_event_get_user_data(event);
    lv_obj_t *row = lv_obj_get_parent(lv_event_get_current_target_obj(event));
    /* Rows follow the order of players in GameState. */
    size_t index = (size_t)lv_obj_get_index(row);
    game_remove_player(ui->game, ui->game->players[index].id);
    lv_obj_delete(row);
    if (ui->game->player_count == 0)
    {
        show_empty_roster(ui);
    }

    refresh_actions(ui);
}

static void open_roster(lv_event_t *event)
{
    AddPlayerUi *ui = lv_event_get_user_data(event);
    lv_obj_set_hidden(ui->name_view, true);
    lv_obj_set_hidden(ui->roster_view, false);

    if (ui->game->player_count == 0)
    {
        show_empty_roster(ui);
    }
    for (size_t index = 0; index < ui->game->player_count; index++)
    {
        lv_obj_t *row = lv_obj_create(ui->roster_list);
        lv_obj_remove_style_all(row);
        lv_obj_set_clickable(row, false);
        lv_obj_set_scrollable(row, false);
        lv_obj_set_size(row, lv_pct(100), 62);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(LIGHT_BLUE), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, ui->game->players[index].name);
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(name, 221);
        lv_obj_set_style_text_color(name, lv_color_hex(DARK_BLUE_TEXT), 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);

        lv_obj_t *remove = create_custom_icon_button(row, LV_SYMBOL_TRASH, remove_player_clicked, ui,
                                                     lv_color_hex(DARK_BLUE_TEXT), REGULAR);
        lv_obj_set_size(remove, 78, 62);
        lv_obj_align(remove, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    lv_obj_update_layout(ui->roster_list);
    lv_obj_scroll_to_y(ui->roster_list, 0, LV_ANIM_OFF);
}

static void close_roster(lv_event_t *event)
{
    show_name_entry(lv_event_get_user_data(event));
}

static void create_roster_view(lv_obj_t *screen, AddPlayerUi *ui)
{
    ui->roster_view = create_view(screen);
    lv_obj_t *title = create_label(ui->roster_view, "Edit players");
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -157);

    ui->roster_list = lv_obj_create(ui->roster_view);
    lv_obj_remove_style_all(ui->roster_list);
    lv_obj_set_size(ui->roster_list, 326, 225);
    lv_obj_align(ui->roster_list, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_flex_flow(ui->roster_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(ui->roster_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(ui->roster_list, 8, 0);
    lv_obj_set_scroll_dir(ui->roster_list, LV_DIR_VER);

    create_action(ui->roster_view, LV_SYMBOL_LEFT, 0, close_roster, ui);
    lv_obj_set_hidden(ui->roster_view, true);
}

static lv_obj_t *create_name_key(lv_obj_t *parent, const char *text,
                                 const lv_font_t *font)
{
    lv_obj_t *key = lv_button_create(parent);
    lv_obj_remove_style_all(key);
    lv_obj_set_style_pad_all(key, 0, 0);
    lv_obj_set_style_radius(key, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(key, 0, 0);
    lv_obj_set_style_bg_color(key, lv_color_hex(0xE8F0FF), 0);
    lv_obj_set_style_bg_opa(key, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(key, lv_color_hex(0xBFD4F5), LV_STATE_PRESSED);
    lv_obj_t *label = lv_label_create(key);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_center(label);
    return key;
}

static void create_name_keyboard(AddPlayerUi *ui)
{
    const lv_font_t *key_font = &lv_font_montserrat_32;
    const lv_font_t *utility_font = &lv_font_montserrat_28;

    lv_obj_t *keypad = lv_obj_create(ui->name_view);
    lv_obj_remove_style_all(keypad);
    lv_obj_set_clickable(keypad, false);
    lv_obj_set_scrollable(keypad, false);
    lv_obj_set_size(keypad, 342, 163);
    lv_obj_align(keypad, LV_ALIGN_CENTER, 0, 0);

    for (size_t i = 0; i < NAME_KEY_COUNT; i++)
    {
        lv_obj_t *key = create_name_key(keypad, "", key_font);
        lv_obj_add_event_cb(key, name_key_clicked, LV_EVENT_SHORT_CLICKED, ui);
        lv_obj_set_size(key, 105, 78);
        ui->name_keys[i] = key;
    }

    ui->space_key = create_name_key(ui->name_view, "Space", utility_font);
    lv_obj_t *delete_key = create_name_key(ui->name_view, LV_SYMBOL_BACKSPACE, utility_font);
    lv_obj_add_event_cb(ui->space_key, name_space_clicked, LV_EVENT_SHORT_CLICKED, ui);
    lv_obj_add_event_cb(delete_key, name_delete_clicked, LV_EVENT_SHORT_CLICKED, ui);
    lv_obj_set_size(ui->space_key, 151, 50);
    lv_obj_set_size(delete_key, 89, 50);
    lv_obj_align(ui->space_key, LV_ALIGN_CENTER, -51, 111);
    lv_obj_align(delete_key, LV_ALIGN_CENTER, 85, 111);
    show_name_keys(ui, NULL);
}

static void create_name_view(AddPlayerUi *ui, lv_obj_t *screen)
{
    const lv_font_t *ui_font = &lv_font_montserrat_28;
    ui->name_view = create_view(screen);
    ui->status = create_label(ui->name_view, "");
    lv_obj_set_style_text_font(ui->status, ui_font, 0);
    lv_obj_set_style_text_color(ui->status, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_set_style_text_letter_space(ui->status, 0, 0);
    lv_obj_align(ui->status, LV_ALIGN_CENTER, 0, -167);

    ui->name_input = lv_textarea_create(ui->name_view);
    lv_textarea_set_one_line(ui->name_input, true);
    lv_obj_set_scroll_dir(ui->name_input, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(ui->name_input, LV_SCROLLBAR_MODE_OFF);
    lv_textarea_set_max_length(ui->name_input, (MAX_PLAYER_NAME_LENGTH - 1) / 4);
    lv_textarea_set_placeholder_text(ui->name_input, "Player name");
    lv_obj_set_width(ui->name_input, 299);
    lv_obj_set_style_text_align(ui->name_input, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(ui->name_input, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_color(ui->name_input, lv_color_hex(0x526680), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_bg_color(ui->name_input, lv_color_hex(0xF4F7FF), 0);
    lv_obj_set_style_border_width(ui->name_input, 0, 0);
    lv_obj_set_style_radius(ui->name_input, 16, 0);
    lv_obj_set_style_pad_hor(ui->name_input, 16, 0);
    lv_obj_set_style_pad_ver(ui->name_input, 8, 0);
    lv_obj_align(ui->name_input, LV_ALIGN_CENTER, 0, -115);
    lv_obj_add_event_cb(ui->name_input, add_player_clicked, LV_EVENT_READY, ui);

    create_name_keyboard(ui);

    ui->back_icon = create_action(ui->name_view, LV_SYMBOL_LEFT, 0, open_game_select, ui);
    ui->add_icon = create_action(ui->name_view, LV_SYMBOL_PLUS, 0, add_player_clicked, ui);
    ui->edit_icon = create_action(ui->name_view, LV_SYMBOL_EDIT, 0, open_roster, ui);
    ui->play_icon = create_action(ui->name_view, LV_SYMBOL_PLAY, 0, start_scoring, ui);
    lv_obj_t *actions[] = {ui->back_icon, ui->add_icon, ui->edit_icon, ui->play_icon};
    for (size_t i = 0; i < sizeof actions / sizeof actions[0]; i++)
    {
        lv_obj_t *button = actions[i];
        lv_obj_set_size(button, 68, 54);
        lv_obj_align(button, LV_ALIGN_CENTER, (int32_t)i * 68 - 102, 167);
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_text_font(lv_obj_get_child(button, 0), ui_font, 0);
    }
    refresh_actions(ui);
}

void add_player_ui_create(AddPlayerUi *ui, const UiScreens *screens)
{
    ui->screens = screens;
    lv_obj_t *screen = screens->add_player;
    lv_obj_t *face = create_round_screen_background(screen);

    create_name_view(ui, screen);

    create_roster_view(screen, ui);
    home_hold_attach(&ui->home_hold, face, screens);
    lv_obj_add_event_cb(screen, add_player_screen_loading, LV_EVENT_SCREEN_LOAD_START, ui);
}
