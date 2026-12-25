/* Carries out what the user asks for, follows the reader and decides what to draw. */
#include "ui.h"

#include <string.h>

#include "catalog.h"
#include "dialogs.h"
#include "pages.h"
#include "setting_fields.h"
#include "sirfa/adf4371.h"

#define PROGRESS_MS 100U /* between updates of a measurement */
#define MAX_DWELL_MS 10000.0

ui_state_t ui;

const char *const output_names[SIRFA_OUT_COUNT] = {"TX", "RF8", "RF16", "RF32"};

static bool dirty; /* the page has to be drawn again */

/* ---- Queue of commands ---- */

#define QUEUE_SIZE 8U

static command_t queue[QUEUE_SIZE];
static unsigned queued;

void actions_push(command_t command)
{
    if (queued < QUEUE_SIZE) {
        queue[queued++] = command;
    }
}

bool actions_pop(command_t *command)
{
    if (queued == 0U) {
        return false;
    }
    *command = queue[0];
    queued--;
    memmove(queue, queue + 1, queued * sizeof queue[0]);
    return true;
}

/* ---- Start of a measurement ----
 * If the RF chain is off, the user is asked first, and the measurement waits until
 * the supplies are on. */

static void (*waiting)(void);

static void turn_on_and_start(void)
{
    if (reader_rf_on(ui.reader) != SIRFA_OK && ui.reader->chain.state != RF_POWERING) {
        waiting = NULL;
    }
}

static void when_ready(void (*start)(void))
{
    const rf_state_t state = ui.reader->chain.state;
    if (state == RF_READY) {
        start();
        return;
    }
    waiting = start;
    if (state != RF_POWERING) {
        dialog_ask(tr(T_ASK_RF_TITLE), tr(T_ASK_RF), tr(T_CANCEL), tr(T_TURN_ON), false,
                   turn_on_and_start);
    }
}

static void start_register(void)
{
    (void)reader_register(ui.reader, ui.name);
}

static void start_verify(void)
{
    (void)(ui.chosen_slot < 0 ? reader_identify(ui.reader)
                              : reader_verify(ui.reader, &ui.profile));
}

bool manual_range(sirfa_range_t *range)
{
    const double *fields = ui.manual[ui.output];
    range->start_hz = (uint64_t)(fields[MANUAL_FROM] * 1e6 + 0.5);
    range->stop_hz = (uint64_t)(fields[MANUAL_TO] * 1e6 + 0.5);
    range->step_hz = (uint64_t)(fields[MANUAL_STEP] * 1e6 + 0.5);
    return sweep_point_count(ui.output, range) > 0U;
}

static void start_manual(void)
{
    const double *fields = ui.manual[ui.output];
    sirfa_range_t range;
    if (!ui.manual_sweep) {
        (void)reader_tone(ui.reader, ui.output, (uint64_t)(fields[MANUAL_TONE] * 1e6 + 0.5));
    } else if (manual_range(&range)) {
        (void)reader_sweep(ui.reader, ui.output, &range, (uint32_t)(fields[MANUAL_DWELL] * 1000.0));
    }
}

/* ---- Verify tag: list and chosen profile ---- */

static bool load_name(int slot, char name[PROFILE_NAME_SIZE], uint16_t *points)
{
    static profile_t profile;
    if (slot < 0 || store_load(ui.reader->store, (uint32_t)slot, &profile) != SIRFA_OK) {
        name[0] = '\0';
        *points = 0;
        return false;
    }
    memcpy(name, profile.name, PROFILE_NAME_SIZE);
    *points = profile.count;
    return true;
}

static void load_list(void)
{
    const uint32_t count = ui.list_count;
    if (ui.list_first >= count) {
        ui.list_first = (count == 0U) ? 0U : (count - 1U) / LIST_ROWS * LIST_ROWS;
    }
    ui.row_count = 0;
    while (ui.row_count < LIST_ROWS && ui.list_first + (uint32_t)ui.row_count < count) {
        list_row_t *row = &ui.rows[ui.row_count];
        row->slot = catalog_slot(ui.list_first + (uint32_t)ui.row_count);
        row->damaged = !load_name(row->slot, row->name, &row->points);
        ui.row_count++;
    }
}

static void choose(int slot)
{
    ui.chosen_slot = slot;
    ui.chosen_damaged =
        slot >= 0 && store_load(ui.reader->store, (uint32_t)slot, &ui.profile) != SIRFA_OK;
}

static void delete_chosen(void)
{
    (void)store_delete(ui.reader->store, (uint32_t)ui.chosen_slot);
    ui.chosen_slot = -1;
    ui.chosen_damaged = false;
}

static void ask_delete(void)
{
    char title[64];
    if (ui.chosen_slot < 0) {
        return;
    }
    lv_snprintf(title, sizeof title, tr(T_DELETE_TITLE),
                ui.chosen_damaged ? tr(T_DAMAGED) : ui.profile.name);
    dialog_ask(title, tr(T_DELETE_HELP), tr(T_CANCEL), tr(T_DELETE), true, delete_chosen);
}

/* ---- Register tag ---- */

/* Named after the slot, which is free, so the names proposed do not repeat. */
static void propose_name(void)
{
    const int slot = catalog_next_free();
    lv_snprintf(ui.name, sizeof ui.name, "Sample %02d", slot < 0 ? 1 : slot + 1);
}

static void save_name(const char *name)
{
    lv_strlcpy(ui.name, name, sizeof ui.name);
}

/* ---- Settings ---- */

static setting_key_t edited_setting;

static bool change_setting(setting_key_t key, double value)
{
    settings_t settings = ui.reader->settings;
    return setting_set(&settings, key, value) &&
           reader_apply_settings(ui.reader, &settings) == SIRFA_OK;
}

static bool save_setting(double value)
{
    return change_setting(edited_setting, value);
}

static void toggle_setting(setting_key_t key)
{
    (void)change_setting(key, setting_get(&ui.reader->settings, key) != 0.0 ? 0.0 : 1.0);
}

static void edit_setting(setting_key_t key)
{
    const setting_field_t *field = &setting_fields[key];
    char name[64];
    edited_setting = key;
    lv_snprintf(name, sizeof name, "%s: %s", tr(setting_groups[field->group]), tr(field->name));
    dialog_keypad(name, field->unit, setting_get(&ui.reader->settings, key), tr(field->hint),
                  save_setting);
}

/* ---- Manual control ---- */

static manual_field_t edited_manual;

static bool save_manual(double value)
{
    const sirfa_range_t limits = adf4371_output_range(ui.output);
    bool ok;
    switch (edited_manual) {
    case MANUAL_DWELL:
        ok = value >= 0.0 && value <= MAX_DWELL_MS;
        break;
    case MANUAL_STEP:
        ok = value * 1e6 >= (double)limits.step_hz && value <= 1e5;
        break;
    default:
        ok = value * 1e6 >= (double)limits.start_hz && value * 1e6 <= (double)limits.stop_hz;
        break;
    }
    if (ok) {
        ui.manual[ui.output][edited_manual] = value;
    }
    return ok;
}

static void edit_manual(manual_field_t field)
{
    static const text_t names[MANUAL_COUNT] = {T_FREQUENCY, T_FROM, T_TO, T_STEP, T_DWELL};
    const sirfa_range_t limits = adf4371_output_range(ui.output);
    char hint[64], low[TEXT_SIZE], high[TEXT_SIZE];
    edited_manual = field;
    if (field == MANUAL_DWELL) {
        lv_strlcpy(hint, tr(T_LIMITS_DWELL), sizeof hint);
    } else if (field == MANUAL_STEP) {
        lv_snprintf(hint, sizeof hint, tr(T_LIMITS_STEP),
                    format_number(low, (double)limits.step_hz / 1e6, 3));
    } else {
        lv_snprintf(hint, sizeof hint, tr(T_LIMITS),
                    format_number(low, (double)limits.start_hz / 1e6, 3),
                    format_number(high, (double)limits.stop_hz / 1e6, 3));
    }
    dialog_keypad(tr(names[field]), field == MANUAL_DWELL ? "ms" : "MHz",
                  ui.manual[ui.output][field], hint, save_manual);
}

/* ---- Commands ---- */

static void go(page_t page)
{
    if (page == PAGE_REGISTER) {
        propose_name();
    } else if (page == PAGE_VERIFY) {
        if (ui.page == PAGE_HOME) {
            ui.list_first = 0;
            ui.chosen_slot = -1;
        }
        choose(ui.chosen_slot); /* Identify may have used the place of the profile */
        load_list();
    }
    ui.page = page;
}

static void move_list(int direction)
{
    if (direction > 0 && ui.list_first + LIST_ROWS < ui.list_count) {
        ui.list_first += LIST_ROWS;
    } else if (direction < 0) {
        ui.list_first -= LV_MIN(ui.list_first, (uint32_t)LIST_ROWS);
    }
    load_list();
}

static void run_command(command_t command)
{
    const int argument = command.argument;
    if (command.action == ACTION_STOP) {
        reader_stop(ui.reader);
        return;
    }
    if (command.action == ACTION_KEY) {
        /* The window changes by itself, and must stay while the finger is on it. */
        dialog_key(argument);
        dirty = dirty || !dialog_is_open();
        return;
    }
    dirty = true;
    if (command.action == ACTION_DIALOG_YES) {
        dialog_accept();
        return;
    }
    if (command.action == ACTION_DIALOG_NO) {
        dialog_close();
        waiting = NULL;
        return;
    }
    if (ui.reader->task != TASK_NONE) {
        return; /* a measurement has just started: the button belongs to the old page */
    }
    switch ((action_t)command.action) {
    case ACTION_GO: go((page_t)argument); break;
    case ACTION_RF_ON: (void)reader_rf_on(ui.reader); break;
    case ACTION_RF_OFF: reader_rf_off(ui.reader); break;
    case ACTION_LANGUAGE: toggle_setting(SET_LANGUAGE); break;
    case ACTION_TOGGLE: toggle_setting((setting_key_t)argument); break;
    case ACTION_EDIT_SETTING: edit_setting((setting_key_t)argument); break;
    case ACTION_SETTINGS_PAGE: ui.settings_reader = !ui.settings_reader; break;
    case ACTION_EDIT_NAME: dialog_keyboard(ui.name, save_name); break;
    case ACTION_REGISTER: when_ready(start_register); break;
    case ACTION_SELECT:
        choose(argument >= 0 && argument < ui.row_count ? ui.rows[argument].slot : -1);
        break;
    case ACTION_LIST_PAGE: move_list(argument); break;
    case ACTION_VERIFY: when_ready(start_verify); break;
    case ACTION_DELETE: ask_delete(); break;
    case ACTION_TAB: ui.manual_sweep = argument != 0; break;
    case ACTION_OUTPUT: ui.output = (sirfa_output_t)argument; break;
    case ACTION_EDIT_MANUAL: edit_manual((manual_field_t)argument); break;
    case ACTION_MANUAL: when_ready(start_manual); break;
    default: break;
    }
}

/* ---- What the reader does by itself, or because of the PC ---- */

static void confirm_fault(void)
{
    rf_chain_confirm_fault(&ui.reader->chain);
}

static void show_fault(void)
{
    static const char *const rails[SIRFA_RAIL_COUNT] = {
        [SIRFA_RAIL_BUCK] = "BUCK", [SIRFA_RAIL_BOOST] = "BOOST", [SIRFA_RAIL_LDO1] = "LDO1",
        [SIRFA_RAIL_LDO2] = "LDO2", [SIRFA_RAIL_LDO3] = "LDO3",   [SIRFA_RAIL_LDO4] = "LDO4",
        [SIRFA_RAIL_LDO5] = "LDO5", [SIRFA_RAIL_LDO6] = "LDO6",   [SIRFA_RAIL_CPI] = "CPI",
    };
    const rf_chain_t *chain = &ui.reader->chain;
    char text[200];
    if (chain->fault == RF_FAULT_RAIL) {
        lv_snprintf(text, sizeof text, tr(T_FAULT_RAIL), rails[chain->fault_rail]);
    } else {
        lv_strlcpy(text, tr(chain->fault == RF_FAULT_LOCK ? T_FAULT_LOCK : T_FAULT_SUPPLY),
                   sizeof text);
    }
    waiting = NULL;
    dialog_ask(tr(T_RF_FAULT), text, NULL, tr(T_CONFIRM), false, confirm_fault);
}

static void measurement_started(void)
{
    const reader_t *r = ui.reader;
    ui.task = r->task;
    ui.total_s = (double)sweep_time_us(r->chain.hal, &r->sweep.cfg, r->sweeps) / 1e6;
    dialog_close();
    waiting = NULL;
}

static void measurement_ended(void)
{
    const reader_t *r = ui.reader;
    ui.page = PAGE_RESULT;
    if (ui.task == TASK_IDENTIFY) {
        uint16_t points;
        (void)load_name(r->second_slot, ui.second, &points);
        (void)load_name(r->best_slot, ui.best, &points);
        if (r->best_slot >= 0) {
            (void)store_load(r->store, (uint32_t)r->best_slot, &ui.profile);
        }
    }
}

/* Any change here means a new page. */
static struct {
    rf_state_t rf;
    reader_task_t task;
    settings_t settings;
    uint32_t changes;
} seen;

static void follow_reader(void)
{
    const reader_t *r = ui.reader;
    if (catalog_poll(r->store) && (!ui.list_ready || r->store->changes != seen.changes)) {
        ui.list_ready = true;
        ui.list_count = catalog_count();
        seen.changes = r->store->changes;
        if (ui.page == PAGE_VERIFY && r->task == TASK_NONE) {
            choose(ui.chosen_slot); /* the PC may have deleted it */
            load_list();
        }
        dirty = true;
    }
    if (r->task != seen.task) {
        /* One measurement can follow another between two calls. */
        if (seen.task != TASK_NONE) {
            measurement_ended();
        }
        if (r->task != TASK_NONE) {
            measurement_started();
        }
        seen.task = r->task;
        dirty = true;
    }
    if (r->chain.state != seen.rf) {
        seen.rf = r->chain.state;
        dirty = true;
        if (seen.rf == RF_FAULT) {
            show_fault();
        }
    }
    if (memcmp(&seen.settings, &r->settings, sizeof seen.settings) != 0) {
        memcpy(&seen.settings, &r->settings, sizeof seen.settings);
        strings_set_language(r->settings.language == 0U ? LANGUAGE_ENGLISH : LANGUAGE_PORTUGUESE);
        dirty = true;
    }
    if (waiting != NULL && seen.rf == RF_READY && !dialog_is_open()) {
        void (*const start)(void) = waiting;
        waiting = NULL;
        start();
    } else if (waiting != NULL && seen.rf == RF_OFF && !dialog_is_open()) {
        waiting = NULL;
    }
}

/* ---- Drawing ---- */

static void draw(void)
{
    lv_obj_clean(lv_screen_active());
    if (ui.reader->task != TASK_NONE) {
        draw_running();
    } else {
        switch (ui.page) {
        case PAGE_REGISTER: draw_register(); break;
        case PAGE_VERIFY: draw_verify(); break;
        case PAGE_MANUAL: draw_manual(); break;
        case PAGE_SETTINGS: draw_settings(); break;
        case PAGE_RESULT: draw_result(); break;
        default: draw_home(); break;
        }
    }
    dialog_draw();
}

void ui_poll(void)
{
    static uint32_t drawn_at;
    command_t command;
    while (actions_pop(&command)) {
        rf_chain_activity(&ui.reader->chain);
        run_command(command);
        follow_reader();
    }
    follow_reader();
    if (dirty) {
        dirty = false;
        drawn_at = lv_tick_get();
        draw();
    } else if (ui.reader->task != TASK_NONE && lv_tick_elaps(drawn_at) >= PROGRESS_MS) {
        drawn_at = lv_tick_get();
        update_running();
    }
}

void ui_take_point(uint32_t index, const sweep_point_t *point)
{
    if (index >= SIRFA_MAX_POINTS) {
        return;
    }
    if (index == 0U) {
        for (size_t i = 0; i < SIRFA_MAX_POINTS; i++) {
            ui.live_cdb[i] = PROFILE_NO_DATA;
        }
    }
    ui.live_cdb[index] =
        sweep_point_usable(point) ? profile_encode_db(point->response_db) : PROFILE_NO_DATA;
}

void ui_init(reader_t *reader)
{
    static const double presets[SIRFA_OUT_COUNT][MANUAL_COUNT] = {
        [SIRFA_OUT_TX] = {5000, 4000, 8000, 10, 1},
        [SIRFA_OUT_RF8] = {1000, 1000, 4000, 10, 1},
        [SIRFA_OUT_RF16] = {12000, 8000, 16000, 20, 1},
        [SIRFA_OUT_RF32] = {24000, 16000, 32000, 40, 1},
    };
    memset(&ui, 0, sizeof ui);
    ui.reader = reader;
    ui.page = PAGE_HOME;
    ui.chosen_slot = -1;
    memcpy(ui.manual, presets, sizeof presets);
    seen.rf = reader->chain.state;
    seen.settings.verify_sweeps = 0; /* not valid: the first call sees a change */
    widgets_init();
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_white(), 0);
    lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_COVER, 0);
    lv_obj_set_scrollable(lv_screen_active(), false);
    dirty = true;
}
