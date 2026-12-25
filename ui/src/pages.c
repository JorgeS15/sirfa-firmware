/* The pages that the user walks through before a measurement. */
#include "pages.h"

#include "setting_fields.h"
#include "sirfa/adf4371.h"
#include "ui.h"

#define MARGIN 18
#define TOP 78 /* below the header */
#define COLUMN_X 492
#define COLUMN_W 290

static lv_obj_t *screen(void)
{
    return lv_screen_active();
}

/* ---- Header ---- */

static void draw_pill(int32_t right)
{
    static const text_t names[] = {T_RF_OFF, T_RF_POWERING, T_RF_READY, T_RF_EMITTING, T_RF_FAULT};
    const rf_state_t state = ui.reader->chain.state;
    const lv_color_t background = (state == RF_READY)      ? lv_color_white()
                                  : (state == RF_EMITTING) ? COLOR_MAGENTA
                                  : (state == RF_FAULT)    ? COLOR_AMBER
                                                           : lv_color_hex(0x2C3D64);
    const lv_color_t text = (state == RF_READY)   ? COLOR_NAVY
                            : (state == RF_FAULT) ? COLOR_INK
                                                  : lv_color_white();
    lv_obj_t *pill = add_panel(screen(), (box_t){right - 130, 13, 130, 34}, background, 17);
    lv_obj_center(add_text(pill, 0, 0, 0, &ui_font_16, text, tr(names[state])));
}

void draw_header(const char *title, bool back)
{
    const bool measuring = ui.reader->task != TASK_NONE;
    (void)add_panel(screen(), (box_t){0, 0, UI_WIDTH, 60}, COLOR_NAVY, 0);
    if (back) {
        (void)add_button(screen(), (box_t){14, 6, 92, 48}, LOOK_BAR, tr(T_BACK),
                         COMMAND(GO, PAGE_HOME));
    }
    (void)add_text(screen(), back ? 122 : MARGIN, 14, 0, &ui_font_26, lv_color_white(), title);
    if (measuring) {
        lv_obj_t *stop = add_button(screen(), (box_t){656, 5, 130, 50}, LOOK_BAD, tr(T_STOP),
                                    COMMAND(STOP, 0));
        lv_obj_set_style_border_width(stop, 2, 0);
        lv_obj_set_style_border_color(stop, lv_color_white(), 0);
    }
    draw_pill(measuring ? 642 : 786);
}

/* ---- Home ---- */

static void draw_tile(int column, int row, const char *icon, text_t title, text_t help, page_t page)
{
    const box_t box = {304 + 247 * column, TOP + 200 * row, 231, 184};
    lv_obj_t *tile = add_button(screen(), box, LOOK_SECONDARY, NULL, COMMAND(GO, page));
    (void)add_text(tile, 18, 16, 0, &ui_font_icons, COLOR_NAVY, icon);
    (void)add_text(tile, 18, 100, 0, &ui_font_20, COLOR_NAVY, tr(title));
    (void)add_text(tile, 18, 128, 200, &ui_font_16, COLOR_MUTE, tr(help));
}

void draw_home(void)
{
    static const text_t names[] = {T_CHAIN_OFF, T_CHAIN_POWERING, T_CHAIN_READY, T_CHAIN_EMITTING,
                                   T_CHAIN_FAULT};
    static const text_t says[] = {T_SAY_OFF, T_SAY_POWERING, T_SAY_READY, T_NONE, T_SAY_FAULT};
    const rf_state_t state = ui.reader->chain.state;
    draw_header("SIRFA", false);
    (void)add_text(screen(), 106, 24, 0, &ui_font_16, COLOR_LINE, "v" SIRFA_VERSION);
    (void)add_button(screen(), (box_t){578, 6, 64, 48}, LOOK_BAR, tr(T_OTHER_LANGUAGE),
                     COMMAND(LANGUAGE, 0));

    lv_obj_t *chain = add_panel(screen(), (box_t){MARGIN, TOP, 270, 384}, COLOR_SOFT, 8);
    (void)add_text(chain, 20, 20, 0, &ui_font_16, COLOR_MUTE, tr(T_CHAIN));
    (void)add_text(chain, 20, 44, 0, &ui_font_42, COLOR_NAVY, tr(names[state]));
    (void)add_text(chain, 20, 108, 230, &ui_font_16, COLOR_INK, tr(says[state]));
    if (state == RF_OFF) {
        (void)add_button(chain, (box_t){20, 272, 230, 92}, LOOK_PRIMARY, tr(T_TURN_RF_ON),
                         COMMAND(RF_ON, 0));
    } else {
        (void)add_button(chain, (box_t){20, 272, 230, 92}, LOOK_BAD, tr(T_TURN_RF_OFF),
                         COMMAND(RF_OFF, 0));
    }
    draw_tile(0, 0, ICON_REGISTER, T_REGISTER_TAG, T_REGISTER_SUB, PAGE_REGISTER);
    draw_tile(1, 0, ICON_VERIFY, T_VERIFY_TAG, T_VERIFY_SUB, PAGE_VERIFY);
    draw_tile(0, 1, ICON_MANUAL, T_MANUAL, T_MANUAL_SUB, PAGE_MANUAL);
    draw_tile(1, 1, ICON_SETTINGS, T_SETTINGS, T_SETTINGS_SUB, PAGE_SETTINGS);
}

/* ---- Shared by the pages that start a measurement ---- */

/* "About 4.0 s", or that the range is not valid. */
static const char *about(char *buffer, size_t size, uint64_t time_us)
{
    char time[TEXT_SIZE];
    if (time_us == 0U) {
        return tr(T_RANGE_NOT_VALID);
    }
    lv_snprintf(buffer, size, tr(T_ABOUT), format_time(time, (double)time_us / 1e6));
    return buffer;
}

static void format_range(char *buffer, size_t size, const sirfa_range_t *range)
{
    char from[TEXT_SIZE], to[TEXT_SIZE], step[TEXT_SIZE];
    lv_snprintf(buffer, size, tr(T_RANGE), format_number(from, (double)range->start_hz / 1e9, 3),
                format_number(to, (double)range->stop_hz / 1e9, 3),
                format_number(step, (double)range->step_hz / 1e6, 3));
}

static void draw_start(action_t action, bool possible)
{
    const command_t command = {.action = (uint8_t)action, .argument = 0};
    lv_obj_t *button = add_button(screen(), (box_t){COLUMN_X, 366, COLUMN_W, 96}, LOOK_PRIMARY,
                                  tr(T_START), command);
    set_enabled(button, possible);
}

/* ---- Register tag ---- */

void draw_register(void)
{
    const settings_t *s = &ui.reader->settings;
    char text[160];
    draw_header(tr(T_REGISTER_TAG), true);
    add_field(screen(), (box_t){MARGIN, TOP, 454, 58}, LOOK_FIELD, tr(T_NAME), ui.name,
              COMMAND(EDIT_NAME, 0));
    format_range(text, sizeof text, &s->register_range);
    (void)add_text(screen(), MARGIN, 158, 454, &ui_font_20, COLOR_INK, text);
    lv_snprintf(text, sizeof text, tr(T_REGISTER_PLAN), s->register_sweeps, s->register_samples);
    (void)add_text(screen(), MARGIN, 192, 454, &ui_font_16, COLOR_MUTE, text);
    (void)add_button(screen(), (box_t){MARGIN, 400, 230, 62}, LOOK_SECONDARY,
                     tr(T_CHANGE_SETTINGS), COMMAND(GO, PAGE_SETTINGS));

    const uint64_t time_us = reader_register_time_us(ui.reader, s);
    (void)add_text(screen(), COLUMN_X, TOP, 0, &ui_font_16, COLOR_MUTE, tr(T_EXPECTED_TIME));
    (void)add_text(screen(), COLUMN_X, 104, 0, &ui_font_26, COLOR_INK,
                   about(text, sizeof text, time_us));
    (void)add_text(screen(), COLUMN_X, 148, COLUMN_W, &ui_font_16, COLOR_MUTE, tr(T_KEEP_STILL));
    draw_start(ACTION_REGISTER, time_us > 0U);
}

/* ---- Verify tag ---- */

static void draw_message(text_t title, text_t help)
{
    (void)add_centered(screen(), MARGIN, 190, 764, &ui_font_26, COLOR_INK, tr(title));
    (void)add_centered(screen(), MARGIN, 232, 764, &ui_font_16, COLOR_MUTE, tr(help));
}

static void draw_list(void)
{
    char text[TEXT_SIZE];
    const uint32_t count = ui.list_count;
    box_t box = {MARGIN, TOP, 454, 58};
    lv_snprintf(text, sizeof text, tr(T_IN_MEMORY), (unsigned)count);
    add_field(screen(), box, ui.chosen_slot < 0 ? LOOK_SECONDARY : LOOK_FIELD, text, tr(T_ALL_TAGS),
              COMMAND(SELECT, -1));
    for (int i = 0; i < ui.row_count; i++) {
        const list_row_t *row = &ui.rows[i];
        box.y += 65;
        lv_snprintf(text, sizeof text, tr(T_POINTS), row->points);
        add_field(screen(), box, ui.chosen_slot == row->slot ? LOOK_SECONDARY : LOOK_FIELD,
                  row->damaged ? "" : text, row->damaged ? tr(T_DAMAGED) : row->name,
                  COMMAND(SELECT, i));
    }
    if (count > LIST_ROWS) {
        lv_obj_t *previous = add_button(screen(), (box_t){MARGIN, 404, 130, 58}, LOOK_SECONDARY,
                                        tr(T_PREVIOUS), COMMAND(LIST_PAGE, -1));
        lv_obj_t *next = add_button(screen(), (box_t){342, 404, 130, 58}, LOOK_SECONDARY,
                                    tr(T_NEXT), COMMAND(LIST_PAGE, 1));
        const uint32_t last = ui.list_first + (uint32_t)ui.row_count;
        set_enabled(previous, ui.list_first > 0U);
        set_enabled(next, last < count);
        lv_snprintf(text, sizeof text, tr(T_PAGE_OF), (unsigned)(ui.list_first + 1U),
                    (unsigned)last, (unsigned)count);
        (void)add_centered(screen(), 152, 423, 186, &ui_font_16, COLOR_MUTE, text);
    }
}

void draw_verify(void)
{
    draw_header(tr(T_VERIFY_TAG), true);
    if (ui.reader->store->slots == 0U) {
        draw_message(T_NO_MEMORY, T_NO_MEMORY_HELP);
        return;
    }
    if (!ui.list_ready) {
        return; /* a moment after the start */
    }
    if (ui.list_count == 0U) {
        draw_message(T_NO_PROFILES_YET, T_REGISTER_FIRST);
        (void)add_button(screen(), (box_t){300, 280, 200, 62}, LOOK_PRIMARY, tr(T_REGISTER_TAG),
                         COMMAND(GO, PAGE_REGISTER));
        return;
    }
    draw_list();

    char text[160];
    const bool all = ui.chosen_slot < 0;
    const settings_t *s = &ui.reader->settings;
    const sirfa_range_t *range = all ? &s->register_range : &ui.profile.range;
    (void)add_text(screen(), COLUMN_X, TOP, 0, &ui_font_16, COLOR_MUTE, tr(T_COMPARE_WITH));
    (void)add_text(screen(), COLUMN_X, 102, COLUMN_W, &ui_font_20, COLOR_INK,
                   all                 ? tr(T_ALL_TAGS)
                   : ui.chosen_damaged ? tr(T_DAMAGED)
                                       : ui.profile.name);
    uint64_t time_us = 0;
    if (!ui.chosen_damaged) {
        format_range(text, sizeof text, range);
        (void)add_text(screen(), COLUMN_X, 156, COLUMN_W, &ui_font_16, COLOR_INK, text);
        time_us = reader_verify_time_us(ui.reader, s, range);
        (void)add_text(screen(), COLUMN_X, 204, 0, &ui_font_20, COLOR_NAVY,
                       about(text, sizeof text, time_us));
    }
    if (all) {
        (void)add_text(screen(), COLUMN_X, 250, COLUMN_W, &ui_font_16, COLOR_MUTE,
                       tr(T_ALL_TAGS_HELP));
    } else {
        (void)add_button(screen(), (box_t){COLUMN_X, 288, COLUMN_W, 62}, LOOK_SECONDARY,
                         tr(T_DELETE_PROFILE), COMMAND(DELETE, 0));
    }
    draw_start(ACTION_VERIFY, time_us > 0U);
}

/* ---- Settings, and the levels in Manual control ---- */

static void draw_setting(setting_key_t key, box_t box)
{
    const setting_field_t *field = &setting_fields[key];
    const double value = setting_get(&ui.reader->settings, key);
    char text[TEXT_SIZE];
    if (field->unit != NULL) {
        format_number(text, value, field->decimals);
        if (field->unit[0] != '\0') {
            lv_strcat(text, " ");
            lv_strcat(text, field->unit);
        }
        add_field(screen(), box, LOOK_FIELD, tr(field->name), text, COMMAND(EDIT_SETTING, key));
    } else if (key == SET_LANGUAGE) {
        add_field(screen(), box, LOOK_FIELD, tr(field->name), tr(T_LANGUAGE_NAME),
                  COMMAND(LANGUAGE, 0));
    } else {
        add_field(screen(), box, value != 0.0 ? LOOK_SECONDARY : LOOK_FIELD, tr(field->name),
                  tr(value != 0.0 ? T_ON : T_OFF), COMMAND(TOGGLE, key));
    }
}

void draw_settings(void)
{
    const settings_t *s = &ui.reader->settings;
    const setting_group_t first = ui.settings_reader ? GROUP_SCREEN : GROUP_REGISTER;
    const setting_group_t last = ui.settings_reader ? GROUP_POWER : GROUP_LEVELS;
    draw_header(tr(T_SETTINGS), true);
    (void)add_button(screen(), (box_t){482, 6, 160, 48}, LOOK_BAR,
                     tr(ui.settings_reader ? T_PAGE_MEASUREMENT : T_PAGE_READER),
                     COMMAND(SETTINGS_PAGE, 0));
    for (setting_group_t group = first; group <= last; group++) {
        box_t box = {MARGIN + 257 * (int32_t)(group - first), 110, 250, 52};
        char text[TEXT_SIZE];
        (void)add_text(screen(), box.x, TOP - 2, 0, &ui_font_20, COLOR_NAVY,
                       tr(setting_groups[group]));
        for (setting_key_t key = 0; key < SETTING_COUNT; key++) {
            if (setting_fields[key].group == group && setting_in_use(s, key)) {
                draw_setting(key, box);
                box.y += 59;
            }
        }
        if (group == GROUP_REGISTER || group == GROUP_VERIFY) {
            const uint64_t time_us = (group == GROUP_REGISTER)
                                         ? reader_register_time_us(ui.reader, s)
                                         : reader_verify_time_us(ui.reader, s, &s->register_range);
            (void)add_text(screen(), box.x, 408, 0, &ui_font_16, COLOR_MUTE, tr(T_EXPECTED_TIME));
            (void)add_text(screen(), box.x, 430, 0, &ui_font_20, COLOR_NAVY,
                           about(text, sizeof text, time_us));
        }
    }
}

/* ---- Manual control ---- */

static uint64_t manual_time_us(void)
{
    sirfa_range_t range;
    if (!ui.manual_sweep) {
        return 1; /* until STOP */
    }
    if (!manual_range(&range)) {
        return 0;
    }
    const sweep_config_t config = {
        .output = ui.output,
        .range = range,
        .samples = ui.reader->settings.register_samples,
        .dwell_us = (uint32_t)(ui.manual[ui.output][MANUAL_DWELL] * 1000.0),
    };
    return sweep_time_us(ui.reader->chain.hal, &config, 1);
}

static void draw_manual_field(manual_field_t field, text_t name, const char *unit, int32_t y)
{
    char text[TEXT_SIZE];
    format_number(text, ui.manual[ui.output][field], 3);
    lv_strcat(text, unit);
    add_field(screen(), (box_t){MARGIN, y, 454, 54}, LOOK_FIELD, tr(name), text,
              COMMAND(EDIT_MANUAL, field));
}

static void draw_manual_levels(void)
{
    const settings_t *s = &ui.reader->settings;
    draw_setting(SET_TX_AGC, (box_t){MARGIN, 408, 200, 54});
    draw_setting(s->tx_agc ? SET_TX_POWER : SET_TX_ATT, (box_t){226, 408, 246, 54});
}

void draw_manual(void)
{
    char text[TEXT_SIZE], low[TEXT_SIZE], high[TEXT_SIZE];
    draw_header(tr(T_MANUAL), true);
    (void)add_button(screen(), (box_t){MARGIN, TOP, 224, 54},
                     ui.manual_sweep ? LOOK_SECONDARY : LOOK_PRIMARY, tr(T_TONE), COMMAND(TAB, 0));
    (void)add_button(screen(), (box_t){248, TOP, 224, 54},
                     ui.manual_sweep ? LOOK_PRIMARY : LOOK_SECONDARY, tr(T_LINEAR_SWEEP),
                     COMMAND(TAB, 1));
    if (ui.manual_sweep) {
        draw_manual_field(MANUAL_FROM, T_FROM, " MHz", 144);
        draw_manual_field(MANUAL_TO, T_TO, " MHz", 206);
        draw_manual_field(MANUAL_STEP, T_STEP, " MHz", 268);
        if (ui.output != SIRFA_OUT_TX) {
            draw_manual_field(MANUAL_DWELL, T_DWELL, " ms", 330);
        }
    } else {
        draw_manual_field(MANUAL_TONE, T_FREQUENCY, " MHz", 144);
    }
    if (ui.output == SIRFA_OUT_TX) {
        draw_manual_levels();
    }

    (void)add_text(screen(), COLUMN_X, TOP, 0, &ui_font_16, COLOR_MUTE, tr(T_OUTPUT));
    for (int i = 0; i < SIRFA_OUT_COUNT; i++) {
        const box_t box = {COLUMN_X + 148 * (i % 2), 104 + 62 * (i / 2), 142, 54};
        (void)add_button(screen(), box, i == (int)ui.output ? LOOK_PRIMARY : LOOK_SECONDARY,
                         output_names[i], COMMAND(OUTPUT, i));
    }
    const sirfa_range_t limits = adf4371_output_range(ui.output);
    lv_snprintf(text, sizeof text, tr(T_LIMITS),
                format_number(low, (double)limits.start_hz / 1e6, 3),
                format_number(high, (double)limits.stop_hz / 1e6, 3));
    (void)add_text(screen(), COLUMN_X, 234, 0, &ui_font_16, COLOR_MUTE, text);
    const uint64_t time_us = manual_time_us();
    if (ui.manual_sweep) {
        (void)add_text(screen(), COLUMN_X, 270, 0, &ui_font_20, COLOR_NAVY,
                       about(text, sizeof text, time_us));
    }
    draw_start(ACTION_MANUAL, time_us > 0U);
}
