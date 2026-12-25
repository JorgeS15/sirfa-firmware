/* Runs the reader on the simulated hardware, from the command line. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sim_reader.h"
#include "sirfa/reader.h"

static sim_reader_t sim;
static sirfa_hal_t hal;
static reader_t reader;
static profile_t stored;

static void print_point(void *user, uint32_t index, const sweep_point_t *p)
{
    (void)user;
    (void)index;
    printf("%.3f,%.2f,%.2f,%.2f,%.2f,%u,%u,%u\n", (double)p->freq_hz / 1e6, (double)p->tx_dbm,
           (double)p->reflected_dbm, (double)p->rx_dbm, (double)p->response_db, p->tx_code,
           p->rx_code, p->flags);
}

static reader_result_t run(sirfa_status_t status)
{
    if (status != SIRFA_OK) {
        fprintf(stderr, "refused: error %d\n", (int)status);
        exit(1);
    }
    while (reader_poll(&reader)) {
    }
    return reader.result;
}

int main(int argc, char **argv)
{
    const settings_t settings = settings_default();
    const uint8_t id[PROFILE_READER_SIZE] = {0};
    const bool sweep = argc == 5 && strcmp(argv[1], "sweep") == 0;
    const bool verify = argc == 4 && strcmp(argv[1], "verify") == 0;
    if (!sweep && !verify) {
        printf("sirfa-sim %s, simulated SIRFA reader\n"
               "  sirfa-sim sweep START STOP STEP   sweep of tag 1 in MHz, as CSV\n"
               "  sirfa-sim verify TAG_A TAG_B      registers tag A and verifies tag B\n",
               SIRFA_VERSION);
        return argc == 1 ? 0 : 1;
    }

    sim_init(&sim, &hal);
    reader_init(&reader, &hal, &settings, id);
    reader_rf_on(&reader);
    while (reader.chain.state == RF_POWERING) {
        reader_poll(&reader);
    }

    if (sweep) {
        const sirfa_range_t range = {strtoull(argv[2], NULL, 10) * SIRFA_MHZ,
                                     strtoull(argv[3], NULL, 10) * SIRFA_MHZ,
                                     strtoull(argv[4], NULL, 10) * SIRFA_MHZ};
        reader.on_point = print_point;
        printf("freq_mhz,tx_dbm,reflected_dbm,rx_dbm,response_db,tx_code,rx_code,flags\n");
        run(reader_sweep(&reader, SIRFA_OUT_TX, &range, 0));
        return 0;
    }

    sim.tag = sim_make_tag((uint32_t)strtoul(argv[2], NULL, 10));
    if (run(reader_register(&reader, "Tag A")) != RESULT_DONE) {
        fprintf(stderr, "registration failed\n");
        return 1;
    }
    stored = reader.measured;
    sim.tag = sim_make_tag((uint32_t)strtoul(argv[3], NULL, 10));
    const reader_result_t result = run(reader_verify(&reader, &stored));
    printf("NCC %.4f over %zu points: %s\n", (double)reader.score, reader.compared,
           result == RESULT_PASS ? "PASS" : result == RESULT_FAIL ? "FAIL" : "NO DATA");
    return 0;
}
