/* Colours, fonts and the few kinds of object that the pages are made of. */
#ifndef UI_WIDGETS_H
#define UI_WIDGETS_H

#include "lvgl.h"

#include "strings.h"

LV_FONT_DECLARE(ui_font_16)
LV_FONT_DECLARE(ui_font_20)
LV_FONT_DECLARE(ui_font_26)
LV_FONT_DECLARE(ui_font_42)
LV_FONT_DECLARE(ui_font_icons)

#define COLOR_NAVY lv_color_hex(0x0B1F4B)
#define COLOR_MAGENTA lv_color_hex(0xC70D50)
#define COLOR_GREEN lv_color_hex(0x0A6E48)
#define COLOR_INK lv_color_hex(0x10203F)
#define COLOR_MUTE lv_color_hex(0x53617F)
#define COLOR_SOFT lv_color_hex(0xE9EEF8)
#define COLOR_LINE lv_color_hex(0xC3CDE2)
#define COLOR_GRID lv_color_hex(0xD5DCEC)
#define COLOR_AMBER lv_color_hex(0xFFD34D)

/* Characters of ui_font_icons, in UTF-8 (U+E000 and on). */
#define ICON_REGISTER "\xEE\x80\x80"
#define ICON_VERIFY "\xEE\x80\x81"
#define ICON_MANUAL "\xEE\x80\x82"
#define ICON_SETTINGS "\xEE\x80\x83"

#define TEXT_SIZE 48 /* enough for any number with its unit */

/* Shows a number with up to `decimals` places, without zeros at the end. Returns
 * `buffer`, which has TEXT_SIZE bytes. */
char *format_number(char *buffer, double value, int decimals);
/* "4.0 s" or "25 s". */
char *format_time(char *buffer, double seconds);

typedef struct {
    int32_t x, y, w, h;
} box_t;

typedef enum { LOOK_PRIMARY, LOOK_SECONDARY, LOOK_BAD, LOOK_FIELD, LOOK_BAR, LOOK_COUNT } look_t;

/* What a button does: an action of actions.h and its argument. */
typedef struct {
    uint8_t action;
    int16_t argument;
} command_t;

void widgets_init(void);

/* A coloured area without any behaviour. */
lv_obj_t *add_panel(lv_obj_t *parent, box_t box, lv_color_t color, int32_t radius);

/* One line, or several if `w` is not 0. The text is copied. */
lv_obj_t *add_text(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, const lv_font_t *font,
                   lv_color_t color, const char *text);
/* Centred in its width. */
lv_obj_t *add_centered(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, const lv_font_t *font,
                       lv_color_t color, const char *text);

lv_obj_t *add_button(lv_obj_t *parent, box_t box, look_t look, const char *text, command_t command);
/* Name on the left and value on the right. `look` is LOOK_FIELD or LOOK_SECONDARY. */
void add_field(lv_obj_t *parent, box_t box, look_t look, const char *name, const char *value,
               command_t command);

void set_enabled(lv_obj_t *button, bool enabled);

/* Changes a label only if the text is another one, which saves drawing it again. */
void set_text(lv_obj_t *label, const char *text);

#endif
