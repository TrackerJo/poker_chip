#include "nfc_ui.h"
#include "nfc_service.h"
#include <stdio.h>

static void show_presets(NFCUi *ui);

void nfc_ui_check_presets(NFCUi *ui)
{
    if (lv_screen_active() == ui->screens->nfc && !ui->preview_open &&
        ui->presets.state == PRESETS_READY && lv_tick_elaps(ui->last_check) >= 500)
    {
        ui->last_check = lv_tick_get();
        if (nfc_service_presets_changed()) {
            nfc_service_fetch_presets(&ui->presets);
            show_presets(ui);
        }
    }
    if (!nfc_service_check_presets(&ui->presets))
    {
        return;
    }

    if (lv_screen_active() == ui->screens->nfc &&
        !lv_obj_is_hidden(ui->loading_presets_view))
    {
        show_presets(ui);
    }
}

static void reset_nfc_ui(NFCUi *ui)
{

    lv_obj_set_hidden(ui->loading_presets_view, true);
    lv_obj_set_hidden(ui->presets_view, true);
    lv_obj_set_hidden(ui->load_message_view, true);
}

static void nfc_ui_loaded(lv_event_t *event)
{
    NFCUi *ui = lv_event_get_user_data(event);
    fprintf(stderr, "NFC screen loaded\n");
    reset_nfc_ui(ui);
    if (ui->presets.state != PRESETS_LOADING)
        nfc_service_fetch_presets(&ui->presets);
    show_presets(ui);
}

static void preview_action(lv_event_t *event)
{
    NFCUi *ui = lv_event_get_user_data(event);
    lv_obj_t *button = lv_event_get_current_target(event);
    lv_obj_t *box = lv_obj_get_user_data(button);
    if (ui && !nfc_service_presets_changed())
    {
        Preset *preset = lv_obj_get_user_data(box);
        lv_label_set_text(ui->presets_title, nfc_service_select_preset(preset)
            ? "Tag verified" : "Write failed. Retry");
    }
    lv_msgbox_close_async(box);
}

static void preview_closed(lv_event_t *event)
{
    NFCUi *ui = lv_event_get_user_data(event);
    ui->preview_open = false;
}

static void preset_selected(lv_event_t *event)
{
    NFCUi *ui = lv_event_get_user_data(event);
    Preset *preset = lv_obj_get_user_data(lv_event_get_current_target(event));
    lv_obj_t *box = lv_msgbox_create(NULL);
    ui->preview_open = true;
    lv_obj_add_event_cb(box, preview_closed, LV_EVENT_DELETE, ui);
    lv_obj_set_size(box, lv_pct(72), lv_pct(65));
    lv_msgbox_add_title(box, preset->name);
    lv_msgbox_add_text(box, preset->data);
    lv_obj_set_user_data(box, preset);
    lv_obj_t *cancel = lv_msgbox_add_footer_button(box, "Cancel");
    lv_obj_t *write = lv_msgbox_add_footer_button(box, "Write");
    lv_obj_set_user_data(cancel, box);
    lv_obj_set_user_data(write, box);
    lv_obj_add_event_cb(cancel, preview_action, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(write, preview_action, LV_EVENT_CLICKED, ui);
    lv_obj_center(box);
}

static void build_presets_list(NFCUi *ui)
{
    if (ui->presets_list != NULL)
    {
        lv_obj_delete(ui->presets_list);
    }

    lv_obj_t *list = lv_obj_create(ui->presets_view);
    ui->presets_list = list;
    lv_obj_remove_style_all(list);
    lv_obj_set_clickable(list, true);
    lv_obj_set_size(list, 326, 225);
    lv_obj_align(list, LV_ALIGN_CENTER, 0, -10);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(list, 8, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    home_hold_add_target(&ui->home_hold, list);

    for (size_t index = 0; index < ui->presets.count; index++)
    {
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_remove_style_all(row);
        lv_obj_set_clickable(row, true);
        lv_obj_set_scrollable(row, false);
        home_hold_add_target(&ui->home_hold, row);
        lv_obj_set_size(row, lv_pct(100), 62);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_bg_color(row, lv_color_hex(LIGHT_BLUE), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);

        Preset *preset = &ui->presets.items[index];

        lv_obj_set_user_data(row, preset);

        lv_obj_add_event_cb(
            row,
            preset_selected,
            LV_EVENT_SHORT_CLICKED,
            ui);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, ui->presets.items[index].name);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_24, 0);
        lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_width(name, lv_pct(90));
        lv_obj_set_style_text_color(name, lv_color_hex(DARK_BLUE_TEXT), 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, 0);
    }
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, 0, LV_ANIM_OFF);
}

static void show_load_message(NFCUi *ui, PresetLoadError error)
{
    const char *title;
    const char *detail;
    const char *action = "Retry";
    switch (error)
    {
    case PRESET_ERROR_NONE:
        title = "No presets";
        detail = "Add a link in Klippy,\nthen sync your puck.";
        action = "Refresh";
        break;
    case PRESET_ERROR_LOAD:
        title = "Failed to load presets";
        detail = nfc_service_connection_help(error);
        break;

    default:
        title = "Couldn't load";
        detail = "Try loading your\npresets again.";
        break;
    }

    reset_nfc_ui(ui);
    lv_label_set_text(ui->load_message_title, title);
    lv_label_set_text(ui->load_message_detail, detail);
    lv_label_set_text(lv_obj_get_child(ui->load_action, 0), action);
    lv_obj_set_hidden(ui->load_message_view, false);
}

static void load_action_pressed(lv_event_t *event)
{
    NFCUi *ui = lv_event_get_user_data(event);
    ui->presets.state = PRESETS_IDLE;
    nfc_service_fetch_presets(&ui->presets);
    show_presets(ui);
}

static void create_load_message_view(NFCUi *ui)
{
    lv_obj_t *view = create_view(ui->screens->nfc);
    ui->load_message_view = view;
    lv_obj_set_hidden(view, true);

    ui->load_message_title = create_label(view, "");
    lv_obj_set_style_text_font(ui->load_message_title, &lv_font_montserrat_40, 0);
    lv_obj_set_style_text_letter_space(ui->load_message_title, 0, 0);
    lv_obj_set_style_text_color(ui->load_message_title, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_align(ui->load_message_title, LV_ALIGN_CENTER, 0, -97);

    ui->load_message_detail = create_label(view, "");
    lv_obj_set_style_text_letter_space(ui->load_message_detail, 0, 0);
    lv_obj_set_style_text_line_space(ui->load_message_detail, 6, 0);
    lv_obj_set_style_text_color(ui->load_message_detail, lv_color_hex(DARK_BLUE_TEXT), 0);
    lv_obj_align(ui->load_message_detail, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *button = create_button_with_color(view, "Retry", load_action_pressed, ui, lv_color_hex(DARK_BLUE_TEXT));
    ui->load_action = button;
    lv_obj_set_size(button, 148, 70);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(LIGHT_BLUE), 0);
    lv_obj_align(button, LV_ALIGN_CENTER, 0, 105);
}

static void show_presets(NFCUi *ui)
{
    reset_nfc_ui(ui);

    switch (ui->presets.state)
    {
    case PRESETS_LOADING:
        lv_obj_set_hidden(ui->loading_presets_view, false);
        break;

    case PRESETS_READY:
        lv_label_set_text(ui->presets_title, "Presets");
        if (ui->presets.count == 0)
        {
            show_load_message(ui, PRESET_ERROR_NONE);
            break;
        }

        build_presets_list(ui);

        lv_obj_set_hidden(ui->presets_view, false);
        break;

    case PRESETS_ERROR:
        show_load_message(ui, ui->presets.error);
        break;

    case PRESETS_IDLE:
        lv_obj_set_hidden(ui->loading_presets_view, false);
        break;
    }
}

void create_loading_presets_view(NFCUi *ui)
{
    ui->loading_presets_view = create_view(ui->screens->nfc);
    lv_obj_set_hidden(ui->loading_presets_view, true);

    lv_obj_t *label = create_label(
        ui->loading_presets_view, "Loading presets...");
    lv_obj_center(label);
}

void create_presets_view(NFCUi *ui)
{
    ui->presets_view = create_view(ui->screens->nfc);
    lv_obj_set_hidden(ui->presets_view, true);

    ui->presets_title = create_label(
        ui->presets_view, "Presets");
    lv_obj_set_width(ui->presets_title, 311);
    lv_label_set_long_mode(ui->presets_title, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);

    lv_obj_align(ui->presets_title, LV_ALIGN_TOP_MID, 0, 62);
}

void nfc_ui_create(NFCUi *ui, const UiScreens *screens)
{
    ui->screens = screens;
    lv_obj_t *screen = screens->nfc;
    lv_obj_t *face = create_round_screen_background(screen);

    create_loading_presets_view(ui);
    create_presets_view(ui);
    create_load_message_view(ui);
    home_hold_attach(&ui->home_hold, face, screens);

    lv_obj_add_event_cb(screen, nfc_ui_loaded, LV_EVENT_SCREEN_LOADED, ui);
}
