/* The simulated reader with the screen of the firmware, as functions for the web page. */
#include <string.h>

#include "lvgl.h"
#include "sim_reader.h"
#include "sim_store.h"
#include "ui.h"

#define API(name) __attribute__((export_name(#name))) name

#define SLOTS 60U /* the page has little memory */
#define STRIP_LINES 48U

static sim_reader_t sim;
static sirfa_hal_t hal;
static sim_store_t memory;
static sirfa_store_t store;
static reader_t reader;

static uint8_t image[UI_HEIGHT][UI_WIDTH][4]; /* RGBA, for the canvas */
static uint32_t milliseconds;                 /* of the page, whatever the speed */
static lv_point_t finger;
static bool pressed;

static void take_point(void *user, uint32_t index, const sweep_point_t *point)
{
    (void)user;
    ui_take_point(index, point);
}

static uint32_t tick(void)
{
    return milliseconds;
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    const uint16_t *pixel = (const uint16_t *)(const void *)data;
    for (int32_t y = area->y1; y <= area->y2; y++) {
        for (int32_t x = area->x1; x <= area->x2; x++) {
            const uint32_t red = *pixel >> 11, green = (*pixel >> 5) & 63U, blue = *pixel & 31U;
            image[y][x][0] = (uint8_t)(red << 3 | red >> 2);
            image[y][x][1] = (uint8_t)(green << 2 | green >> 4);
            image[y][x][2] = (uint8_t)(blue << 3 | blue >> 2);
            image[y][x][3] = 255;
            pixel++;
        }
    }
    lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *device, lv_indev_data_t *data)
{
    (void)device;
    data->point = finger;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* Runs the measurement for a time of the simulated clock. */
static void run(double time_us)
{
    while (time_us > 0.0) {
        const uint32_t before = sim.time_us;
        (void)reader_poll(&reader);
        sim.time_us += 20U; /* the rest of the main loop */
        time_us -= (double)(sim.time_us - before);
    }
}

/* Two profiles to start with, measured like any other. */
static void register_examples(void)
{
    (void)reader_rf_on(&reader);
    run(300e3);
    for (uint32_t tag = 1; tag <= 2U; tag++) {
        char name[] = "Tag A";
        name[4] = (char)('A' + tag - 1U);
        sim.tag = sim_make_tag(tag);
        (void)reader_register(&reader, name);
        run(4.5e6);
    }
    reader_rf_off(&reader);
    reader.result = RESULT_NONE;
    sim.tag = sim_make_tag(1);
}

static void screen_init(void)
{
    static uint16_t strip[STRIP_LINES * UI_WIDTH];
    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(UI_WIDTH, UI_HEIGHT);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, strip, NULL, sizeof strip, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *device = lv_indev_create();
    lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(device, read_touch);
    ui_init(&reader);
}

void API(web_init)(void)
{
    static const uint8_t id[PROFILE_READER_SIZE] = {1};
    const settings_t settings = settings_default();
    sim_init(&sim, &hal);
    sim_store_init(&memory, &store);
    store.slots = SLOTS;
    reader_init(&reader, &hal, &store, &settings, id);
    register_examples();
    reader.on_point = take_point;
    screen_init();
}

/* One turn of the main loop. The reader can run faster than the screen. */
void API(web_run)(double time_ms, double speed)
{
    run(time_ms * 1000.0 * speed);
    milliseconds += (uint32_t)time_ms;
    ui_poll();
    lv_timer_handler();
}

uint8_t *API(web_image)(void) { return image[0][0]; }

/* In percent. */
int API(web_brightness)(void) { return reader.settings.brightness_pct; }

void API(web_touch)(int x, int y, int down)
{
    finger = (lv_point_t){x, y};
    pressed = down != 0;
}

/* ---- What is outside the screen ---- */

/* 0 = nothing between the antennas. */
void API(web_tag)(uint32_t tag)
{
    sim.tag = sim_make_tag(tag);
    if (tag == 0U) {
        memset(sim.tag.depth_db, 0, sizeof sim.tag.depth_db);
    }
}

void API(web_supply)(int on) { sim.supply = on != 0; }
void API(web_break_lock)(int on) { sim.never_lock = on != 0; }
