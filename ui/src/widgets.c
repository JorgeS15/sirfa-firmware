#include "widgets.h"

#include "actions.h"

#define RADIUS 8

static lv_style_t button_base;
static lv_style_t button_pressed;
static lv_style_t button_disabled;
static lv_style_t looks[LOOK_COUNT];

char *format_number(char *buffer, double value, int decimals)
{
    lv_snprintf(buffer, TEXT_SIZE, "%.*f", decimals, value);
    if (decimals > 0) {
        char *end = buffer + lv_strlen(buffer);
        while (end[-1] == '0') {
            *--end = '\0';
        }
        if (end[-1] == '.') {
            *--end = '\0';
        }
    }
    if (lv_strcmp(buffer, "-0") == 0) {
        lv_strcpy(buffer, "0");
    }
    return buffer;
}

char *format_time(char *buffer, double seconds)
{
    lv_snprintf(buffer, TEXT_SIZE, seconds < 9.95 ? "%.1f s" : "%.0f s", seconds);
    return buffer;
}

static void init_look(look_t look, lv_color_t background, lv_opa_t opacity, lv_color_t text)
{
    lv_style_t *style = &looks[look];
    lv_style_init(style);
    lv_style_set_bg_color(style, background);
    lv_style_set_bg_opa(style, opacity);
    lv_style_set_text_color(style, text);
}

void widgets_init(void)
{
    lv_style_init(&button_base);
    lv_style_set_radius(&button_base, RADIUS);
    lv_style_set_text_font(&button_base, &ui_font_20);

    lv_style_init(&button_pressed);
    lv_style_set_opa(&button_pressed, LV_OPA_70);
    lv_style_init(&button_disabled);
    lv_style_set_opa(&button_disabled, LV_OPA_40);

    init_look(LOOK_PRIMARY, COLOR_NAVY, LV_OPA_COVER, lv_color_white());
    init_look(LOOK_SECONDARY, COLOR_SOFT, LV_OPA_COVER, COLOR_NAVY);
    init_look(LOOK_BAD, COLOR_MAGENTA, LV_OPA_COVER, lv_color_white());
    init_look(LOOK_FIELD, lv_color_white(), LV_OPA_COVER, COLOR_INK);
    lv_style_set_border_color(&looks[LOOK_FIELD], COLOR_LINE);
    lv_style_set_border_width(&looks[LOOK_FIELD], 2);
    init_look(LOOK_BAR, lv_color_white(), LV_OPA_20, lv_color_white());
}

static lv_obj_t *add_object(lv_obj_t *parent, box_t box)
{
    lv_obj_t *object = lv_obj_create(parent);
    lv_obj_set_pos(object, box.x, box.y);
    lv_obj_set_size(object, box.w, box.h);
    lv_obj_set_scrollable(object, false);
    return object;
}

lv_obj_t *add_panel(lv_obj_t *parent, box_t box, lv_color_t color, int32_t radius)
{
    lv_obj_t *panel = add_object(parent, box);
    lv_obj_set_style_bg_color(panel, color, 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(panel, radius, 0);
    return panel;
}

lv_obj_t *add_text(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, const lv_font_t *font,
                   lv_color_t color, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    if (w > 0) {
        lv_obj_set_width(label, w);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    }
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_label_set_text(label, text);
    return label;
}

lv_obj_t *add_centered(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, const lv_font_t *font,
                       lv_color_t color, const char *text)
{
    lv_obj_t *label = add_text(parent, x, y, w, font, color, text);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    return label;
}

/* The command travels inside the pointer that LVGL keeps for the event. */
static void button_clicked(lv_event_t *event)
{
    const uintptr_t packed = (uintptr_t)lv_event_get_user_data(event);
    actions_push((command_t){.action = (uint8_t)(packed & 0xFFU),
                             .argument = (int16_t)(uint16_t)(packed >> 8)});
}

static lv_obj_t *add_clickable(lv_obj_t *parent, box_t box, look_t look, command_t command)
{
    lv_obj_t *button = add_object(parent, box);
    lv_obj_set_clickable(button, true);
    lv_obj_add_style(button, &button_base, 0);
    lv_obj_add_style(button, &looks[look], 0);
    lv_obj_add_style(button, &button_pressed, LV_STATE_PRESSED);
    lv_obj_add_style(button, &button_disabled, LV_STATE_DISABLED);
    const uintptr_t packed = command.action | ((uintptr_t)(uint16_t)command.argument << 8);
    lv_obj_add_event_cb(button, button_clicked, LV_EVENT_CLICKED, (void *)packed);
    return button;
}

lv_obj_t *add_button(lv_obj_t *parent, box_t box, look_t look, const char *text, command_t command)
{
    lv_obj_t *button = add_clickable(parent, box, look, command);
    if (text != NULL) {
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, text);
        lv_obj_center(label);
    }
    return button;
}

void add_field(lv_obj_t *parent, box_t box, look_t look, const char *name, const char *value,
               command_t command)
{
    lv_obj_t *button = add_clickable(parent, box, look, command);
    lv_obj_t *left = lv_label_create(button);
    lv_obj_set_style_text_font(left, &ui_font_16, 0);
    lv_obj_set_style_text_color(left, COLOR_MUTE, 0);
    lv_label_set_text(left, name);
    lv_obj_align(left, LV_ALIGN_LEFT_MID, 10, 0);
    lv_obj_t *right = lv_label_create(button);
    lv_label_set_text(right, value);
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -10, 0);
}

void set_enabled(lv_obj_t *button, bool enabled)
{
    if (enabled) {
        lv_obj_remove_state(button, LV_STATE_DISABLED);
    } else {
        lv_obj_add_state(button, LV_STATE_DISABLED);
    }
}

void set_text(lv_obj_t *label, const char *text)
{
    if (label != NULL && lv_strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}
