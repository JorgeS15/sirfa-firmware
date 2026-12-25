#include "screen.h"

#include "display.h"
#include "lvgl.h"
#include "measure.h"
#include "stm32h7xx_hal.h"
#include "touch.h"
#include "ui.h"

/* LVGL draws the screen in strips of this height. */
#define STRIP_LINES 40U

/* In the DTCM, the fastest memory. Only the CPU uses it. */
static uint16_t strip[STRIP_LINES * UI_WIDTH] __attribute__((section(".dtcm"), aligned(4)));

static uint8_t brightness; /* 0 until the first image is ready */

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    display_copy((uint32_t)area->x1, (uint32_t)area->y1, (uint32_t)area->x2, (uint32_t)area->y2,
                 (const uint16_t *)(const void *)pixels);
    lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *device, lv_indev_data_t *data)
{
    (void)device;
    const bool pressed = touch_read(&data->point.x, &data->point.y);
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void screen_init(void)
{
    display_init();

    lv_init();
    lv_tick_set_cb(HAL_GetTick);
    lv_display_t *display = lv_display_create(UI_WIDTH, UI_HEIGHT);
    lv_display_set_flush_cb(display, flush);
    lv_display_set_buffers(display, strip, NULL, sizeof strip, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *device = lv_indev_create();
    lv_indev_set_type(device, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(device, read_touch);

    measure_lock();
    ui_init(measure_reader());
    ui_poll();
    measure_unlock();
    lv_refr_now(display);
}

void screen_poll(void)
{
    measure_lock();
    touch_poll();
    ui_poll();
    const uint8_t wanted = measure_reader()->settings.brightness_pct;
    measure_unlock();

    if (wanted != brightness) {
        brightness = wanted;
        display_set_brightness(brightness);
    }
    lv_timer_handler(); /* draws: the measurement goes on meanwhile */
}
