/* Sweep engine: one frequency at a time, without blocking. Call sweep_poll()
 * from the main loop; the display and USB run while the PLL locks. */
#ifndef SIRFA_SWEEP_H
#define SIRFA_SWEEP_H

#include "sirfa/adf4371.h"
#include "sirfa/hal.h"

/* Result flags of a point. */
#define POINT_VALID 0x01U    /* the PLL locked and the levels were read */
#define POINT_NO_LOCK 0x02U  /* no lock after two attempts */
#define POINT_TX_LEVEL 0x04U /* TX level outside the window of the AGC */
#define POINT_RX_LEVEL 0x08U /* RX level outside the window of the AGC */
#define POINT_RANGE 0x10U    /* a detector is outside its specified range */

typedef struct {
    uint64_t freq_hz;
    float tx_dbm;       /* TX antenna, from the coupled detector */
    float reflected_dbm; /* wave reflected by the TX antenna */
    float rx_dbm;       /* RX detector level plus the RX attenuation */
    float response_db;  /* rx_dbm - tx_dbm */
    uint8_t tx_code;
    uint8_t rx_code;
    uint8_t flags;
} sweep_point_t;

/* True if the response of the point can be stored or compared. */
static inline bool sweep_point_usable(const sweep_point_t *p)
{
    return (p->flags & (POINT_VALID | POINT_RANGE)) == POINT_VALID;
}

typedef struct {
    sirfa_output_t output;
    sirfa_range_t range;
    bool tx_agc;          /* false: tx_code stays fixed */
    bool rx_agc;          /* false: rx_code stays fixed */
    float tx_target_dbm;  /* level at the TX antenna */
    float rx_target_dbm;  /* level at the RX detector */
    uint8_t tx_code;
    uint8_t rx_code;
    uint16_t samples;     /* conversions averaged in each reading */
    uint32_t dwell_us;    /* time on each point of the outputs without detector */
    bool hold;            /* keep the output on after the last point */
} sweep_config_t;

typedef enum { SWEEP_IDLE, SWEEP_RUNNING, SWEEP_DONE } sweep_status_t;

typedef void (*sweep_point_fn)(void *user, uint32_t index, const sweep_point_t *point);

typedef struct {
    const sirfa_hal_t *hal;
    sweep_config_t cfg;
    sweep_point_fn on_point;
    void *user;
    sweep_status_t status;
    int phase;
    uint32_t index;
    uint32_t count;
    uint32_t t0;
    bool output_on;
    uint8_t attempts;
    uint8_t tx_tries;
    uint8_t rx_tries;
    uint8_t tx_code;
    uint8_t rx_code;
} sweep_t;

/* Number of points of a range, or 0 if the range is not valid. */
uint32_t sweep_point_count(sirfa_output_t output, const sirfa_range_t *range);

/* Typical time of a point, without the readings: calibration of the VCO, SPI and
 * level corrections. Measured in the simulated reader; to be measured on the board. */
#define SWEEP_POINT_US 3275U

/* Expected time of a number of sweeps. */
uint64_t sweep_time_us(const sirfa_hal_t *hal, const sweep_config_t *cfg, uint32_t sweeps);

void sweep_init(sweep_t *s, const sirfa_hal_t *hal);
sirfa_status_t sweep_start(sweep_t *s, const sweep_config_t *cfg, sweep_point_fn on_point,
                           void *user);
sweep_status_t sweep_poll(sweep_t *s);

/* Attenuators at maximum and every synthesizer output off. */
void sweep_stop(sweep_t *s);

#endif
