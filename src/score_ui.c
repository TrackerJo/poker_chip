#include "score_ui.h"
#include <stdio.h>

LV_FONT_DECLARE(scoreboard_podium_48);
LV_FONT_DECLARE(card_suits_94);
LV_FONT_DECLARE(card_suits_48);

enum
{
    HAND_STATUS_TIME_MS = 2000,
    SCORE_DRAG_PIXELS_PER_POINT = 31,
    ROUND_CONTROL_SIZE = 78,
};

static void score_face_clicked(lv_event_t *event);
static void score_face_pressed(lv_event_t *event);
static void score_face_pressing(lv_event_t *event);
static void score_face_swiped(lv_event_t *event);
static void minus_icon_held(lv_event_t *event);
static void plus_icon_held(lv_event_t *event);
static void minus_icon_held_ended(lv_event_t *event);
static void plus_icon_held_ended(lv_event_t *event);

static bool has_multiple_fields(const ScoreUi *ui)
{
    return ui->game->settings != NULL && ui->game->settings->score_field_count > 1;
}

static void clear_hand_status(lv_timer_t *timer)
{
    ScoreUi *ui = lv_timer_get_user_data(timer);
    ui->hand_status_timer = NULL;
    lv_timer_delete(timer);
    lv_label_set_text(ui->hand_status, "");
    if (lv_obj_is_hidden(ui->added_label))
        lv_obj_set_hidden(ui->action_row, false);
}

static void save_dirty_score(ScoreUi *ui)
{
    if (ui->score_dirty && !lv_obj_has_state(ui->end_icon, LV_STATE_DISABLED) &&
        score_service_save_game(ui->game))
    {
        ui->score_dirty = false;
    }
}

static void score_press_ended(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
        save_dirty_score(ui);

    home_hold_cancel(&ui->home_hold);
    if (code == LV_EVENT_SCREEN_UNLOAD_START && ui->hand_status_timer != NULL)
        clear_hand_status(ui->hand_status_timer);

    lv_obj_set_hidden(ui->added_label, true);
    lv_obj_set_hidden(ui->plus_icon, false);
    lv_obj_set_hidden(ui->minus_icon, false);
    lv_obj_set_hidden(ui->action_row, ui->hand_status_timer != NULL);
    lv_obj_set_hidden(ui->field_tabs, !has_multiple_fields(ui));

    lv_obj_set_hidden(ui->hand_status, !has_multiple_fields(ui) && ui->hand_status_timer == NULL);
}

static void home_hold_started(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    if (!ui->drag_scoring && !lv_obj_has_state(ui->end_icon, LV_STATE_DISABLED))
        home_hold_start(&ui->home_hold, lv_event_get_indev(event));
}

static void show_score(ScoreUi *ui, int score)
{
    bool large_score = score <= -10000 || score >= 10000;
    const lv_font_t *font = large_score ? &lv_font_montserrat_28 : &ui_display_94;
    if (lv_obj_get_style_text_font(ui->score_label, 0) != font)
    {
        lv_obj_set_style_text_font(ui->score_label, font, 0);
    }
    lv_label_set_text_fmt(ui->score_label, "%d", score);
}

static void refresh_score_value(ScoreUi *ui)
{
    const GameState *game = ui->game;
    int value;
    if (game_get_field(game, game->active_player, ui->active_field, &value))
    {
        show_score(ui, value);
    }
    else
    {
        lv_obj_set_style_text_font(ui->score_label, &ui_display_94, 0);
        lv_label_set_text(ui->score_label, "-");
    }
}

static bool pinochle_needs_bid(const GameState *game)
{
    if (game->settings == NULL || game->settings->kind != PINOCHLE)
        return false;

    for (size_t player = 0; player < game->player_count; player++)
    {
        int winner;
        if (game_get_field(game, player, PINOCHLE_WINNER, &winner) && winner == 1)
            return false;
    }

    return true;
}

static bool oh_hell_bidding(const ScoreUi *ui)
{
    return ui->game->settings != NULL && ui->game->settings->kind == OH_HELL &&
           ui->active_field == OH_HELL_BID;
}

static void score_ui_refresh(ScoreUi *ui)
{
    const GameState *game = ui->game;
    bool multiple_fields = has_multiple_fields(ui);
    bool needs_bid = pinochle_needs_bid(game) || oh_hell_bidding(ui);
    lv_obj_set_hidden(ui->field_tabs, !multiple_fields);
    lv_obj_set_hidden(ui->hand_status, !multiple_fields && ui->hand_status_timer == NULL);
    lv_obj_set_hidden(ui->finish_hand_button, !multiple_fields);
    lv_obj_align(ui->action_row, LV_ALIGN_CENTER, 0, 101);
    if (multiple_fields)
    {
        for (size_t field = 0; field < MAX_SCORE_FIELDS; field++)
        {
            lv_obj_t *tab = lv_obj_get_child(ui->field_tabs, (int32_t)field);
            bool visible = field < game->settings->score_field_count &&
                           !game->settings->score_fields[field].hidden;
            if (game->settings->kind == OH_HELL)
                visible = field == ui->active_field;
            else if (game->settings->kind == PINOCHLE)
            {
                if (field == PINOCHLE_BID)
                    visible = needs_bid;
                else if (field == PINOCHLE_POINTS)
                    visible = !needs_bid;
            }
            lv_obj_set_hidden(tab, !visible);
            if (visible)
            {
                bool selected = field == ui->active_field;
                lv_obj_t *label = lv_obj_get_child(tab, 0);
                lv_obj_set_state(tab, LV_STATE_CHECKED, selected);
                lv_obj_set_style_text_color(label, selected ? lv_color_hex(0x12274A) : lv_color_white(), 0);
                lv_label_set_text(label, game->settings->score_fields[field].label);
            }
        }
    }

    const char *action = needs_bid ? "Set Bid" : "Finish Hand";
    lv_label_set_text(lv_obj_get_child(ui->finish_hand_button, 0), action);

    if (game->active_player >= game->player_count)
    {
        lv_label_set_text(ui->player_label, "");
        show_score(ui, 0);
        return;
    }

    const Player *player = &game->players[game->active_player];
    lv_label_set_text(ui->player_label, player->name);
    refresh_score_value(ui);
}

static void select_score_field(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    size_t field = (size_t)lv_obj_get_index(lv_event_get_current_target_obj(event));
    if (!has_multiple_fields(ui) || field >= ui->game->settings->score_field_count ||
        field == ui->active_field)
        return;

    ui->active_field = field;
    score_ui_refresh(ui);
}

static void create_field_tabs(ScoreUi *ui)
{
    ui->field_tabs = lv_obj_create(ui->score_view);
    lv_obj_remove_style_all(ui->field_tabs);
    lv_obj_set_clickable(ui->field_tabs, false);
    lv_obj_set_scrollable(ui->field_tabs, false);
    lv_obj_set_size(ui->field_tabs, 307, 58);
    lv_obj_set_style_pad_all(ui->field_tabs, 6, 0);
    lv_obj_set_style_pad_column(ui->field_tabs, 4, 0);
    lv_obj_set_style_radius(ui->field_tabs, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui->field_tabs, lv_color_hex(DARK_BLUE), 0);
    lv_obj_set_style_bg_opa(ui->field_tabs, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(ui->field_tabs, LV_FLEX_FLOW_ROW);
    lv_obj_align(ui->field_tabs, LV_ALIGN_CENTER, 0, -130);

    /* Keep each tab's child index equal to its score field index. */
    for (size_t field = 0; field < MAX_SCORE_FIELDS; field++)
    {
        lv_obj_t *tab = create_icon_button(ui->field_tabs, "", select_score_field, ui, REGULAR);
        lv_obj_set_gesture_bubble(tab, false);
        lv_obj_set_height(tab, lv_pct(100));
        lv_obj_set_flex_grow(tab, 1);
        lv_obj_set_style_radius(tab, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(tab, lv_color_hex(0xE8F0FF), 0);
        lv_obj_set_style_bg_opa(tab, LV_OPA_COVER, 0);

        lv_obj_t *label = lv_obj_get_child(tab, 0);
        lv_obj_set_width(label, lv_pct(100));
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_28, 0);
    }
}

static void show_hand_status(ScoreUi *ui, const char *message)
{
    if (ui->hand_status_timer == NULL)
        ui->hand_status_timer = lv_timer_create(clear_hand_status, HAND_STATUS_TIME_MS, ui);
    else
        lv_timer_reset(ui->hand_status_timer);
    if (ui->hand_status_timer != NULL)
    {
        lv_label_set_text(ui->hand_status, message);
        lv_obj_align_to(ui->hand_status, ui->action_row, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_hidden(ui->hand_status, false);
        lv_obj_set_hidden(ui->action_row, true);
    }
}

static void set_pinochle_bid(ScoreUi *ui)
{
    GameState *game = ui->game;
    int bid;
    if (!game_get_field(game, game->active_player, PINOCHLE_BID, &bid))
    {
        show_hand_status(ui, "Enter a value");
        return;
    }

    for (size_t player = 0; player < game->player_count; player++)
    {
        bool winner = player == game->active_player;
        game_set_field(game, player, PINOCHLE_WINNER, winner);
        int other_bid;
        if (!winner && !game_get_field(game, player, PINOCHLE_BID, &other_bid))
            game_set_field(game, player, PINOCHLE_BID, 0);
    }

    ui->active_field = PINOCHLE_POINTS;
    score_ui_refresh(ui);
}

static void set_oh_hell_bids(ScoreUi *ui)
{
    GameState *game = ui->game;
    if (game->player_count == 0)
    {
        show_hand_status(ui, "No hand to finish");
        return;
    }

    for (size_t player = 0; player < game->player_count; player++)
    {
        int bid;
        if (!game_get_field(game, player, OH_HELL_BID, &bid))
        {
            game->active_player = player;
            score_ui_refresh(ui);
            show_hand_status(ui, "Enter a value (- for 0)");
            return;
        }
    }

    ui->active_field = OH_HELL_TRICKS;
    score_ui_refresh(ui);
}

static void hand_action_clicked(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    if (ui->hand_status_timer != NULL)
        return;

    if (oh_hell_bidding(ui))
    {
        set_oh_hell_bids(ui);
        score_service_save_game(ui->game);
        return;
    }

    if (pinochle_needs_bid(ui->game))
    {
        set_pinochle_bid(ui);
        score_service_save_game(ui->game);
        return;
    }

    size_t missing_player, missing_field;
    switch (game_finish_hand(ui->game, &missing_player, &missing_field))
    {
    case FINISH_HAND_OK:
        ui->active_field = 0;
        score_ui_refresh(ui);
        show_hand_status(ui, "Hand saved");
        score_service_save_game(ui->game);
        break;
    case FINISH_HAND_MISSING_FIELD:
        ui->game->active_player = missing_player;
        ui->active_field = missing_field;
        score_ui_refresh(ui);
        show_hand_status(ui, ui->game->settings->score_fields[missing_field].min_value == 0
                                 ? "Enter a value (- for 0)"
                                 : "Enter a value");
        break;
    case FINISH_HAND_SCORE_OUT_OF_RANGE:
        show_hand_status(ui, "Total out of range");
        break;
    case FINISH_HAND_NO_MEMORY:
        show_hand_status(ui, "Out of memory");
        break;
    case FINISH_HAND_UNAVAILABLE:
        show_hand_status(ui, "No hand to finish");
        break;
    }
}

static void show_score_view(ScoreUi *ui)
{
    lv_obj_set_hidden(ui->leaderboard_view, true);
    lv_obj_set_hidden(ui->trump_view, true);
    lv_obj_set_hidden(ui->score_view, false);
    lv_obj_clean(ui->leaderboard_list);
}

static void score_screen_loading(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    ui->session_active = true;
    show_score_view(ui);
    home_hold_cancel(&ui->home_hold);
    score_ui_refresh(ui);
}

static void create_action(lv_obj_t *view, const char *icon, int32_t x,
                          lv_event_cb_t callback, ScoreUi *ui)
{
    lv_obj_t *button = create_icon_button(view, icon, callback, ui, REGULAR);
    lv_obj_set_size(button, 85, 54);
    lv_obj_align(button, LV_ALIGN_CENTER, x, 134);
}

static void close_leaderboard_view(lv_event_t *event)
{
    show_score_view(lv_event_get_user_data(event));
}

static void create_leaderboard_view(lv_obj_t *screen, ScoreUi *ui)
{
    ui->leaderboard_view = create_view(screen);
    lv_obj_set_clickable(ui->leaderboard_view, true);
    lv_obj_set_press_lock(ui->leaderboard_view, true);
    lv_obj_add_event_cb(ui->leaderboard_view, score_face_pressed, LV_EVENT_PRESSED, ui);
    lv_obj_add_event_cb(ui->leaderboard_view, home_hold_started, LV_EVENT_LONG_PRESSED, ui);
    lv_obj_add_event_cb(ui->leaderboard_view, score_press_ended, LV_EVENT_RELEASED, ui);
    lv_obj_add_event_cb(ui->leaderboard_view, score_press_ended, LV_EVENT_PRESS_LOST, ui);
    lv_obj_add_event_cb(ui->leaderboard_view, score_press_ended, LV_EVENT_SCROLL_BEGIN, ui);

    lv_obj_t *title = create_label(ui->leaderboard_view, "Leaderboard");
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -157);

    ui->leaderboard_list = lv_obj_create(ui->leaderboard_view);
    lv_obj_remove_style_all(ui->leaderboard_list);
    lv_obj_set_size(ui->leaderboard_list, 326, 225);
    lv_obj_align(ui->leaderboard_list, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_flex_flow(ui->leaderboard_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(ui->leaderboard_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(ui->leaderboard_list, 8, 0);
    lv_obj_set_scroll_dir(ui->leaderboard_list, LV_DIR_VER);
    lv_obj_set_event_bubble(ui->leaderboard_list, true);

    create_action(ui->leaderboard_view, LV_SYMBOL_LEFT, 0, close_leaderboard_view, ui);
    lv_obj_set_hidden(ui->leaderboard_view, true);
}

static void select_player(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    lv_obj_t *row = lv_event_get_current_target_obj(event);
    const Player *player = lv_obj_get_user_data(row);

    ui->game->active_player = (size_t)(player - ui->game->players);
    show_score_view(ui);
    score_ui_refresh(ui);
}

static void open_leaderboard_view(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    lv_obj_set_hidden(ui->score_view, true);
    lv_obj_set_hidden(ui->leaderboard_view, false);

    size_t player_count = ui->game->player_count;
    Player *ranked_players[ui->game->settings->max_players];
    for (size_t index = 0; index < player_count; index++)
    {
        Player *player = &ui->game->players[index];
        size_t rank = index;
        while (rank > 0 && ranked_players[rank - 1]->score < player->score)
        {
            ranked_players[rank] = ranked_players[rank - 1];
            rank--;
        }
        ranked_players[rank] = player;
    }

    for (size_t index = 0; index < player_count; index++)
    {
        Player *player = ranked_players[index];
        lv_obj_t *row = lv_obj_create(ui->leaderboard_list);
        lv_obj_remove_style_all(row);
        lv_obj_set_clickable(row, true);
        lv_obj_set_scrollable(row, false);
        lv_obj_set_size(row, lv_pct(100), 62);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(LIGHT_BLUE), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_user_data(row, player);
        lv_obj_add_event_cb(row, select_player, LV_EVENT_SHORT_CLICKED, ui);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, player->name);
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_width(name, 221);
        lv_obj_set_style_text_color(name, lv_color_hex(DARK_BLUE_TEXT), 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);

        lv_obj_t *score = lv_label_create(row);
        lv_label_set_text_fmt(score, "%d", player->score);
        lv_label_set_long_mode(score, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_color(score, lv_color_hex(DARK_BLUE_TEXT), 0);
        lv_obj_set_width(score, LV_SIZE_CONTENT);
        lv_obj_align(score, LV_ALIGN_RIGHT_MID, -16, 0);
    }
    lv_obj_update_layout(ui->leaderboard_list);
    lv_obj_scroll_to_y(ui->leaderboard_list, 0, LV_ANIM_OFF);
}

static void close_trump_view(lv_event_t *event)
{
    show_score_view(lv_event_get_user_data(event));
}

static void open_trump_view(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    lv_obj_set_hidden(ui->score_view, true);
    lv_obj_set_hidden(ui->trump_view, false);
}

static void select_trump_suit(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    lv_obj_t *suit_button = lv_event_get_current_target_obj(event);
    lv_obj_t *suit_label = lv_obj_get_child(suit_button, 0);
    lv_obj_t *trump_label = lv_obj_get_child(ui->trump_icon, 0);
    lv_label_set_text(trump_label, lv_label_get_text(suit_label));
    lv_obj_set_style_text_color(trump_label,
                                lv_obj_get_style_text_color(suit_label, LV_PART_MAIN),
                                LV_PART_MAIN);
    show_score_view(ui);
}

static void create_trump_view(lv_obj_t *screen, ScoreUi *ui)
{
    ui->trump_view = create_view(screen);
    lv_obj_set_clickable(ui->trump_view, true);
    lv_obj_set_press_lock(ui->trump_view, true);
    lv_obj_add_event_cb(ui->trump_view, score_face_pressed, LV_EVENT_PRESSED, ui);
    lv_obj_add_event_cb(ui->trump_view, home_hold_started, LV_EVENT_LONG_PRESSED, ui);
    lv_obj_add_event_cb(ui->trump_view, score_press_ended, LV_EVENT_RELEASED, ui);
    lv_obj_add_event_cb(ui->trump_view, score_press_ended, LV_EVENT_PRESS_LOST, ui);
    lv_obj_add_event_cb(ui->trump_view, score_press_ended, LV_EVENT_SCROLL_BEGIN, ui);

    lv_obj_t *title = create_label(ui->trump_view, "Trump Suit");
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -157);

    lv_obj_t *red_row = lv_obj_create(ui->trump_view);
    lv_obj_remove_style_all(red_row);
    lv_obj_set_clickable(red_row, false);
    lv_obj_set_scrollable(red_row, false);
    lv_obj_set_size(red_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(red_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(red_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(red_row, 16, 0);
    lv_obj_align(red_row, LV_ALIGN_CENTER, 0, -50);

    lv_obj_t *hearts = create_custom_icon_button(
        red_row, "♥", select_trump_suit, ui, lv_color_hex(0xD32F2F), REGULAR);
    lv_obj_set_style_text_font(hearts, &card_suits_94, LV_PART_MAIN);
    lv_obj_set_size(hearts, 93, 93);

    lv_obj_t *diamonds = create_custom_icon_button(
        red_row, "♦", select_trump_suit, ui, lv_color_hex(0xD32F2F), REGULAR);
    lv_obj_set_style_text_font(diamonds, &card_suits_94, LV_PART_MAIN);
    lv_obj_set_size(diamonds, 93, 93);

    lv_obj_t *black_row = lv_obj_create(ui->trump_view);
    lv_obj_remove_style_all(black_row);
    lv_obj_set_clickable(black_row, false);
    lv_obj_set_scrollable(black_row, false);
    lv_obj_set_size(black_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(black_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(black_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(black_row, 16, 0);
    lv_obj_align(black_row, LV_ALIGN_CENTER, 0, 50);

    lv_obj_t *spades = create_custom_icon_button(
        black_row, "♠", select_trump_suit, ui, lv_color_hex(0x000000), REGULAR);
    lv_obj_set_style_text_font(spades, &card_suits_94, LV_PART_MAIN);
    lv_obj_set_size(spades, 93, 93);

    lv_obj_t *clubs = create_custom_icon_button(
        black_row, "♣", select_trump_suit, ui, lv_color_hex(0x000000), REGULAR);
    lv_obj_set_style_text_font(clubs, &card_suits_94, LV_PART_MAIN);
    lv_obj_set_size(clubs, 93, 93);

    create_action(ui->trump_view, LV_SYMBOL_LEFT, 0, close_trump_view, ui);
    lv_obj_set_hidden(ui->trump_view, true);
}

static void draw_euchre_buttons(ScoreUi *ui)
{
    ui->trump_icon = create_custom_icon_button(
        ui->action_row, "♥", open_trump_view, ui, lv_color_hex(0xD32F2F), REGULAR);
    lv_obj_set_style_text_font(ui->trump_icon, &card_suits_48, LV_PART_MAIN);
    lv_obj_set_size(ui->trump_icon, 85, 85);
}

static void draw_trump_buttons(ScoreUi *ui)
{
    ui->trump_icon = create_custom_icon_button(
        ui->bottom_row, "♥", open_trump_view, ui, lv_color_hex(0xD32F2F), REGULAR);
    lv_obj_move_to_index(ui->trump_icon, 0);
    lv_obj_set_style_text_font(ui->trump_icon, &card_suits_48, LV_PART_MAIN);
    lv_obj_set_size(ui->trump_icon, 65, 85);
}

static void style_round_control(lv_obj_t *button)
{
    lv_obj_set_size(button, ROUND_CONTROL_SIZE, ROUND_CONTROL_SIZE);
    lv_obj_set_gesture_bubble(button, false);
    lv_obj_set_press_lock(button, true);
    lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0xE8F0FF), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_40, LV_STATE_PRESSED);
}

static lv_obj_t *create_score_step_button(lv_obj_t *parent, const char *symbol,
                                          lv_event_cb_t holding, lv_event_cb_t released,
                                          ScoreUi *ui)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_remove_style_all(button);
    style_round_control(button);
    lv_obj_t *label = create_label(button, symbol);
    lv_obj_set_style_text_letter_space(label, 0, 0);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, holding, LV_EVENT_PRESSING, ui);
    lv_obj_add_event_cb(button, released, LV_EVENT_RELEASED, ui);
    lv_obj_add_event_cb(button, released, LV_EVENT_PRESS_LOST, ui);
    return button;
}

static void end_icon_pressed(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    if (score_service_end_game(ui->game))
    {
        home_hold_cancel(&ui->home_hold);
        lv_obj_add_state(ui->end_icon, LV_STATE_DISABLED);
        lv_obj_set_state(ui->screens->score, LV_STATE_DISABLED, true);
    }
    else show_hand_status(ui, "Could not save. Retry");
}

void score_ui_check_storage(ScoreUi *ui)
{
    ScoreStorageResult result = score_service_check_storage();
    if (result == SCORE_STORAGE_ENDED)
    {
        ui->score_dirty = false;
        ui->session_active = false;
    }
    if (result == SCORE_STORAGE_ENDED || result == SCORE_STORAGE_END_FAILED)
    {
        lv_obj_remove_state(ui->end_icon, LV_STATE_DISABLED);
        lv_obj_set_state(ui->screens->score, LV_STATE_DISABLED, false);
    }

    if (result == SCORE_STORAGE_SAVE_FAILED || result == SCORE_STORAGE_END_FAILED)
    {
        const char *message = result == SCORE_STORAGE_SAVE_FAILED ? "Couldn't save game" : "Couldn't end game";
        if (lv_screen_active() == ui->screens->score)
            show_hand_status(ui, message);
        else
            fprintf(stderr, "%s\n", message);
    }
    else if (result == SCORE_STORAGE_ENDED && lv_screen_active() == ui->screens->score)
    {
        ui->screens->open_screen(ui->screens->home, 0);
    }
}

void score_ui_load(ScoreUi *ui)
{
    ui->active_field = 0;
    ui->score_dirty = false;
    ui->session_active = false;
    if (ui->trump_icon != NULL)
    {
        lv_obj_delete(ui->trump_icon);
        ui->trump_icon = NULL;
    }
    if (ui->game->settings != NULL && ui->game->settings->kind == EUCHRE)
    {
        draw_euchre_buttons(ui);
    }

    if (ui->game->settings != NULL && ui->game->settings->kind == OH_HELL)
    {
        draw_trump_buttons(ui);
    }
}

void score_ui_create(ScoreUi *ui, const UiScreens *screens)
{
    ui->screens = screens;
    lv_obj_t *screen = screens->score;
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    lv_obj_t *face = lv_obj_create(screen);
    lv_obj_remove_style_all(face);
    lv_obj_set_scrollable(face, false);
    lv_obj_set_clickable(face, false);
    lv_obj_set_size(face, lv_pct(100), lv_pct(100));
    lv_obj_center(face);
    lv_obj_set_style_radius(face, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(face, lv_color_hex(BACKGROUND), 0);
    lv_obj_set_style_bg_opa(face, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(face, 19, 0);
    lv_obj_set_style_border_color(face, lv_color_hex(RING), 0);

    ui->score_view = create_view(screen);
    lv_obj_set_clickable(ui->score_view, true);
    lv_obj_set_press_lock(ui->score_view, true);
    lv_obj_set_gesture_bubble(ui->score_view, false);

    create_field_tabs(ui);

    lv_obj_t *caption = create_label(ui->score_view, NULL);
    lv_obj_set_width(caption, 350);
    lv_label_set_long_mode(caption, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(caption, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(caption, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(caption, 4, 0);
    lv_obj_align(caption, LV_ALIGN_CENTER, 0, -74);

    lv_obj_t *score_row = lv_obj_create(ui->score_view);
    lv_obj_remove_style_all(score_row);
    lv_obj_set_clickable(score_row, false);
    lv_obj_set_scrollable(score_row, false);
    lv_obj_set_size(score_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(score_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(score_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(score_row, 16, 0);
    lv_obj_align(score_row, LV_ALIGN_CENTER, 0, 0);

    ui->minus_icon = create_score_step_button(score_row, LV_SYMBOL_MINUS, minus_icon_held,
                                              minus_icon_held_ended, ui);

    lv_obj_t *score = lv_label_create(score_row);
    lv_obj_set_width(score, LV_SIZE_CONTENT);
    lv_obj_set_style_min_width(score, 186, 0);
    lv_obj_set_style_text_align(score, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(score, lv_color_hex(0xFFFFFF), 0);

    ui->hand_status = create_label(ui->score_view, "");
    lv_obj_set_style_text_letter_space(ui->hand_status, 0, 0);

    ui->plus_icon = create_score_step_button(score_row, LV_SYMBOL_PLUS, plus_icon_held,
                                             plus_icon_held_ended, ui);

    ui->added_label = lv_label_create(ui->score_view);
    lv_obj_set_style_text_color(ui->added_label, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_set_style_bg_color(ui->added_label, lv_color_hex(0xDCE9FF), 0);
    lv_obj_set_style_bg_opa(ui->added_label, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(ui->added_label, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_ver(ui->added_label, 6, 0);
    lv_obj_set_style_pad_hor(ui->added_label, 16, 0);
    lv_obj_align(ui->added_label, LV_ALIGN_CENTER, 0, 74);
    lv_obj_set_hidden(ui->added_label, true);

    ui->action_row = lv_obj_create(ui->score_view);
    lv_obj_remove_style_all(ui->action_row);
    lv_obj_set_clickable(ui->action_row, false);
    lv_obj_set_scrollable(ui->action_row, false);
    lv_obj_set_size(ui->action_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(ui->action_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui->action_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(ui->action_row, 16, 0);

    ui->leaderboard_icon = create_icon_button(
        ui->action_row, "\xEE\x80\x80", open_leaderboard_view, ui, REGULAR);
    lv_obj_set_style_text_font(lv_obj_get_child(ui->leaderboard_icon, 0), &scoreboard_podium_48, 0);
    style_round_control(ui->leaderboard_icon);

    ui->finish_hand_button = create_button(ui->action_row, "Finish Hand", hand_action_clicked, ui);
    lv_obj_set_size(ui->finish_hand_button, 217, ROUND_CONTROL_SIZE);
    lv_obj_set_gesture_bubble(ui->finish_hand_button, false);
    lv_obj_set_style_radius(ui->finish_hand_button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(ui->finish_hand_button, lv_color_hex(DARK_BLUE), 0);
    lv_obj_set_style_shadow_width(ui->finish_hand_button, 0, 0);

    ui->bottom_row = lv_obj_create(ui->score_view);
    lv_obj_remove_style_all(ui->bottom_row);
    lv_obj_set_clickable(ui->bottom_row, false);
    lv_obj_set_scrollable(ui->bottom_row, false);
    lv_obj_set_size(ui->bottom_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(ui->bottom_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ui->bottom_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(ui->bottom_row, 4, 0);

    ui->end_icon = create_icon_button(ui->bottom_row, LV_SYMBOL_STOP, end_icon_pressed, ui, REGULAR);
    lv_obj_set_size(ui->end_icon, 65, 85);
    lv_obj_align(ui->bottom_row, LV_ALIGN_CENTER, 0, 179);

    create_leaderboard_view(screen, ui);
    create_trump_view(screen, ui);

    home_hold_create(&ui->home_hold, screen, screens);
    ui->player_label = caption;
    ui->score_label = score;
    score_ui_refresh(ui);

    lv_obj_add_event_cb(ui->score_view, score_face_pressed, LV_EVENT_PRESSED, ui);
    lv_obj_add_event_cb(ui->score_view, score_face_pressing, LV_EVENT_PRESSING, ui);
    lv_obj_add_event_cb(ui->score_view, score_face_clicked, LV_EVENT_SHORT_CLICKED, ui);
    lv_obj_add_event_cb(ui->score_view, home_hold_started, LV_EVENT_LONG_PRESSED, ui);
    lv_obj_add_event_cb(ui->score_view, score_press_ended, LV_EVENT_RELEASED, ui);
    lv_obj_add_event_cb(ui->score_view, score_press_ended, LV_EVENT_PRESS_LOST, ui);
    lv_obj_add_event_cb(ui->score_view, score_face_swiped, LV_EVENT_GESTURE, ui);
    lv_obj_add_event_cb(screen, score_screen_loading, LV_EVENT_SCREEN_LOAD_START, ui);
    lv_obj_add_event_cb(screen, score_press_ended, LV_EVENT_SCREEN_UNLOAD_START, ui);
}

static void change_score_field(ScoreUi *ui, int change)
{
    GameState *game = ui->game;
    size_t player = game->active_player;
    if (player >= game->player_count)
        return;

    const ScoreField *field = &game->settings->score_fields[ui->active_field];
    int current = 0;
    game_get_field(game, player, ui->active_field, &current);
    int value = (int)LV_CLAMP(field->min_value, (int64_t)current + change, field->max_value);
    if (game_set_field(game, player, ui->active_field, value))
    {
        ui->score_dirty = true;
        refresh_score_value(ui);
    }
}

static void score_face_clicked(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    lv_indev_t *input = lv_event_get_indev(event);
    if (input == NULL)
        return;
    /* LVGL can send a short click after releasing a quick drag. */
    if (!ui->drag_scoring)
    {
        lv_point_t point;
        lv_indev_get_point(input, &point);
        change_score_field(ui, point.x < DISPLAY_SIZE / 2 ? -1 : 1);
        save_dirty_score(ui);
    }
}

static void plus_icon_held(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);

    printf("Plus HELD: %d\n", ui->plus_hold_delay);
    fflush(stdout);
    ui->holding_plus_icon = true;
    if (ui->plus_hold_delay == 0)
    {
        change_score_field(ui, 1);
        ui->plus_hold_delay = 5;
    }
    else
    {
        ui->plus_hold_delay -= 1;
    }
}

static void minus_icon_held(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);

    printf("MINUS HELD: %d\n", ui->minus_hold_delay);
    fflush(stdout);
    ui->holding_minus_icon = true;
    if (ui->minus_hold_delay == 0)
    {
        change_score_field(ui, -1);
        ui->minus_hold_delay = 5;
    }
    else
    {
        ui->minus_hold_delay -= 1;
    }
}

static void plus_icon_held_ended(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    ui->holding_plus_icon = false;
    ui->plus_hold_delay = 0;
    save_dirty_score(ui);
}

static void minus_icon_held_ended(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);

    ui->holding_minus_icon = false;
    ui->minus_hold_delay = 0;
    save_dirty_score(ui);
}

static void score_face_pressed(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    lv_indev_t *input = lv_event_get_indev(event);
    if (input == NULL)
        return;

    lv_point_t point;
    lv_indev_get_point(input, &point);
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_current_target_obj(event), &bounds);

    int32_t radius = DISPLAY_SIZE / 2;
    int32_t x = point.x - bounds.x1 - radius;
    int32_t y = point.y - bounds.y1 - radius;
    if (x * x + y * y > radius * radius)
    {
        lv_indev_wait_release(input);
        return;
    }

    ui->press_origin = point;
    ui->drag_scoring = false;
}

static void score_face_pressing(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    size_t player = ui->game->active_player;
    lv_indev_t *input = lv_event_get_indev(event);
    if (input == NULL || player >= ui->game->player_count || ui->holding_minus_icon || ui->holding_plus_icon)
        return;

    const ScoreField *field = &ui->game->settings->score_fields[ui->active_field];

    lv_point_t point;
    lv_indev_get_point(input, &point);
    int32_t vertical = ui->press_origin.y - point.y;
    int points = vertical / SCORE_DRAG_PIXELS_PER_POINT;
    if (!ui->drag_scoring)
    {
        int32_t sideways = point.x - ui->press_origin.x;
        if (points == 0 || LV_ABS(vertical) <= LV_ABS(sideways))
            return;

        home_hold_cancel(&ui->home_hold);
        ui->drag_start_score = LV_CLAMP(field->min_value, 0, field->max_value);
        game_get_field(ui->game, player, ui->active_field, &ui->drag_start_score);
        ui->drag_scoring = true;
        lv_label_set_text(ui->added_label, "+0");
        lv_obj_set_hidden(ui->added_label, false);
        lv_obj_set_hidden(ui->plus_icon, true);
        lv_obj_set_hidden(ui->minus_icon, true);
        lv_obj_set_hidden(ui->action_row, true);
        lv_obj_set_hidden(ui->hand_status, true);
        lv_obj_set_hidden(ui->field_tabs, true);
    }

    int score = (int)LV_CLAMP(field->min_value, (int64_t)ui->drag_start_score + points,
                              field->max_value);
    if (game_set_field(ui->game, player, ui->active_field, score))
    {
        ui->score_dirty = true;
        refresh_score_value(ui);
        int change = score - ui->drag_start_score;
        lv_label_set_text_fmt(ui->added_label, change < 0 ? "%d" : "+%d", change);
    }
}

static void score_face_swiped(lv_event_t *event)
{
    ScoreUi *ui = lv_event_get_user_data(event);
    if (ui->drag_scoring)
        return;

    lv_indev_t *input = lv_indev_active();
    home_hold_cancel(&ui->home_hold);

    switch (lv_indev_get_gesture_dir(input))
    {
    case LV_DIR_LEFT:
        printf("Swiped left\n");
        game_rotate_active_player_left(ui->game);
        break;
    case LV_DIR_RIGHT:
        printf("Swiped right\n");
        game_rotate_active_player_right(ui->game);
        break;
    default:
        lv_indev_wait_release(input);
        return;
    }

    fflush(stdout);
    score_ui_refresh(ui);
    lv_indev_wait_release(input);
}
