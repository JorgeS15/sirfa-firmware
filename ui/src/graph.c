#include "graph.h"

/* Room around the curves for the numbers of the axes. */
#define LEFT 46
#define RIGHT 12
#define TOP 26
#define BOTTOM 28

#define MAX_LINES 8
#define X_LABELS 5
#define TEN_DB 1000 /* in 0.01 dB */

/* The thick curve of the profile is under the measured one. Each is a chart of its
 * own, because in a chart all the lines have the same width. */
static lv_obj_t *charts[CURVE_COUNT];
static lv_chart_series_t *series[CURVE_COUNT];
static int32_t values[CURVE_COUNT][SIRFA_MAX_POINTS];
static lv_obj_t *y_labels[MAX_LINES];
static uint32_t points;
static bool two_curves;
static int32_t shown_low, shown_high;
static box_t area;

static lv_obj_t *add_chart(lv_obj_t *parent, curve_t curve, lv_color_t color, int32_t width)
{
    lv_obj_t *chart = lv_chart_create(parent);
    lv_obj_set_pos(chart, area.x + LEFT, area.y + TOP);
    lv_obj_set_size(chart, area.w - LEFT - RIGHT, area.h - TOP - BOTTOM);
    lv_obj_set_clickable(chart, false);
    lv_obj_set_overflow_visible(chart, true);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_div_line_count(chart, 0, 0);
    lv_obj_set_style_line_width(chart, width, LV_PART_ITEMS);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR); /* no dots */
    lv_obj_set_style_line_color(chart, COLOR_GRID, LV_PART_MAIN);
    lv_obj_set_style_line_width(chart, 1, LV_PART_MAIN);
    lv_chart_set_point_count(chart, points);
    series[curve] = lv_chart_add_series(chart, color, LV_CHART_AXIS_PRIMARY_Y);
    for (uint32_t i = 0; i < points; i++) {
        values[curve][i] = LV_CHART_POINT_NONE;
    }
    lv_chart_set_series_ext_y_array(chart, series[curve], values[curve]);
    charts[curve] = chart;
    return chart;
}

static void add_x_labels(lv_obj_t *parent, const sirfa_range_t *range)
{
    const int32_t width = area.w - LEFT - RIGHT;
    for (int i = 0; i < X_LABELS; i++) {
        char text[TEXT_SIZE];
        const double span = (double)range->step_hz * (points - 1U);
        format_number(text, ((double)range->start_hz + span * i / (X_LABELS - 1)) / 1e9, 3);
        if (i == X_LABELS - 1) {
            lv_strcat(text, " GHz");
        }
        const int32_t x = area.x + LEFT + width * i / (X_LABELS - 1);
        lv_obj_t *label = add_text(parent, 0, 0, 0, &ui_font_16, COLOR_MUTE, text);
        const lv_align_t align = LV_ALIGN_TOP_LEFT;
        lv_obj_update_layout(label);
        const int32_t w = lv_obj_get_width(label);
        const int32_t shift = (i == 0) ? 0 : (i == X_LABELS - 1) ? w : w / 2;
        lv_obj_align(label, align, x - shift, area.y + area.h - BOTTOM + 6);
    }
}

void graph_create(lv_obj_t *parent, box_t box, const sirfa_range_t *range, uint32_t count,
                  bool with_profile)
{
    area = box;
    points = LV_CLAMP(1U, count, SIRFA_MAX_POINTS);
    two_curves = with_profile;
    shown_low = shown_high = 0;
    charts[CURVE_PROFILE] = NULL;
    for (int i = 0; i < MAX_LINES; i++) {
        y_labels[i] = add_text(parent, area.x, 0, LEFT - 8, &ui_font_16, COLOR_MUTE, "");
        lv_obj_set_style_text_align(y_labels[i], LV_TEXT_ALIGN_RIGHT, 0);
    }
    add_text(parent, area.x + LEFT, area.y, 0, &ui_font_16, COLOR_MUTE, "dB");
    if (with_profile) {
        (void)add_chart(parent, CURVE_PROFILE, COLOR_NAVY, 5);
        lv_obj_t *measured =
            add_text(parent, 0, 0, 0, &ui_font_16, COLOR_MAGENTA, tr(T_MEASURED));
        lv_obj_t *profile = add_text(parent, 0, 0, 0, &ui_font_16, COLOR_NAVY, tr(T_PROFILE));
        lv_obj_update_layout(measured);
        const int32_t x = area.x + area.w - RIGHT - lv_obj_get_width(measured);
        lv_obj_set_pos(measured, x, area.y);
        lv_obj_set_pos(profile, x - 24 - lv_obj_get_width(profile), area.y);
    }
    (void)add_chart(parent, CURVE_MEASURED, COLOR_MAGENTA, 2);
    add_x_labels(parent, range);
    graph_refresh();
}

void graph_set(curve_t curve, const int16_t *data)
{
    for (uint32_t i = 0; i < points; i++) {
        values[curve][i] = (data[i] == PROFILE_NO_DATA) ? LV_CHART_POINT_NONE : data[i];
    }
}

static int32_t floor_to(int32_t value, int32_t step)
{
    const int32_t rest = value % step;
    return value - (rest < 0 ? rest + step : rest);
}

/* Limits of the Y axis: multiples of 10 dB with 1 dB of room, or of more if the
 * lines would be too many. Returns the distance between lines. */
static int32_t find_scale(int32_t *low, int32_t *high)
{
    int32_t lowest = INT32_MAX, highest = INT32_MIN;
    for (int curve = two_curves ? CURVE_PROFILE : CURVE_MEASURED; curve < CURVE_COUNT; curve++) {
        for (uint32_t i = 0; i < points; i++) {
            const int32_t v = values[curve][i];
            if (v != LV_CHART_POINT_NONE) {
                lowest = LV_MIN(lowest, v);
                highest = LV_MAX(highest, v);
            }
        }
    }
    if (lowest > highest) {
        lowest = -5900;
        highest = -3100;
    }
    int32_t step = 0;
    do {
        step += TEN_DB;
        *low = floor_to(lowest - TEN_DB / 10, step);
        *high = -floor_to(-(highest + TEN_DB / 10), step);
    } while ((*high - *low) / step >= MAX_LINES);
    return step;
}

static void show_scale(int32_t low, int32_t high, int32_t step)
{
    const int lines = (int)((high - low) / step) + 1;
    lv_obj_t *back = two_curves ? charts[CURVE_PROFILE] : charts[CURVE_MEASURED];
    lv_chart_set_div_line_count(back, (uint32_t)lines, 0);
    for (int i = 0; i < CURVE_COUNT; i++) {
        if (charts[i] != NULL) {
            lv_chart_set_axis_range(charts[i], LV_CHART_AXIS_PRIMARY_Y, low, high);
        }
    }
    for (int i = 0; i < MAX_LINES; i++) {
        char text[TEXT_SIZE] = "";
        if (i < lines) {
            format_number(text, (high - i * step) / 100, 0);
            const int32_t height = area.h - TOP - BOTTOM;
            lv_obj_set_y(y_labels[i], area.y + TOP + height * i / (lines - 1) - 10);
        }
        set_text(y_labels[i], text);
    }
}

void graph_refresh(void)
{
    int32_t low, high;
    const int32_t step = find_scale(&low, &high);
    if (low != shown_low || high != shown_high) {
        shown_low = low;
        shown_high = high;
        show_scale(low, high, step);
    }
    for (int i = 0; i < CURVE_COUNT; i++) {
        if (charts[i] != NULL) {
            lv_chart_refresh(charts[i]);
        }
    }
}
