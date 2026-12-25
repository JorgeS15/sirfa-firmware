/* Reset sequence: datasheet of the GT911, page 10. Registers: GT911 Programming Guide,
 * Rev. 10. */
#include "touch.h"

#include "clock.h"
#include "gpio.h"
#include "i2c_bus.h"

/* TP_INT low during the reset chooses this address. */
#define ADDRESS 0x5DU
#define RESET_US 10000U /* 100 us at least */
#define START_US 55000U /* 5 ms with the address, and 50 ms more */

#define REG_STATUS 0x814EU /* followed by the first point */
#define STATUS_READY 0x80U
#define STATUS_POINTS 0x0FU

#define POLL_US 10000U
#define RETRY_US 1000000U /* when it does not answer */

typedef enum { STEP_RESET, STEP_START, STEP_RELEASE_INT, STEP_READ } step_t;

static struct {
    step_t step;
    uint32_t last_us;
    uint32_t wait_us; /* until the next step */
    int32_t x;
    int32_t y;
    bool pressed;
} touch;

static void wait(uint32_t time_us, step_t next)
{
    touch.wait_us = time_us;
    touch.step = next;
}

static void read_panel(void)
{
    /* Status, track number and the position of the first finger, low bytes first. */
    uint8_t data[6];
    if (!i2c_bus_read(ADDRESS, REG_STATUS, true, data, sizeof data)) {
        touch.pressed = false;
        wait(RETRY_US, STEP_RESET);
        return;
    }
    wait(POLL_US, STEP_READ);
    if ((data[0] & STATUS_READY) == 0U) {
        return; /* nothing new */
    }
    touch.pressed = (data[0] & STATUS_POINTS) != 0U;
    if (touch.pressed) {
        touch.x = data[2] | (data[3] << 8);
        touch.y = data[4] | (data[5] << 8);
    }
    const uint8_t taken = 0;
    (void)i2c_bus_write(ADDRESS, REG_STATUS, true, &taken, 1);
}

void touch_poll(void)
{
    if (clock_us() - touch.last_us < touch.wait_us) {
        return;
    }
    touch.last_us = clock_us();
    switch (touch.step) {
    case STEP_RESET:
        gpio_output(PIN_TP_RST, false);
        gpio_output(PIN_TP_INT, false);
        wait(RESET_US, STEP_START);
        break;
    case STEP_START:
        gpio_write(PIN_TP_RST, true);
        wait(START_US, STEP_RELEASE_INT);
        break;
    case STEP_RELEASE_INT:
        gpio_input(PIN_TP_INT);
        wait(POLL_US, STEP_READ);
        break;
    case STEP_READ:
        read_panel();
        break;
    }
}

bool touch_read(int32_t *x, int32_t *y)
{
    *x = touch.x;
    *y = touch.y;
    return touch.pressed;
}
