/* The pages during a measurement and after it. */
#include "pages.h"

#include "graph.h"
#include "ui.h"

#define MARGIN 18
#define WIDTH (UI_WIDTH - 2 * MARGIN)

static const box_t graph_box = {MARGIN, 74, WIDTH, 310};

static lv_obj_t *screen(void)
{
    return lv_screen_active();
}

static text_t title(void)
{
    switch (ui.task) {
    case TASK_REGISTER: return T_REGISTER_TAG;
    case TASK_VERIFY:
    case TASK_IDENTIFY: return T_VERIFY_TAG;
    default: return T_MANUAL;
    }
}

/* Only the TX output has the detectors. */
static bool has_graph(void)
{
    return ui.task != TASK_TONE && ui.reader->sweep.cfg.output == SIRFA_OUT_TX;
}

static bool is_private(void)
{
    return ui.reader->settings.privacy && has_graph();
}

static const char *output_text(char *buffer, size_t size)
{
    lv_snprintf(buffer, size, tr(T_OUTPUT_NAMED), output_names[ui.reader->sweep.cfg.output]);
    return buffer;
}

/* ---- Running ---- */

static struct {
    lv_obj_t *where;
    lv_obj_t *left;
    lv_obj_t *big;
    lv_obj_t *bar;
    bool graph;
} moving;

void draw_running(void)
{
    char text[TEXT_SIZE], number[TEXT_SIZE];
    const sweep_config_t *config = &ui.reader->sweep.cfg;
    lv_memzero(&moving, sizeof moving);
    draw_header(tr(title()), false);
    if (ui.task == TASK_TONE) {
        (void)add_centered(screen(), MARGIN, 160, WIDTH, &ui_font_20, COLOR_MUTE,
                           output_text(text, sizeof text));
        lv_snprintf(text, sizeof text, tr(T_AT_FREQUENCY),
                    format_number(number, (double)config->range.start_hz / 1e6, 3));
        (void)add_centered(screen(), MARGIN, 210, WIDTH, &ui_font_42, COLOR_MAGENTA, text);
        moving.where = add_centered(screen(), MARGIN, 290, WIDTH, &ui_font_20, COLOR_INK, "");
        update_running();
        return;
    }

    if (has_graph() && !is_private()) {
        const bool with_profile = ui.task == TASK_VERIFY;
        graph_create(screen(), graph_box, &config->range, ui.reader->sweep.count, with_profile);
        if (with_profile) {
            graph_set(CURVE_PROFILE, ui.reader->profile->response_cdb);
        }
        moving.graph = true;
    } else {
        (void)add_centered(screen(), MARGIN, 160, WIDTH, &ui_font_20, COLOR_MUTE,
                           is_private() ? tr(T_PRIVACY_MODE) : output_text(text, sizeof text));
        moving.big = add_centered(screen(), MARGIN, 210, WIDTH, &ui_font_42, COLOR_NAVY, "");
    }
    (void)add_panel(screen(), (box_t){MARGIN, 400, WIDTH, 12}, COLOR_SOFT, 6);
    moving.bar = add_panel(screen(), (box_t){MARGIN, 400, 0, 12}, COLOR_MAGENTA, 6);
    moving.where = add_text(screen(), MARGIN, 428, 0, &ui_font_20, COLOR_INK, "");
    moving.left = add_text(screen(), MARGIN + WIDTH - 260, 428, 260, &ui_font_20, COLOR_NAVY, "");
    lv_obj_set_style_text_align(moving.left, LV_TEXT_ALIGN_RIGHT, 0);
    update_running();
}

static void update_tone(void)
{
    char text[TEXT_SIZE + 32], level[TEXT_SIZE];
    if (ui.reader->points_done == 0U) {
        set_text(moving.where, tr(T_WAITING_LOCK));
    } else if (ui.reader->sweep.cfg.output != SIRFA_OUT_TX) {
        set_text(moving.where, tr(T_TONE_ON));
    } else {
        lv_snprintf(text, sizeof text, tr(T_TONE_LEVEL),
                    format_number(level, (double)ui.reader->last_point.tx_dbm, 1));
        set_text(moving.where, text);
    }
}

void update_running(void)
{
    const reader_t *r = ui.reader;
    char text[TEXT_SIZE + 32], number[TEXT_SIZE];
    if (ui.task == TASK_TONE) {
        update_tone();
        return;
    }
    if (r->comparing) {
        set_text(moving.where, tr(T_COMPARING));
        set_text(moving.left, "");
        return;
    }
    const uint32_t count = LV_MAX(r->sweep.count, 1U);
    const uint32_t sweeps = LV_MAX(r->sweeps, 1U);
    const double part = ((double)(r->sweep_number - 1U) * count + r->points_done) /
                        ((double)sweeps * count);
    const uint32_t index = LV_MIN(r->points_done, count - 1U);
    const uint64_t frequency = r->sweep.cfg.range.start_hz + r->sweep.cfg.range.step_hz * index;

    lv_obj_set_width(moving.bar, (int32_t)(part * WIDTH));
    format_number(number, (double)frequency / 1e6, 3);
    if (sweeps > 1U) {
        lv_snprintf(text, sizeof text, tr(T_SWEEP_OF), r->sweep_number, r->sweeps, number);
    } else {
        lv_snprintf(text, sizeof text, tr(T_AT_FREQUENCY), number);
    }
    set_text(moving.where, text);
    lv_snprintf(text, sizeof text, tr(T_TIME_LEFT), format_time(number, ui.total_s * (1.0 - part)));
    set_text(moving.left, text);
    if (moving.graph) {
        graph_set(CURVE_MEASURED, ui.live_cdb);
        graph_refresh();
    } else {
        lv_snprintf(text, sizeof text, "%d %%", (int)(part * 100.0));
        set_text(moving.big, text);
    }
}

/* ---- Result ---- */

static page_t again_page(void)
{
    switch (ui.task) {
    case TASK_REGISTER: return PAGE_REGISTER;
    case TASK_VERIFY:
    case TASK_IDENTIFY: return PAGE_VERIFY;
    default: return PAGE_MANUAL;
    }
}

static void draw_message(const char *big, lv_color_t color, const char *help)
{
    (void)add_centered(screen(), MARGIN, 180, WIDTH, &ui_font_42, color, big);
    (void)add_centered(screen(), MARGIN, 260, WIDTH, &ui_font_20, COLOR_MUTE, help);
}

/* The two lines at the bottom, next to the verdict if there is one. */
static void draw_summary(int32_t x, const char *first, const char *second)
{
    (void)add_text(screen(), x, 408, 0, &ui_font_20, COLOR_INK, first);
    (void)add_text(screen(), x, 436, 0, &ui_font_16, COLOR_MUTE, second);
}

/* Returns where the summary starts. */
static int32_t draw_verdict(text_t verdict, lv_color_t color)
{
    lv_obj_t *label = add_text(screen(), MARGIN, 406, 0, &ui_font_42, color, tr(verdict));
    lv_obj_update_layout(label);
    return MARGIN + lv_obj_get_width(label) + 20;
}

static void draw_graph(bool with_profile, const profile_t *profile, const int16_t *measured)
{
    const reader_t *r = ui.reader;
    if (!has_graph()) {
        draw_message(tr(T_SWEEP_FINISHED), COLOR_INK, tr(T_NO_DETECTOR));
        return;
    }
    if (is_private()) {
        (void)add_centered(screen(), MARGIN, 220, WIDTH, &ui_font_20, COLOR_MUTE,
                           tr(T_PRIVACY_HELP));
        return;
    }
    graph_create(screen(), graph_box, &r->sweep.cfg.range, r->sweep.count, with_profile);
    if (with_profile) {
        graph_set(CURVE_PROFILE, profile->response_cdb);
    }
    graph_set(CURVE_MEASURED, measured);
    graph_refresh();
}

static void draw_identified(void)
{
    const reader_t *r = ui.reader;
    const bool pass = r->result == RESULT_PASS;
    const bool ambiguous = r->result == RESULT_AMBIGUOUS;
    const lv_color_t color = pass ? COLOR_GREEN : COLOR_MAGENTA;
    char text[TEXT_SIZE * 2], number[TEXT_SIZE];

    if (ambiguous) {
        lv_snprintf(text, sizeof text, "%s / %s", ui.best, ui.second);
        draw_message(text, color, tr(T_UNCLEAR_HELP));
    } else if (!pass) {
        draw_message(tr(T_NO_MATCH), color, tr(T_NO_MATCH_HELP));
    } else if (is_private()) {
        draw_message(ui.best, color, tr(T_PRIVACY_HELP));
    } else {
        draw_graph(true, &ui.profile, r->measured.response_cdb);
    }

    char first[TEXT_SIZE * 2], second[TEXT_SIZE * 2];
    lv_snprintf(first, sizeof first, "%s%sNCC %.3f", pass ? ui.best : "", pass ? " · " : "",
                (double)r->score);
    if (r->second_slot >= 0) {
        lv_snprintf(number, sizeof number, "%.3f", (double)r->second_score);
        lv_snprintf(second, sizeof second, tr(T_SECOND), number, (unsigned)r->profiles);
    } else {
        lv_snprintf(second, sizeof second, tr(T_COMPARED), (unsigned)r->profiles);
    }
    if (r->skipped > 0U) {
        const size_t used = lv_strlen(second);
        lv_snprintf(second + used, sizeof second - used, tr(T_LEFT_OUT), (unsigned)r->skipped);
    }
    draw_summary(draw_verdict(pass ? T_PASS : ambiguous ? T_UNCLEAR : T_FAIL, color), first, second);
}

static void draw_verified(void)
{
    const reader_t *r = ui.reader;
    const bool pass = r->result == RESULT_PASS;
    char first[TEXT_SIZE], second[TEXT_SIZE * 2], number[TEXT_SIZE];
    draw_graph(true, r->profile, r->measured.response_cdb);
    lv_snprintf(first, sizeof first, "NCC %.3f", (double)r->score);
    lv_snprintf(second, sizeof second, tr(T_THRESHOLD_IS),
                format_number(number, (double)r->settings.verify_threshold, 3));
    draw_summary(draw_verdict(pass ? T_PASS : T_FAIL, pass ? COLOR_GREEN : COLOR_MAGENTA), first,
                 second);
}

static void draw_measured(void)
{
    const reader_t *r = ui.reader;
    char first[TEXT_SIZE * 2], second[TEXT_SIZE * 2];
    if (ui.task == TASK_REGISTER) {
        draw_graph(false, NULL, r->measured.response_cdb);
        lv_snprintf(first, sizeof first, tr(T_SAVED), r->measured.name);
        lv_snprintf(second, sizeof second, tr(T_SAVED_IN), r->saved_slot, r->sweeps);
    } else {
        draw_graph(false, NULL, ui.live_cdb);
        lv_snprintf(first, sizeof first, tr(T_POINTS), (unsigned)r->sweep.count);
        lv_snprintf(second, sizeof second, "%s", tr(T_NOT_SAVED));
    }
    draw_summary(MARGIN, first, second);
}

void draw_result(void)
{
    const bool manual = ui.task == TASK_TONE || ui.task == TASK_SWEEP;
    text_t why = T_NONE;
    draw_header(tr(title()), true);
    (void)add_button(screen(), (box_t){508, 400, 130, 62}, LOOK_SECONDARY, tr(T_AGAIN),
                     COMMAND(GO, again_page()));
    (void)add_button(screen(), (box_t){652, 400, 130, 62}, LOOK_PRIMARY, tr(T_HOME),
                     COMMAND(GO, PAGE_HOME));
    switch (ui.reader->result) {
    case RESULT_STOPPED: why = manual ? T_OUTPUT_SILENT : T_STOPPED_HELP; break;
    case RESULT_NO_DATA: why = T_FEW_POINTS; break;
    case RESULT_RF_FAULT: why = T_CHAIN_FAILED; break;
    case RESULT_LOCK_LOST: why = T_LOCK_LOST; break;
    case RESULT_NOT_SAVED: why = T_SAVE_FAILED; break;
    case RESULT_NO_PROFILES: why = T_OTHER_RANGE; break;
    default: break;
    }
    if (why != T_NONE) {
        const bool stopped = ui.reader->result == RESULT_STOPPED;
        draw_message(tr(stopped ? T_STOPPED : T_NO_RESULT), COLOR_INK, tr(why));
    } else if (ui.task == TASK_IDENTIFY) {
        draw_identified();
    } else if (ui.task == TASK_VERIFY) {
        draw_verified();
    } else {
        draw_measured();
    }
}
