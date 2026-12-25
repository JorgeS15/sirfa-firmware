#include "dialogs.h"

#include "actions.h"
#include "sirfa/profile.h"
#include "ui.h"

typedef enum { CLOSED, QUESTION, KEYPAD, KEYBOARD } kind_t;

#define NUMBER_SIZE 12U

static kind_t kind;

static struct {
    char title[64];
    char text[200];
    char no[24];
    char yes[24];
    bool bad;
    void (*accepted)(void);
} question;

static struct {
    char name[64];
    char hint[64];
    const char *unit;
    char number[NUMBER_SIZE];
    bool untouched; /* the first digit replaces the old number */
    bool refused;
    bool (*save)(double value);
    lv_obj_t *number_label;
    lv_obj_t *hint_label;
} keypad;

static struct {
    char text[PROFILE_NAME_SIZE];
    bool capitals;
    void (*save)(const char *text);
    lv_obj_t *label;
    lv_obj_t *keys;
} keyboard;

/* ---- Open and close ---- */

void dialog_ask(const char *title, const char *text, const char *no, const char *yes, bool bad,
                void (*accepted)(void))
{
    kind = QUESTION;
    lv_strlcpy(question.title, title, sizeof question.title);
    lv_strlcpy(question.text, text, sizeof question.text);
    lv_strlcpy(question.no, no != NULL ? no : "", sizeof question.no);
    lv_strlcpy(question.yes, yes, sizeof question.yes);
    question.bad = bad;
    question.accepted = accepted;
}

void dialog_keypad(const char *name, const char *unit, double value, const char *hint,
                   bool (*save)(double value))
{
    char text[TEXT_SIZE];
    kind = KEYPAD;
    lv_strlcpy(keypad.name, name, sizeof keypad.name);
    lv_strlcpy(keypad.hint, hint, sizeof keypad.hint);
    keypad.unit = unit;
    lv_strlcpy(keypad.number, format_number(text, value, 3), sizeof keypad.number);
    keypad.untouched = true;
    keypad.refused = false;
    keypad.save = save;
}

void dialog_keyboard(const char *text, void (*save)(const char *text))
{
    kind = KEYBOARD;
    lv_strlcpy(keyboard.text, text, sizeof keyboard.text);
    keyboard.capitals = false;
    keyboard.save = save;
}

bool dialog_is_open(void)
{
    return kind != CLOSED;
}

void dialog_close(void)
{
    kind = CLOSED;
}

void dialog_accept(void)
{
    if (kind == QUESTION) {
        kind = CLOSED; /* first, because the answer can open another window */
        question.accepted();
    }
}

/* ---- Keys ---- */

static void key_pressed(lv_event_t *event)
{
    const uint32_t button = lv_buttonmatrix_get_selected_button(lv_event_get_target_obj(event));
    if (button != LV_BUTTONMATRIX_BUTTON_NONE) {
        actions_push(COMMAND(KEY, button));
    }
}

static lv_obj_t *add_keys(lv_obj_t *parent, box_t box, const char *const map[], int32_t gap)
{
    lv_obj_t *keys = lv_buttonmatrix_create(parent);
    lv_obj_set_pos(keys, box.x, box.y);
    lv_obj_set_size(keys, box.w, box.h);
    lv_obj_set_style_pad_gap(keys, gap, 0);
    lv_obj_set_style_text_font(keys, &ui_font_20, LV_PART_ITEMS);
    lv_obj_set_style_radius(keys, 8, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(keys, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(keys, COLOR_SOFT, LV_PART_ITEMS);
    lv_obj_set_style_text_color(keys, COLOR_NAVY, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(keys, COLOR_NAVY, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(keys, lv_color_white(), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(keys, COLOR_LINE, LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_buttonmatrix_set_map(keys, map);
    /* A key counts when the finger leaves it. */
    lv_buttonmatrix_set_button_ctrl_all(keys, LV_BUTTONMATRIX_CTRL_CLICK_TRIG |
                                                  LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    lv_obj_add_event_cb(keys, key_pressed, LV_EVENT_VALUE_CHANGED, NULL);
    return keys;
}

/* ---- Keypad ---- */

enum { PAD_ERASE = 3, PAD_CLEAR = 7, PAD_CANCEL = 11, PAD_OK = 15 };

static double parse_number(const char *text, bool *ok)
{
    const bool negative = *text == '-';
    double value = 0.0, place = 1.0;
    bool point = false, digits = false;
    *ok = true;
    for (text += negative ? 1 : 0; *text != '\0'; text++) {
        if (*text == '.' && !point) {
            point = true;
        } else if (*text >= '0' && *text <= '9') {
            digits = true;
            value = value * 10.0 + (*text - '0');
            place *= point ? 10.0 : 1.0;
        } else {
            *ok = false;
        }
    }
    *ok = *ok && digits;
    return (negative ? -value : value) / place;
}

static void update_keypad(void)
{
    char text[TEXT_SIZE + 64];
    lv_snprintf(text, sizeof text, "%s %s", keypad.number, keypad.unit);
    set_text(keypad.number_label, text);
    if (keypad.refused) {
        lv_snprintf(text, sizeof text, tr(T_NOT_POSSIBLE), keypad.hint);
    } else {
        lv_strlcpy(text, keypad.hint, sizeof text);
    }
    set_text(keypad.hint_label, text);
    lv_obj_set_style_text_color(keypad.hint_label, keypad.refused ? COLOR_MAGENTA : COLOR_MUTE, 0);
}

static void keypad_key(int button)
{
    static const char characters[] = "789\b456\b123\b-0.";
    size_t length = lv_strlen(keypad.number);
    keypad.refused = false;
    switch (button) {
    case PAD_CANCEL:
        kind = CLOSED;
        return;
    case PAD_OK: {
        bool ok;
        const double value = parse_number(keypad.number, &ok);
        if (ok && keypad.save(value)) {
            kind = CLOSED;
            return;
        }
        keypad.refused = true;
        break;
    }
    case PAD_CLEAR:
        keypad.number[0] = '\0';
        break;
    case PAD_ERASE:
        if (length > 0U) {
            keypad.number[length - 1U] = '\0';
        }
        break;
    default:
        if (keypad.untouched) {
            length = 0;
        }
        if (length + 1U < NUMBER_SIZE) {
            keypad.number[length] = characters[button];
            keypad.number[length + 1U] = '\0';
        }
        break;
    }
    keypad.untouched = false;
    update_keypad();
}

static void draw_keypad(lv_obj_t *back)
{
    static const char *map[] = {"7", "8", "9", NULL, "\n", "4", "5", "6", NULL, "\n",
                                "1", "2", "3", NULL, "\n", "-", "0", ".", "OK", ""};
    map[3] = tr(T_ERASE);
    map[8] = tr(T_CLEAR);
    map[13] = tr(T_CANCEL);
    lv_obj_t *box = add_panel(back, (box_t){170, 20, 460, 440}, lv_color_white(), 12);
    (void)add_text(box, 20, 16, 0, &ui_font_16, COLOR_MUTE, keypad.name);
    keypad.number_label = add_text(box, 20, 40, 0, &ui_font_26, COLOR_INK, "");
    (void)add_panel(box, (box_t){20, 78, 420, 3}, COLOR_NAVY, 0);
    keypad.hint_label = add_text(box, 20, 88, 0, &ui_font_16, COLOR_MUTE, "");
    lv_obj_t *keys = add_keys(box, (box_t){20, 120, 420, 300}, map, 8);
    lv_buttonmatrix_set_button_ctrl(keys, PAD_OK, LV_BUTTONMATRIX_CTRL_CHECKED);
    update_keypad();
}

/* ---- Keyboard ---- */

static const char letters[] = "1234567890qwertyuiopasdfghjkl-zxcvbnm_.";
#define LETTERS ((int)sizeof letters - 1)
#define ROW_LENGTH 10
enum { KEY_SHIFT = LETTERS, KEY_SPACE, KEY_ERASE, KEY_CANCEL, KEY_OK };

static char letter(int button)
{
    const char c = letters[button];
    return (keyboard.capitals && c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static void update_keyboard(void)
{
    static char keys[LETTERS][2];
    static const char *map[LETTERS + 10];
    int at = 0;
    for (int i = 0; i < LETTERS; i++) {
        if (i > 0 && i % ROW_LENGTH == 0) {
            map[at++] = "\n";
        }
        keys[i][0] = letter(i);
        map[at++] = keys[i];
    }
    map[at++] = "\n";
    map[at++] = "Shift";
    map[at++] = tr(T_SPACE);
    map[at++] = tr(T_ERASE);
    map[at++] = tr(T_CANCEL);
    map[at++] = tr(T_OK);
    map[at] = "";
    if (keyboard.keys != NULL) {
        lv_buttonmatrix_set_map(keyboard.keys, map);
        lv_buttonmatrix_set_button_width(keyboard.keys, KEY_SPACE, 3);
        lv_buttonmatrix_set_button_ctrl(keyboard.keys, KEY_OK, LV_BUTTONMATRIX_CTRL_CHECKED);
        if (keyboard.capitals) {
            lv_buttonmatrix_set_button_ctrl(keyboard.keys, KEY_SHIFT, LV_BUTTONMATRIX_CTRL_CHECKED);
        } else {
            lv_buttonmatrix_clear_button_ctrl(keyboard.keys, KEY_SHIFT,
                                              LV_BUTTONMATRIX_CTRL_CHECKED);
        }
    }
    set_text(keyboard.label, keyboard.text);
}

static void keyboard_key(int button)
{
    const size_t length = lv_strlen(keyboard.text);
    if (button == KEY_CANCEL) {
        kind = CLOSED;
        return;
    }
    if (button == KEY_OK) {
        if (keyboard.text[0] != '\0' && keyboard.text[0] != ' ') {
            kind = CLOSED;
            keyboard.save(keyboard.text);
        }
        return;
    }
    if (button == KEY_SHIFT) {
        keyboard.capitals = !keyboard.capitals;
    } else if (button == KEY_ERASE) {
        if (length > 0U) {
            keyboard.text[length - 1U] = '\0';
        }
    } else if (length + 1U < sizeof keyboard.text) {
        keyboard.text[length] = (button == KEY_SPACE) ? ' ' : letter(button);
        keyboard.text[length + 1U] = '\0';
        keyboard.capitals = false;
    }
    update_keyboard();
}

static void draw_keyboard(lv_obj_t *back)
{
    static const char *const first_map[] = {"", ""};
    lv_obj_t *box = add_panel(back, (box_t){12, 20, 776, 440}, lv_color_white(), 12);
    (void)add_text(box, 20, 14, 0, &ui_font_16, COLOR_MUTE, tr(T_NAME_HELP));
    keyboard.label = add_text(box, 20, 38, 0, &ui_font_26, COLOR_INK, "");
    (void)add_panel(box, (box_t){20, 76, 736, 3}, COLOR_NAVY, 0);
    keyboard.keys = NULL;
    update_keyboard(); /* fills the map */
    keyboard.keys = add_keys(box, (box_t){20, 94, 736, 328}, first_map, 6);
    update_keyboard();
    lv_buttonmatrix_set_button_ctrl_all(keyboard.keys, LV_BUTTONMATRIX_CTRL_CLICK_TRIG |
                                                           LV_BUTTONMATRIX_CTRL_NO_REPEAT);
}

/* ---- Question ---- */

static void draw_question(lv_obj_t *back)
{
    lv_obj_t *box = add_panel(back, (box_t){160, 110, 480, 260}, lv_color_white(), 12);
    (void)add_text(box, 24, 22, 432, &ui_font_26, COLOR_INK, question.title);
    (void)add_text(box, 24, 96, 432, &ui_font_16, COLOR_INK, question.text);
    const look_t look = question.bad ? LOOK_BAD : LOOK_PRIMARY;
    if (question.no[0] != '\0') {
        (void)add_button(box, (box_t){24, 174, 208, 62}, LOOK_SECONDARY, question.no,
                         COMMAND(DIALOG_NO, 0));
        (void)add_button(box, (box_t){248, 174, 208, 62}, look, question.yes,
                         COMMAND(DIALOG_YES, 0));
    } else {
        (void)add_button(box, (box_t){24, 174, 432, 62}, look, question.yes,
                         COMMAND(DIALOG_YES, 0));
    }
}

/* ---- */

void dialog_key(int button)
{
    if (kind == KEYPAD) {
        keypad_key(button);
    } else if (kind == KEYBOARD) {
        keyboard_key(button);
    }
}

void dialog_draw(void)
{
    if (kind == CLOSED) {
        return;
    }
    /* Covers the page and takes the touches meant for it. */
    lv_obj_t *back = add_panel(lv_screen_active(), (box_t){0, 0, UI_WIDTH, UI_HEIGHT},
                               lv_color_hex(0x081737), 0);
    lv_obj_set_style_bg_opa(back, LV_OPA_70, 0);
    lv_obj_set_clickable(back, true);
    if (kind == QUESTION) {
        draw_question(back);
    } else if (kind == KEYPAD) {
        draw_keypad(back);
    } else {
        draw_keyboard(back);
    }
}
