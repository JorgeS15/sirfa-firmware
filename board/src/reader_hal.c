#include "reader_hal.h"

#include "analog.h"
#include "clock.h"
#include "expander.h"
#include "gpio.h"
#include "supply.h"
#include "synth_bus.h"

/* ---- Supplies ---- */

#define BOOST_SYNC_HZ 1000000U

/* TIM3 channel 3 at 1 MHz, half of the time high. The boost runs at 0.89 MHz without
 * it, so the clock can start before the boost. */
static void boost_sync_init(void)
{
    __HAL_RCC_TIM3_CLK_ENABLE();
    const uint32_t period = 2U * HAL_RCC_GetPCLK1Freq() / BOOST_SYNC_HZ;
    TIM3->PSC = 0;
    TIM3->ARR = period - 1U;
    TIM3->CCR3 = period / 2U;
    TIM3->CCMR2 = (6U << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE; /* PWM mode 1 */
    TIM3->CCER = TIM_CCER_CC3E;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
    gpio_alternate(PIN_BOOST_SYNC, GPIO_AF2_TIM3, GPIO_SPEED_FREQ_LOW);
}

static bool hal_supply_ok(void *ctx)
{
    (void)ctx;
    return supply_ok();
}

static void hal_rail_enable(void *ctx, sirfa_rail_t rail, bool on)
{
    static const uint16_t lines[SIRFA_RAIL_COUNT] = {
        [SIRFA_RAIL_LDO1] = EXP_LDO1_EN, [SIRFA_RAIL_LDO2] = EXP_LDO2_EN,
        [SIRFA_RAIL_LDO3] = EXP_LDO3_EN, [SIRFA_RAIL_LDO4] = EXP_LDO4_EN,
        [SIRFA_RAIL_LDO5] = EXP_LDO5_EN, [SIRFA_RAIL_LDO6] = EXP_LDO6_EN,
        [SIRFA_RAIL_CPI] = EXP_CPI_EN,
    };
    (void)ctx;
    switch (rail) {
    case SIRFA_RAIL_BUCK:
        gpio_write(PIN_BUCK_EN, on);
        break;
    case SIRFA_RAIL_BOOST:
        gpio_write(PIN_BOOST_EN, on);
        break;
    default:
        expander_write(lines[rail], on);
        break;
    }
}

static bool hal_rail_good(void *ctx, sirfa_rail_t rail)
{
    (void)ctx;
    switch (rail) {
    case SIRFA_RAIL_BUCK:
        return gpio_read(PIN_BUCK_PG);
    case SIRFA_RAIL_LDO1:
    case SIRFA_RAIL_LDO2:
    case SIRFA_RAIL_LDO3:
    case SIRFA_RAIL_LDO4:
    case SIRFA_RAIL_LDO5:
    case SIRFA_RAIL_LDO6:
        return (expander_inputs() & (EXP_LDO1_PG << (rail - SIRFA_RAIL_LDO1))) != 0U;
    default:
        return false; /* BOOST and CPI have no such line */
    }
}

static void hal_detectors_enable(void *ctx, bool on)
{
    (void)ctx;
    expander_write(EXP_DET_TXC_EN | EXP_DET_TXI_EN | EXP_DET_RX_EN, on);
}

/* ---- Synthesizer ---- */

static void hal_synth_enable(void *ctx, bool on)
{
    (void)ctx;
    synth_enable(on);
}

static void hal_synth_write(void *ctx, uint16_t reg, uint8_t value)
{
    (void)ctx;
    synth_write(reg, value);
}

static uint8_t hal_synth_read(void *ctx, uint16_t reg)
{
    (void)ctx;
    return synth_read(reg);
}

static bool hal_synth_locked(void *ctx)
{
    (void)ctx;
    return synth_locked();
}

/* ---- Attenuators, filter and detectors ---- */

/* The six lines change at the same instant: BSRR sets some and clears the others. */
static void write_lines(GPIO_TypeDef *port, unsigned shift, uint8_t lines)
{
    const uint32_t high = lines & 0x3FU;
    port->BSRR = (high << shift) | ((~high & 0x3FU) << (shift + 16U));
}

static void hal_tx_att(void *ctx, uint8_t lines)
{
    (void)ctx;
    write_lines(TX_ATT_PORT, TX_ATT_SHIFT, lines);
}

static void hal_rx_att(void *ctx, uint8_t lines)
{
    (void)ctx;
    write_lines(RX_ATT_PORT, RX_ATT_SHIFT, lines);
}

static void hal_filter(void *ctx, bool level)
{
    (void)ctx;
    gpio_write(PIN_FILT_SEL, level);
}

static sirfa_detectors_t hal_read_detectors(void *ctx, uint16_t samples)
{
    const analog_detectors_t v = analog_read_detectors(samples);
    (void)ctx;
    return (sirfa_detectors_t){.rx_v = v.rx_v, .txc_v = v.txc_v, .txi_v = v.txi_v};
}

static uint32_t hal_now_us(void *ctx)
{
    (void)ctx;
    return clock_us();
}

/* ---- */

void reader_hal_init(sirfa_hal_t *hal)
{
    gpio_output(PIN_BUCK_EN, false);
    gpio_output(PIN_BOOST_EN, false);
    gpio_input(PIN_BUCK_PG);
    synth_bus_init();
    gpio_output(TX_ATT_PORT, 0x3FU << TX_ATT_SHIFT, false);
    gpio_output(RX_ATT_PORT, 0x3FU << RX_ATT_SHIFT, false);
    gpio_output(PIN_FILT_SEL, false);
    /* If it does not answer, no regulator reports power-good and the RF chain
     * stops with that fault. */
    (void)expander_init();
    boost_sync_init();
    analog_init();
    supply_init();

    *hal = (sirfa_hal_t){
        .now_us = hal_now_us,
        .supply_ok = hal_supply_ok,
        .rail_enable = hal_rail_enable,
        .rail_good = hal_rail_good,
        .detectors_enable = hal_detectors_enable,
        .synth_enable = hal_synth_enable,
        .synth_write = hal_synth_write,
        .synth_read = hal_synth_read,
        .synth_locked = hal_synth_locked,
        .tx_att_lines = hal_tx_att,
        .rx_att_lines = hal_rx_att,
        .filter_line = hal_filter,
        .sample_ns = ANALOG_SAMPLE_NS,
        .read_detectors = hal_read_detectors,
    };
}

void reader_hal_poll(void)
{
    supply_poll();
}
