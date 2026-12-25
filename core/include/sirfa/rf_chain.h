/* Power sequence and states of the RF chain. */
#ifndef SIRFA_RF_CHAIN_H
#define SIRFA_RF_CHAIN_H

#include "sirfa/hal.h"

typedef enum {
    RF_OFF,
    RF_POWERING,
    RF_READY,    /* supplies on, outputs without signal */
    RF_EMITTING, /* a sweep or a tone is running */
    RF_FAULT     /* chain off, waiting for the user to confirm */
} rf_state_t;

typedef enum {
    RF_FAULT_NONE,
    RF_FAULT_SUPPLY, /* no jack and no USB-C source of 3 A */
    RF_FAULT_RAIL,   /* power-good missing; see fault_rail */
    RF_FAULT_LOCK    /* the synthesizer did not lock */
} rf_fault_t;

typedef struct {
    const sirfa_hal_t *hal;
    rf_state_t state;
    rf_fault_t fault;
    sirfa_rail_t fault_rail;
    uint8_t step;
    bool step_started;
    uint32_t t0;
    uint32_t last_activity_us;
    uint32_t idle_ms;
    uint32_t idle_limit_ms; /* 0 = never turns off by itself */
} rf_chain_t;

/* Leaves every supply off and the attenuators at maximum. */
void rf_chain_init(rf_chain_t *c, const sirfa_hal_t *hal, uint32_t idle_limit_ms);

sirfa_status_t rf_chain_on(rf_chain_t *c);
void rf_chain_off(rf_chain_t *c);

/* Checks the supplies, advances the power sequence and counts the idle time.
 * Call it from the main loop, at least once per second. */
rf_state_t rf_chain_poll(rf_chain_t *c);

/* READY to EMITTING and back. */
sirfa_status_t rf_chain_begin(rf_chain_t *c);
void rf_chain_end(rf_chain_t *c);

/* Restarts the idle time: the user touched the screen or sent a command. */
void rf_chain_activity(rf_chain_t *c);

/* The user confirmed the fault: FAULT to OFF. */
void rf_chain_confirm_fault(rf_chain_t *c);

#endif
