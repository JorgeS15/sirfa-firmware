#include "sirfa/rf_chain.h"

#include "sirfa/adf4371.h"
#include "sirfa/attenuator.h"

#define RAIL_TIMEOUT_US 100000U
/* Rails without a power-good line. The next LDO of each one confirms it. */
#define BLIND_RAIL_US 5000U
#define LOCK_TIMEOUT_US 20000U

/* Supplies in the order they turn on. The synthesizer starts after LDO3 and the
 * amplifiers (LDO6) are the last ones, with the attenuators at maximum. */
static const sirfa_rail_t rails[] = {
    SIRFA_RAIL_BUCK, SIRFA_RAIL_BOOST, SIRFA_RAIL_LDO1, SIRFA_RAIL_LDO2, SIRFA_RAIL_LDO4,
    SIRFA_RAIL_LDO5, SIRFA_RAIL_CPI,   SIRFA_RAIL_LDO3, SIRFA_RAIL_LDO6,
};
#define RAIL_STEPS ((uint8_t)(sizeof rails / sizeof rails[0]))
#define STEP_SYNTH ((uint8_t)(RAIL_STEPS - 1U)) /* before LDO6 */
#define STEP_COUNT ((uint8_t)(RAIL_STEPS + 1U))

static bool has_power_good(sirfa_rail_t rail)
{
    return rail != SIRFA_RAIL_BOOST && rail != SIRFA_RAIL_CPI;
}

static sirfa_rail_t step_rail(uint8_t step)
{
    return rails[(step > STEP_SYNTH) ? step - 1U : step];
}

/* The synthesizer stops first, so that the signal ends at once. */
static void shut_down(rf_chain_t *c)
{
    const sirfa_hal_t *hal = c->hal;
    hal->synth_enable(hal->ctx, false);
    /* All lines low: maximum attenuation, and no voltage on inputs whose
     * supply is about to go off. */
    hal->tx_att_lines(hal->ctx, 0);
    hal->rx_att_lines(hal->ctx, 0);
    hal->filter_line(hal->ctx, false);
    hal->rail_enable(hal->ctx, SIRFA_RAIL_LDO6, false);
    hal->detectors_enable(hal->ctx, false);
    for (uint8_t i = RAIL_STEPS - 1U; i > 0U; i--) {
        hal->rail_enable(hal->ctx, rails[i - 1U], false);
    }
}

static void fail(rf_chain_t *c, rf_fault_t fault)
{
    shut_down(c);
    c->fault = fault;
    c->state = RF_FAULT;
}

void rf_chain_init(rf_chain_t *c, const sirfa_hal_t *hal, uint32_t idle_limit_ms)
{
    *c = (rf_chain_t){.hal = hal, .state = RF_OFF, .idle_limit_ms = idle_limit_ms};
    shut_down(c);
}

sirfa_status_t rf_chain_on(rf_chain_t *c)
{
    if (c->state != RF_OFF) {
        return SIRFA_ERR_STATE;
    }
    c->fault = RF_FAULT_NONE;
    c->step = 0;
    c->step_started = false;
    c->state = RF_POWERING;
    return SIRFA_OK;
}

void rf_chain_off(rf_chain_t *c)
{
    if (c->state != RF_FAULT) {
        shut_down(c);
        c->state = RF_OFF;
    }
}

static void next_step(rf_chain_t *c)
{
    c->step++;
    c->step_started = false;
    if (c->step == STEP_COUNT) {
        c->state = RF_READY;
        rf_chain_activity(c);
    }
}

static void synth_step(rf_chain_t *c, uint32_t now)
{
    const sirfa_hal_t *hal = c->hal;
    if (!c->step_started) {
        adf4371_plan_t plan;
        (void)adf4371_plan(SIRFA_OUT_TX, ADF4371_VCO_MIN_HZ, &plan);
        hal->synth_enable(hal->ctx, true);
        adf4371_init(hal);
        adf4371_tune(hal, &plan);
        c->step_started = true;
        c->t0 = hal->now_us(hal->ctx);
        return;
    }
    const uint32_t elapsed = now - c->t0;
    if (elapsed >= ADF4371_AUTOCAL_US && hal->synth_locked(hal->ctx)) {
        hal->detectors_enable(hal->ctx, true);
        next_step(c);
    } else if (elapsed >= LOCK_TIMEOUT_US) {
        fail(c, RF_FAULT_LOCK);
    }
}

static void rail_step(rf_chain_t *c, uint32_t now)
{
    const sirfa_hal_t *hal = c->hal;
    const sirfa_rail_t rail = step_rail(c->step);
    if (!c->step_started) {
        hal->rail_enable(hal->ctx, rail, true);
        c->step_started = true;
        c->t0 = now;
        return;
    }
    const uint32_t elapsed = now - c->t0;
    if (has_power_good(rail)) {
        if (hal->rail_good(hal->ctx, rail)) {
            next_step(c);
        } else if (elapsed >= RAIL_TIMEOUT_US) {
            c->fault_rail = rail;
            fail(c, RF_FAULT_RAIL);
        }
    } else if (elapsed >= BLIND_RAIL_US) {
        next_step(c);
    }
}

/* Every supply that finished its step must stay good. */
static bool rails_still_good(rf_chain_t *c)
{
    for (uint8_t step = 0; step < c->step; step++) {
        if (step == STEP_SYNTH) {
            continue;
        }
        const sirfa_rail_t rail = step_rail(step);
        if (has_power_good(rail) && !c->hal->rail_good(c->hal->ctx, rail)) {
            c->fault_rail = rail;
            return false;
        }
    }
    return true;
}

rf_state_t rf_chain_poll(rf_chain_t *c)
{
    if (c->state == RF_OFF || c->state == RF_FAULT) {
        return c->state;
    }
    if (!c->hal->supply_ok(c->hal->ctx)) {
        fail(c, RF_FAULT_SUPPLY);
        return c->state;
    }
    if (!rails_still_good(c)) {
        fail(c, RF_FAULT_RAIL);
        return c->state;
    }

    const uint32_t now = c->hal->now_us(c->hal->ctx);
    if (c->state == RF_POWERING) {
        if (c->step == STEP_SYNTH) {
            synth_step(c, now);
        } else {
            rail_step(c, now);
        }
    } else if (c->state == RF_READY && c->idle_limit_ms != 0U) {
        /* Added up in small parts, because now_us() wraps around at 71 min. */
        const uint32_t ms = (now - c->last_activity_us) / 1000U;
        c->idle_ms += ms;
        c->last_activity_us += ms * 1000U;
        if (c->idle_ms >= c->idle_limit_ms) {
            rf_chain_off(c);
        }
    }
    return c->state;
}

sirfa_status_t rf_chain_begin(rf_chain_t *c)
{
    if (c->state != RF_READY) {
        return SIRFA_ERR_STATE;
    }
    c->state = RF_EMITTING;
    return SIRFA_OK;
}

void rf_chain_end(rf_chain_t *c)
{
    if (c->state == RF_EMITTING) {
        c->state = RF_READY;
        rf_chain_activity(c);
    }
}

void rf_chain_activity(rf_chain_t *c)
{
    c->idle_ms = 0;
    c->last_activity_us = c->hal->now_us(c->hal->ctx);
}

void rf_chain_confirm_fault(rf_chain_t *c)
{
    if (c->state == RF_FAULT) {
        c->state = RF_OFF;
        c->fault = RF_FAULT_NONE;
    }
}
