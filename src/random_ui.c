#include "random_ui.h"
#include <math.h>
#include <stdlib.h>

enum
{
    WIDTH = 280,
    HEIGHT = 200,
    MAX_SECTIONS = 12,
    FINISHED = 1000
};

static const float pi = 3.14159265f;

typedef struct
{
    float x, y, z;
} Axis;

static bool has_pip(int face, float u, float v)
{
    if ((face & 1) && u * u + v * v < 0.0225f)
        return true;
    if (face == 1 || (face <= 3 && u * v > 0))
        return false;

    float x = fabsf(u) - 0.54f;
    float y = fabsf(v) - 0.54f;
    return x * x + y * y < 0.0225f || (face == 6 && x * x + v * v < 0.0225f);
}

/* Project each visible face onto the canvas. Invert its two screen axes
 * to keep the dots and bevels attached as the cube turns. */
static void draw_face(uint16_t *pixels, int cx, int cy, int size, Axis normal,
                      Axis u, Axis v, int face)
{
    float det = u.x * v.y - u.y * v.x;
    if (fabsf(det) < 0.001f)
        return;

    float light = 0.60f * normal.z - 0.52f * normal.x - 0.42f * normal.y;
    lv_color_t shade = lv_color_mix(lv_color_white(), lv_color_hex(0x829BC4),
                                    (uint8_t)(128 + light * 135));
    uint16_t fill = lv_color_to_u16(shade);
    uint16_t bevel = lv_color_to_u16(lv_color_darken(shade, 22));
    uint16_t dot = lv_color_to_u16(lv_color_hex(face == 1 ? 0xE64B4E : DARK_BLUE_TEXT));
    int radius = ceilf(size * 1.74f);
    for (int y = LV_MAX(0, cy - radius); y <= LV_MIN(HEIGHT - 1, cy + radius); y++)
    {
        for (int x = LV_MAX(0, cx - radius); x <= LV_MIN(WIDTH - 1, cx + radius); x++)
        {
            float dx = (float)(x - cx) / size - normal.x;
            float dy = (float)(y - cy) / size - normal.y;
            float a = (dx * v.y - dy * v.x) / det;
            float b = (dy * u.x - dx * u.y) / det;
            float edge = fmaxf(fabsf(a), fabsf(b));
            if (edge > 1.001f || fabsf(a) + fabsf(b) > 1.91f)
                continue;
            pixels[y * WIDTH + x] = edge > 0.95f ? bevel : has_pip(face, a, b) ? dot : fill;
        }
    }
}

/* Apply the same viewing angle after rotating the rolled face forward. */
static Axis view_axis(Axis axis)
{
    const float yaw = -0.32f, pitch = -0.29f;
    float y = axis.y * cosf(pitch) - axis.z * sinf(pitch);
    float z = axis.y * sinf(pitch) + axis.z * cosf(pitch);
    return (Axis){axis.x * cosf(yaw) + z * sinf(yaw), y, z * cosf(yaw) - axis.x * sinf(yaw)};
}

static void draw_dice(RandomUi *ui, uint16_t *pixels, float remaining)
{
    /* Quarter turns from the home orientation, with opposite sides summing to seven. */
    static const int yaw[] = {0, 0, -1, 0, 0, 1, 2};
    static const int pitch[] = {0, 0, 0, 1, -1, 0, 0};
    int count = ui->dice_count;
    int columns = (count + 1) / 2;
    if (count <= 3)
        columns = count;
    int size = count == 1 ? 55 : count == 2 ? 39 : count == 3 ? 26 : count == 4 ? 27 : 25;
    for (int i = 0; i < count; i++)
    {
        int row = i / columns;
        int width = row ? count - columns : columns;
        int cx = WIDTH / 2 + (2 * (i % columns) + 1 - width) * WIDTH / (2 * columns);
        int cy = HEIGHT / 2 + (count > 3 ? (row ? 49 : -49) : 0);
        int from = ui->previous_dice[i], to = ui->dice[i];
        float a = (yaw[to] + remaining * (yaw[from] - yaw[to] + 8)) * pi / 2;
        float b = (pitch[to] + remaining * (pitch[from] - pitch[to] + (i % 2 ? -8 : 4))) * pi / 2;
        Axis axes[] = {
            {cosf(a), 0, -sinf(a)},
            {sinf(a) * sinf(b), cosf(b), cosf(a) * sinf(b)},
            {sinf(a) * cosf(b), -sinf(b), cosf(a) * cosf(b)}
        };
        for (int j = 0; j < 3; j++)
            axes[j] = view_axis(axes[j]);

        static const int faces[] = {2, 3, 1};
        for (int j = 0; j < 3; j++)
        {
            Axis n = axes[j];
            int face = faces[j];
            if (n.z < 0)
            {
                n = (Axis){-n.x, -n.y, -n.z};
                face = 7 - face;
            }
            draw_face(pixels, cx, cy, size, n, axes[(j + 1) % 3], axes[(j + 2) % 3], face);
        }
    }
}

static void draw_coin(RandomUi *ui, uint16_t *pixels, float remaining)
{
    float angle = 0.43f + pi * (ui->coin - remaining * ui->turns);
    float scale = cosf(angle);
    float depth = 10 * fabsf(sinf(angle));
    int cy = 106 - 25 * sinf(pi * remaining);
    for (int x = -78; x <= 78; x++)
    {
        float half = sqrtf(78 * 78 - x * x) * fabsf(scale);
        for (int y = -half - depth; y <= half + depth; y++)
        {
            float v = (y + depth) / fmaxf(fabsf(scale), 0.001f);
            float r = sqrtf(x * x + v * v);
            lv_color_t color;
            if (r > 78)
                color = lv_color_hex(x % 4 ? 0xBA6918 : 0x88431B);
            else if (r > 73 || (r < 66 && r > 63))
                color = lv_color_hex(x + v < 0 ? 0xFFF3B1 : 0xD48724);
            else
            {
                bool heads = abs(x) <= 28 && fabsf(v) <= 32 && (abs(x) >= 16 || fabsf(v) < 6);
                bool tails = abs(x) <= 29 && fabsf(v) <= 32 && (abs(x) <= 6 || v < -20);
                if (scale > 0 ? heads : tails)
                    color = lv_color_hex(0x924919);
                else
                    color = lv_color_mix(lv_color_hex(0xFFEC9C), lv_color_hex(0xE99521),
                                        (uint8_t)(127 - x - v));
            }
            pixels[(cy + y) * WIDTH + WIDTH / 2 + x] = lv_color_to_u16(color);
        }
    }
}

static void draw_spinner(RandomUi *ui, float remaining)
{
    static const uint32_t colors[] = {0x244879, 0x127D83, 0xB64C51, 0x6755A0, 0xAD5B20};
    lv_layer_t layer;
    lv_canvas_init_layer(ui->canvas, &layer);
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.center = (lv_point_t){WIDTH / 2, HEIGHT / 2};
    arc.radius = 98;
    arc.width = 98;
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.font = &lv_font_montserrat_24;
    label.color = lv_color_white();
    label.align = LV_TEXT_ALIGN_CENTER;
    label.text_local = true;
    float step = 2 * pi / ui->sections;
    for (int i = 0; i < ui->sections; i++)
    {
        arc.color = lv_color_hex(colors[i == ui->sections - 1 ? 4 : i % 4]);
        arc.start_angle = i * 360 / ui->sections;
        arc.end_angle = (i + 1) * 360 / ui->sections;
        lv_draw_arc(&layer, &arc);
        float angle = step * (i + 0.5f);
        int x = WIDTH / 2 + lroundf(74 * cosf(angle));
        int y = HEIGHT / 2 + lroundf(74 * sinf(angle));
        lv_area_t bounds = {x - 19, y - 14, x + 19, y + 15};
        char number[4];
        lv_snprintf(number, sizeof number, "%d", i + 1);
        label.text = number;
        lv_draw_label(&layer, &label, &bounds);
    }

    float angle = step * (ui->sector + 0.5f - remaining * ui->turns);
    float x = cosf(angle), y = sinf(angle);
    lv_draw_triangle_dsc_t needle;
    lv_draw_triangle_dsc_init(&needle);
    needle.color = lv_color_hex(0xFFDA72);
    needle.p[0] = (lv_point_precise_t){WIDTH / 2 + 54 * x, HEIGHT / 2 + 54 * y};
    needle.p[1] = (lv_point_precise_t){WIDTH / 2 - 11 * y, HEIGHT / 2 + 11 * x};
    needle.p[2] = (lv_point_precise_t){WIDTH / 2 + 11 * y, HEIGHT / 2 - 11 * x};
    lv_draw_triangle(&layer, &needle);
    arc.start_angle = 0;
    arc.end_angle = 360;
    arc.radius = arc.width = 12;
    arc.color = needle.color;
    lv_draw_arc(&layer, &arc);
    lv_canvas_finish_layer(ui->canvas, &layer);
}

static void render(void *data, int32_t progress)
{
    RandomUi *ui = data;
    float remaining = 1 - (float)progress / FINISHED;
    uint16_t *pixels = (uint16_t *)lv_canvas_get_draw_buf(ui->canvas)->data;
    lv_canvas_fill_bg(ui->canvas, lv_color_hex(BACKGROUND), LV_OPA_COVER);
    if (ui->mode == RANDOM_DICE)
        draw_dice(ui, pixels, remaining);
    else if (ui->mode == RANDOM_COIN)
        draw_coin(ui, pixels, remaining);
    else
        draw_spinner(ui, remaining);
    lv_obj_invalidate(ui->canvas);
}

static void refresh(RandomUi *ui)
{
    static const char *titles[] = {"Dice", "Coin", "Spinner"};
    static const char *actions[] = {"Roll", "Flip", "Spin"};    
    lv_label_set_text(ui->title, titles[ui->mode]);
    lv_label_set_text(lv_obj_get_child(ui->action, 0), actions[ui->mode]);
    bool dice = ui->mode == RANDOM_DICE;
    bool coin = ui->mode == RANDOM_COIN;
    lv_obj_set_hidden(ui->minus, coin);
    lv_obj_set_hidden(ui->plus, coin);
    lv_obj_set_style_opa(ui->minus, (dice ? ui->dice_count == 1 : ui->sections == 2) ? LV_OPA_30 : LV_OPA_COVER, 0);
    lv_obj_set_style_opa(ui->plus, (dice ? ui->dice_count == MAX_DICE : ui->sections == MAX_SECTIONS) ? LV_OPA_30 : LV_OPA_COVER, 0);
    if (dice)
    {
        int total = 0;
        for (int i = 0; i < ui->dice_count; i++)
            total += ui->dice[i];
        lv_label_set_text_fmt(ui->result, "Total: %d", total);
    }
    else if (coin)
        lv_label_set_text(ui->result, ui->coin ? "Tails" : "Heads");
    else
        lv_label_set_text_fmt(ui->result, "%d", ui->sector + 1);
    render(ui, FINISHED);
}

static void finish(lv_anim_t *animation)
{
    RandomUi *ui = lv_anim_get_user_data(animation);
    ui->running = false;
    refresh(ui);
}

static void simulate(lv_event_t *event)
{
    RandomUi *ui = lv_event_get_user_data(event);
    if (ui->running)
        return;

    if (ui->mode == RANDOM_DICE)
    {
        for (int i = 0; i < ui->dice_count; i++)
        {
            ui->previous_dice[i] = ui->dice[i];
            ui->dice[i] = lv_rand(1, 6);
        }
    }
    else if (ui->mode == RANDOM_COIN)
    {
        int next = lv_rand(0, 1);
        ui->turns = 6 + next - ui->coin;
        ui->coin = next;
    }
    else
    {
        int next = lv_rand(0, ui->sections - 1);
        ui->turns = 4 * ui->sections + next - ui->sector;
        ui->sector = next;
    }

    ui->running = true;
    lv_label_set_text(ui->result, "");
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, ui);
    lv_anim_set_user_data(&animation, ui);
    lv_anim_set_exec_cb(&animation, render);
    lv_anim_set_values(&animation, 0, FINISHED);
    lv_anim_set_duration(&animation, ui->mode == RANDOM_SPINNER ? 1800 : 950);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
    lv_anim_set_completed_cb(&animation, finish);
    if (!lv_anim_start(&animation))
        finish(&animation);
}

static void adjust(lv_event_t *event)
{
    RandomUi *ui = lv_event_get_user_data(event);
    if (ui->running)
        return;

    lv_obj_t *button = lv_event_get_target_obj(event);
    if (button == ui->previous || button == ui->next)
        ui->mode = (ui->mode + RANDOM_MODE_COUNT + (button == ui->next ? 1 : -1)) % RANDOM_MODE_COUNT;
    else
    {
        int change = button == ui->plus ? 1 : -1;
        if (ui->mode == RANDOM_DICE)
            ui->dice_count = LV_CLAMP(1, ui->dice_count + change, MAX_DICE);
        else
        {
            ui->sections = LV_CLAMP(2, ui->sections + change, MAX_SECTIONS);
            ui->sector = LV_MIN(ui->sector, ui->sections - 1);
        }
    }
    refresh(ui);
}

static void unload(lv_event_t *event)
{
    RandomUi *ui = lv_event_get_user_data(event);
    if (ui->running)
    {
        lv_anim_delete(ui, render);
        ui->running = false;
        refresh(ui);
    }
}

void random_ui_create(RandomUi *ui, const UiScreens *screens)
{
    static uint16_t pixels[WIDTH * HEIGHT];
    lv_obj_t *screen = screens->random;
    lv_obj_t *face = create_round_screen_background(screen);
    ui->dice_count = 1;
    ui->sections = 8;
    for (int i = 0; i < MAX_DICE; i++)
        ui->dice[i] = i + 1;

    ui->title = create_label(screen, NULL);
    lv_obj_set_style_text_font(ui->title, &lv_font_montserrat_32, 0);
    lv_obj_set_style_text_letter_space(ui->title, 0, 0);
    lv_obj_align(ui->title, LV_ALIGN_CENTER, 0, -157);
    ui->previous = create_icon_button(screen, LV_SYMBOL_LEFT, adjust, ui, MEDIUM);
    ui->next = create_icon_button(screen, LV_SYMBOL_RIGHT, adjust, ui, MEDIUM);
    lv_obj_align(ui->previous, LV_ALIGN_CENTER, -103, -150);
    lv_obj_align(ui->next, LV_ALIGN_CENTER, 103, -150);

    ui->canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(ui->canvas, pixels, WIDTH, HEIGHT, LV_COLOR_FORMAT_RGB565);
    lv_obj_align(ui->canvas, LV_ALIGN_CENTER, 0, -21);
    lv_obj_set_clickable(ui->canvas, true);
    lv_obj_add_event_cb(ui->canvas, simulate, LV_EVENT_SHORT_CLICKED, ui);
    ui->minus = create_icon_button(screen, LV_SYMBOL_MINUS, adjust, ui, MEDIUM);
    ui->plus = create_icon_button(screen, LV_SYMBOL_PLUS, adjust, ui, MEDIUM);
    lv_obj_align(ui->minus, LV_ALIGN_CENTER, -176, -21);
    lv_obj_align(ui->plus, LV_ALIGN_CENTER, 176, -21);

    ui->result = create_label(screen, NULL);
    lv_obj_set_style_text_letter_space(ui->result, 0, 0);
    lv_obj_align(ui->result, LV_ALIGN_CENTER, 0, 101);
    ui->action = create_button(screen, "", simulate, ui);
    lv_obj_set_size(ui->action, 160, 60);
    lv_obj_set_style_bg_color(ui->action, lv_color_hex(DARK_BLUE), 0);
    lv_obj_set_style_radius(ui->action, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(ui->action, LV_ALIGN_CENTER, 0, 156);

    home_hold_attach(&ui->home_hold, face, screens);
    home_hold_add_target(&ui->home_hold, ui->canvas);
    home_hold_add_target(&ui->home_hold, ui->action);
    lv_obj_add_event_cb(screen, unload, LV_EVENT_SCREEN_UNLOAD_START, ui);
    refresh(ui);
}
