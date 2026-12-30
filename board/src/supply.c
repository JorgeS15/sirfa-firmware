#include "supply.h"

#include "analog.h"
#include "clock.h"
#include "gpio.h"

#define POLL_US 10000U
#define STABLE_READINGS 5U    /* 50 ms with the same source before using it */
#define JACK_LOST_US 500000U  /* the RF chain stays off while the input changes over */

/* Voltage of the CC line, from the notes of the USB sheet. */
#define CC_1A5_V 0.66f
#define CC_3A_V 1.23f

typedef enum { SOURCE_500MA, SOURCE_1A5, SOURCE_3A } source_t;

static source_t usb_source; /* in use */
static source_t candidate;
static unsigned stable;
static uint32_t polled_at;
static uint32_t jack_lost_at;
static bool jack;
static bool changing_over;

/* A line that is not used stays as an input, or it would change the voltage. */
static void set_limit(source_t source)
{
    gpio_input(PIN_ILIM_1A5);
    gpio_input(PIN_ILIM_3A);
    if (source == SOURCE_1A5) {
        gpio_output(PIN_ILIM_1A5, true);
    } else if (source == SOURCE_3A) {
        gpio_output(PIN_ILIM_3A, true);
    }
}

/* Only one of the CC lines is connected, depending on the side of the plug. */
static source_t read_source(void)
{
    const analog_usb_t usb = analog_read_usb();
    const float cc = (usb.cc1_v > usb.cc2_v) ? usb.cc1_v : usb.cc2_v;
    return (cc > CC_3A_V) ? SOURCE_3A : (cc > CC_1A5_V) ? SOURCE_1A5 : SOURCE_500MA;
}

void supply_init(void)
{
    gpio_input(PIN_JACK_DET_N);
    gpio_input(PIN_CHG_INOK);
    gpio_input(PIN_CHG_STAT);
    usb_source = SOURCE_500MA;
    candidate = SOURCE_500MA;
    set_limit(usb_source);
    jack = !gpio_read(PIN_JACK_DET_N);
    polled_at = clock_us();
}

void supply_poll(void)
{
    const uint32_t now = clock_us();
    const bool jack_now = !gpio_read(PIN_JACK_DET_N);
    if (jack && !jack_now) {
        jack_lost_at = now;
        changing_over = true;
    }
    jack = jack_now;
    if (changing_over && now - jack_lost_at >= JACK_LOST_US) {
        changing_over = false;
    }

    if (now - polled_at < POLL_US) {
        return;
    }
    polled_at = now;
    const source_t source = read_source();
    if (source < usb_source) {
        /* A smaller source counts at once. */
        usb_source = source;
        set_limit(source);
    }
    stable = (source == candidate) ? stable + 1U : 0U;
    candidate = source;
    if (stable >= STABLE_READINGS && source != usb_source) {
        usb_source = source;
        set_limit(source);
    }
}

bool supply_ok(void)
{
    return jack || (usb_source == SOURCE_3A && !changing_over);
}
