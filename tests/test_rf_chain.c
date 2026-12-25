#include "check.h"
#include "sim_reader.h"
#include "sirfa/rf_chain.h"

static sim_reader_t sim;
static sirfa_hal_t hal;
static rf_chain_t chain;

static rf_state_t power_up(uint32_t idle_ms)
{
    rf_chain_init(&chain, &hal, idle_ms);
    CHECK_EQ(rf_chain_on(&chain), SIRFA_OK);
    for (int i = 0; i < 1000000 && chain.state == RF_POWERING; i++) {
        rf_chain_poll(&chain);
    }
    return chain.state;
}

static bool all_off(void)
{
    for (int i = 0; i < SIRFA_RAIL_COUNT; i++) {
        if (sim.rail[i]) {
            return false;
        }
    }
    return !sim.synth_on && !sim.detectors && sim.tx_lines == 0 && sim.rx_lines == 0 &&
           !sim.filter;
}

static void test_on_and_off(void)
{
    sim_init(&sim, &hal);
    CHECK_EQ(power_up(0), RF_READY);
    for (int i = 0; i < SIRFA_RAIL_COUNT; i++) {
        CHECK(sim.rail[i]);
    }
    CHECK(sim.synth_on && sim.detectors);
    for (int o = 0; o < SIRFA_OUT_COUNT; o++) {
        CHECK(sim_output_ghz(&sim, o) == 0.0); /* ready does not mean emitting */
    }
    CHECK_EQ(rf_chain_on(&chain), SIRFA_ERR_STATE);
    CHECK_EQ(rf_chain_begin(&chain), SIRFA_OK);
    CHECK_EQ(rf_chain_begin(&chain), SIRFA_ERR_STATE);
    rf_chain_end(&chain);
    CHECK_EQ(chain.state, RF_READY);
    rf_chain_off(&chain);
    CHECK_EQ(chain.state, RF_OFF);
    CHECK(all_off());
    CHECK_EQ(rf_chain_begin(&chain), SIRFA_ERR_STATE);
    CHECK_EQ(sim.violations, 0);
}

/* Each supply with power-good stops the sequence if it fails. */
static void test_broken_rails(void)
{
    for (int i = 0; i < SIRFA_RAIL_COUNT; i++) {
        if (i == SIRFA_RAIL_BOOST || i == SIRFA_RAIL_CPI) {
            continue;
        }
        sim_init(&sim, &hal);
        sim.rail_broken[i] = true;
        CHECK_EQ(power_up(0), RF_FAULT);
        CHECK_EQ(chain.fault, RF_FAULT_RAIL);
        CHECK_EQ(chain.fault_rail, i);
        CHECK(all_off());
        CHECK_EQ(sim.violations, 0);

        /* The fault stays until the user confirms it. */
        CHECK_EQ(rf_chain_on(&chain), SIRFA_ERR_STATE);
        rf_chain_off(&chain);
        CHECK_EQ(rf_chain_poll(&chain), RF_FAULT);
        rf_chain_confirm_fault(&chain);
        CHECK_EQ(chain.state, RF_OFF);
    }
}

/* The same faults with the chain already on. */
static void test_rails_lost_later(void)
{
    for (int i = 0; i < SIRFA_RAIL_COUNT; i++) {
        if (i == SIRFA_RAIL_BOOST || i == SIRFA_RAIL_CPI) {
            continue;
        }
        sim_init(&sim, &hal);
        CHECK_EQ(power_up(0), RF_READY);
        CHECK_EQ(rf_chain_begin(&chain), SIRFA_OK);
        sim.rail_broken[i] = true;
        CHECK_EQ(rf_chain_poll(&chain), RF_FAULT);
        CHECK_EQ(chain.fault_rail, i);
        CHECK(all_off());
        CHECK_EQ(sim.violations, 0);
    }
}

static void test_supply_and_lock(void)
{
    sim_init(&sim, &hal);
    sim.supply = false;
    CHECK_EQ(power_up(0), RF_FAULT);
    CHECK_EQ(chain.fault, RF_FAULT_SUPPLY);

    sim_init(&sim, &hal);
    CHECK_EQ(power_up(0), RF_READY);
    sim.supply = false; /* the jack was pulled out */
    CHECK_EQ(rf_chain_poll(&chain), RF_FAULT);
    CHECK(all_off());

    sim_init(&sim, &hal);
    sim.never_lock = true;
    CHECK_EQ(power_up(0), RF_FAULT);
    CHECK_EQ(chain.fault, RF_FAULT_LOCK);
    CHECK(all_off());
    CHECK_EQ(sim.violations, 0);
}

static void test_idle(void)
{
    sim_init(&sim, &hal);
    sim.time_us = UINT32_MAX - 30000U; /* the clock wraps around on the way */
    CHECK_EQ(power_up(120U * 60000U), RF_READY); /* 120 min, longer than the clock */
    for (int second = 0; second < 7100; second++) {
        sim.time_us += 1000000U;
        rf_chain_poll(&chain);
    }
    CHECK_EQ(chain.state, RF_READY);
    rf_chain_activity(&chain);
    for (int second = 0; second < 7100; second++) {
        sim.time_us += 1000000U;
        rf_chain_poll(&chain);
    }
    CHECK_EQ(chain.state, RF_READY);
    for (int second = 0; second < 200; second++) {
        sim.time_us += 1000000U;
        rf_chain_poll(&chain);
    }
    CHECK_EQ(chain.state, RF_OFF);
    CHECK(all_off());

    /* Emitting does not count as idle. */
    CHECK_EQ(power_up(1000), RF_READY);
    CHECK_EQ(rf_chain_begin(&chain), SIRFA_OK);
    for (int second = 0; second < 5; second++) {
        sim.time_us += 1000000U;
        rf_chain_poll(&chain);
    }
    CHECK_EQ(chain.state, RF_EMITTING);
    rf_chain_end(&chain);
    CHECK_EQ(rf_chain_poll(&chain), RF_READY);
}

int main(void)
{
    test_on_and_off();
    test_broken_rails();
    test_rails_lost_later();
    test_supply_and_lock();
    test_idle();
    return CHECK_RESULT();
}
