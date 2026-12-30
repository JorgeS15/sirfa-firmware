#include "measure.h"

#include <string.h>

#include "clock.h"
#include "gpio.h"
#include "power_switch.h"
#include "reader_hal.h"
#include "sirfa/console.h"
#include "storage.h"
#include "ui.h"
#include "usb_serial.h"

#define MIN_PAUSE_US 50U
#define MAX_PAUSE_US 60000U
#define INTERRUPT_PRIORITY 15U /* the lowest: USB and the HAL tick go first */

#define AUTOSAVE_CHECK_US 100000U
#define AUTOSAVE_CHECKS 20U /* 2 s without another change */

static sirfa_hal_t hal;
static sirfa_store_t store;
static reader_t reader;
static console_t console;
static volatile uint32_t count;

/* ---- Settings ----
 * They are saved by themselves 2 s after the last change, and never in the middle of a
 * measurement: erasing the sector takes up to 0.4 s. */

static uint8_t saved[SETTINGS_PACKED_SIZE];
static uint8_t latest[SETTINGS_PACKED_SIZE];
static uint32_t checked_at;
static unsigned stable;

static void save_if_changed(const uint8_t now[SETTINGS_PACKED_SIZE])
{
    if (memcmp(now, saved, sizeof saved) != 0 && storage_save_settings(&reader.settings)) {
        memcpy(saved, now, sizeof saved);
    }
}

static void autosave(void)
{
    uint8_t now[SETTINGS_PACKED_SIZE];
    if (clock_us() - checked_at < AUTOSAVE_CHECK_US) {
        return;
    }
    checked_at = clock_us();
    settings_pack(&reader.settings, 0, now);
    stable = (memcmp(now, latest, sizeof now) == 0) ? stable + 1U : 0U;
    memcpy(latest, now, sizeof latest);
    if (stable >= AUTOSAVE_CHECKS && reader.task == TASK_NONE) {
        save_if_changed(now);
        stable = 0; /* after a failure, tries again in 2 s */
    }
}

/* ---- ON/OFF switch ---- */

/* With the switch off, the reader stops, the RF chain turns off in its own time and
 * the settings are saved. Only then does the MCU release its supply. */
static void poll_switch(void)
{
    static bool released;
    if (!power_switch_is_off()) {
        released = false;
        return;
    }
    reader_rf_off(&reader);
    if (!released && rf_chain_is_discharged(&reader.chain)) {
        uint8_t now[SETTINGS_PACKED_SIZE];
        settings_pack(&reader.settings, 0, now);
        save_if_changed(now);
        released = true;
        power_switch_release();
    }
}

/* ---- Interrupt ---- */

static bool write_line(void *user, const char *text, size_t length)
{
    (void)user;
    return usb_serial_write(text, length);
}

/* The console sends each point to the PC, and the screen draws it. */
static sweep_point_fn console_take_point;

static void take_point(void *user, uint32_t index, const sweep_point_t *point)
{
    console_take_point(user, index, point);
    ui_take_point(index, point);
}

static void poll(void)
{
    char character;
    reader_hal_poll();
    usb_serial_poll();
    while (console_can_receive(&console) && usb_serial_read(&character)) {
        console_receive(&console, character);
    }
    poll_switch();
    console_poll(&console);
    autosave();
    count++;
}

/* After each turn the timer waits as long as the turn took, so the main loop always
 * has at least half of the CPU. */
void TIM6_DAC_IRQHandler(void)
{
    const uint32_t start = clock_us();
    TIM6->SR = 0;
    poll();
    uint32_t pause = clock_us() - start;
    pause = (pause < MIN_PAUSE_US) ? MIN_PAUSE_US : (pause > MAX_PAUSE_US) ? MAX_PAUSE_US : pause;
    TIM6->ARR = pause;
    TIM6->CR1 |= TIM_CR1_CEN;
}

/* One pulse at a time, in microseconds. */
static void timer_init(void)
{
    __HAL_RCC_TIM6_CLK_ENABLE();
    TIM6->PSC = 2U * HAL_RCC_GetPCLK1Freq() / 1000000U - 1U;
    TIM6->ARR = MIN_PAUSE_US;
    TIM6->CR1 = TIM_CR1_OPM | TIM_CR1_URS;
    TIM6->EGR = TIM_EGR_UG; /* loads PSC */
    TIM6->SR = 0;
    TIM6->DIER = TIM_DIER_UIE;
    NVIC_SetPriority(TIM6_DAC_IRQn, INTERRUPT_PRIORITY);
    NVIC_EnableIRQ(TIM6_DAC_IRQn);
    TIM6->CR1 |= TIM_CR1_CEN;
}

/* ---- */

void measure_init(void)
{
    const uint32_t id[3] = {HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2()};
    _Static_assert(sizeof id == PROFILE_READER_SIZE, "the ID of the reader is the one of the MCU");

    reader_hal_init(&hal);
    storage_init(&store);
    const settings_t settings = storage_load_settings();
    settings_pack(&settings, 0, saved);
    memcpy(latest, saved, sizeof latest);

    reader_init(&reader, &hal, &store, &settings, (const uint8_t *)id);
    console_init(&console, &reader, SIRFA_VERSION, false, write_line, NULL);
    console_take_point = reader.on_point;
    reader.on_point = take_point;
    usb_serial_init();
    timer_init();
}

void measure_lock(void)
{
    NVIC_DisableIRQ(TIM6_DAC_IRQn); /* the CMSIS function waits until it is done */
}

void measure_unlock(void)
{
    NVIC_EnableIRQ(TIM6_DAC_IRQn);
}

reader_t *measure_reader(void)
{
    return &reader;
}

uint32_t measure_count(void)
{
    return count;
}
