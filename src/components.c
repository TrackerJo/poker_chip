#include "components.h"

LV_FONT_DECLARE(ui_playback_62);

enum
{
    HOME_RING_WIDTH = 19,
    HOME_FILL_TIME_MS = 1000
};

static void set_ring_width(void *ring, int32_t width)
{
    lv_obj_set_style_border_width(ring, width, 0);
}

static void home_hold_completed(lv_anim_t *animation)
{
    HomeHold *hold = lv_anim_get_user_data(animation);
    lv_indev_t *input = hold->input;
    hold->input = NULL;
    lv_indev_wait_release(input);

    /* Render the final frame without running the animation timer again. */
    lv_timer_t *refresh = lv_display_get_refr_timer(lv_obj_get_display(hold->ring));
    if (refresh != NULL)
        lv_display_refr_timer(refresh);

    hold->screens->open_screen(hold->screens->home, 0);
}

void home_hold_create(HomeHold *hold, lv_obj_t *screen, const UiScreens *screens)
{
    lv_obj_t *ring = lv_obj_create(screen);
    lv_obj_remove_style_all(ring);
    lv_obj_set_scrollable(ring, false);
    lv_obj_set_clickable(ring, false);
    lv_obj_set_size(ring, lv_pct(100), lv_pct(100));
    lv_obj_center(ring);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, 0);
    set_ring_width(ring, HOME_RING_WIDTH);
    lv_obj_set_style_border_color(ring, lv_color_hex(RING), 0);
    *hold = (HomeHold){.screens = screens, .ring = ring};
}

void home_hold_start(HomeHold *hold, lv_indev_t *input)
{
    if (input == NULL || hold->input != NULL)
        return;

    lv_obj_update_layout(hold->ring);
    int32_t radius = LV_MIN(lv_obj_get_width(hold->ring), lv_obj_get_height(hold->ring)) / 2;
    lv_anim_t fill;
    lv_anim_init(&fill);
    lv_anim_set_var(&fill, hold->ring);
    lv_anim_set_exec_cb(&fill, set_ring_width);
    lv_anim_set_values(&fill, HOME_RING_WIDTH, radius);
    lv_anim_set_duration(&fill, HOME_FILL_TIME_MS);
    lv_anim_set_path_cb(&fill, lv_anim_path_linear);
    lv_anim_set_user_data(&fill, hold);
    lv_anim_set_completed_cb(&fill, home_hold_completed);
    if (lv_anim_start(&fill) != NULL)
        hold->input = input;
}

void home_hold_cancel(HomeHold *hold)
{
    if (hold->input != NULL)
    {
        lv_anim_delete(hold->ring, set_ring_width);
        hold->input = NULL;
    }
    set_ring_width(hold->ring, HOME_RING_WIDTH);
}

static void home_hold_started(lv_event_t *event)
{
    home_hold_start(lv_event_get_user_data(event), lv_event_get_indev(event));
}

static void home_hold_cancelled(lv_event_t *event)
{
    home_hold_cancel(lv_event_get_user_data(event));
}

void home_hold_add_target(HomeHold *hold, lv_obj_t *target)
{
    lv_obj_add_event_cb(target, home_hold_started, LV_EVENT_LONG_PRESSED, hold);
    lv_obj_add_event_cb(target, home_hold_cancelled, LV_EVENT_RELEASED, hold);
    lv_obj_add_event_cb(target, home_hold_cancelled, LV_EVENT_PRESS_LOST, hold);
    lv_obj_add_event_cb(target, home_hold_cancelled, LV_EVENT_GESTURE, hold);
    lv_obj_add_event_cb(target, home_hold_cancelled, LV_EVENT_SCROLL_BEGIN, hold);
}

void home_hold_attach(HomeHold *hold, lv_obj_t *target, const UiScreens *screens)
{
    lv_obj_t *screen = lv_obj_get_screen(target);
    home_hold_create(hold, screen, screens);
    home_hold_add_target(hold, target);
    lv_obj_add_event_cb(screen, home_hold_cancelled, LV_EVENT_SCREEN_UNLOAD_START, hold);
}

lv_obj_t *create_round_screen_background(lv_obj_t *screen)
{
    lv_obj_remove_style_all(screen);
    lv_obj_set_scrollable(screen, false);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    return create_face(screen);
}

lv_obj_t *create_app_icon(lv_obj_t *parent, const lv_image_dsc_t *source,
                          lv_event_cb_t callback, void *data)
{
    lv_obj_t *tile = lv_button_create(parent);
    lv_obj_remove_style_all(tile);
    lv_obj_set_size(tile, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(tile, 16, 0);
    lv_obj_set_style_clip_corner(tile, true, 0);
    lv_obj_set_style_opa(tile, LV_OPA_70, LV_STATE_PRESSED);
    lv_obj_set_style_outline_width(tile, 4, LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(tile, lv_color_white(), LV_STATE_FOCUS_KEY);
    lv_obj_add_event_cb(tile, callback, LV_EVENT_SHORT_CLICKED, data);

    lv_obj_t *image = lv_image_create(tile);
    lv_image_set_src(image, source);
    return tile;
}

lv_obj_t *create_custom_icon_button(lv_obj_t *parent, const char *icon,
                                    lv_event_cb_t callback, void *data, lv_color_t color, BUTTON_SIZE size)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_add_event_cb(button, callback, LV_EVENT_SHORT_CLICKED, data);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, icon);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_center(label);

    if (size == MEDIUM)
    {
        lv_obj_set_size(button, ICON_BUTTON_MEDIUM_SIZE, ICON_BUTTON_MEDIUM_SIZE);
        lv_obj_set_style_text_font(label, &lv_font_montserrat_40, 0);
    }
    else if (size == LARGE)
    {
        lv_obj_set_size(button, 109, 109);

        lv_obj_set_style_text_font(label, &ui_playback_62, 0);
    }
    return button;
}

lv_obj_t *create_icon_button(lv_obj_t *parent, const char *icon,
                             lv_event_cb_t callback, void *data, BUTTON_SIZE size)
{
    return create_custom_icon_button(parent, icon, callback, data,
                                     lv_color_white(), size);
}

lv_obj_t *create_button_with_color(lv_obj_t *parent, const char *text,
                                   lv_event_cb_t callback, void *data, lv_color_t color)
{
    lv_obj_t *button = lv_button_create(parent);
    lv_obj_add_event_cb(button, callback, LV_EVENT_SHORT_CLICKED, data);

    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_center(label);
    return button;
}

lv_obj_t *create_button(lv_obj_t *parent, const char *text,
                        lv_event_cb_t callback, void *data)
{
    return create_button_with_color(parent, text, callback, data,
                                    lv_color_white());
}

lv_obj_t *create_label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    if (text != NULL)
    {
        lv_label_set_text(label, text);
    }
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_letter_space(label, 4, 0);
    return label;
}

lv_obj_t *create_face(lv_obj_t *screen)
{
    lv_obj_t *face = lv_obj_create(screen);
    lv_obj_remove_style_all(face);
    lv_obj_set_scrollable(face, false);
    lv_obj_set_clickable(face, true);
    lv_obj_set_adv_hittest(face, true);
    lv_obj_set_gesture_bubble(face, false);
    lv_obj_set_size(face, lv_pct(100), lv_pct(100));
    lv_obj_center(face);
    lv_obj_set_style_radius(face, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(face, lv_color_hex(BACKGROUND), 0);
    lv_obj_set_style_bg_opa(face, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(face, 19, 0);
    lv_obj_set_style_border_color(face, lv_color_hex(RING), 0);
    return face;
}

lv_obj_t *create_view(lv_obj_t *screen)
{
    lv_obj_t *view = lv_obj_create(screen);
    lv_obj_remove_style_all(view);
    lv_obj_set_size(view, lv_pct(100), lv_pct(100));
    lv_obj_set_clickable(view, false);
    lv_obj_set_scrollable(view, false);
    return view;
}
