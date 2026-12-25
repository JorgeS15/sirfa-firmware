/* Runs the reader on the simulated hardware, from the command line. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "sim_reader.h"
#include "sim_store.h"
#include "sirfa/console.h"

static sim_reader_t sim;
static sirfa_hal_t hal;
static sim_store_t memory;
static sirfa_store_t store;
static reader_t reader;
static console_t console;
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

/* ---- serve: the serial protocol on stdin and stdout ---- */

static pthread_mutex_t input_lock = PTHREAD_MUTEX_INITIALIZER;
static char input[4096];
static size_t input_head, input_tail;
static bool input_ended;

static void pause_ms(long ms)
{
    const struct timespec time = {0, ms * 1000000L};
    nanosleep(&time, NULL);
}

/* Reading stdin blocks, so it has its own thread. */
static void *read_input(void *unused)
{
    (void)unused;
    for (int ch = getchar(); ch != EOF; ch = getchar()) {
        pthread_mutex_lock(&input_lock);
        while (input_head - input_tail == sizeof input) {
            pthread_mutex_unlock(&input_lock);
            pause_ms(1);
            pthread_mutex_lock(&input_lock);
        }
        input[input_head++ % sizeof input] = (char)ch;
        pthread_mutex_unlock(&input_lock);
    }
    pthread_mutex_lock(&input_lock);
    input_ended = true;
    pthread_mutex_unlock(&input_lock);
    return NULL;
}

static bool write_line(void *user, const char *text, size_t length)
{
    (void)user;
    if (fwrite(text, 1, length, stdout) != length || fflush(stdout) != 0) {
        exit(1); /* the PC application has closed */
    }
    return true;
}

static double wall_seconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec / 1e9;
}

/* Ends when stdin closes and there is nothing left to do. */
static int serve(void)
{
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY); /* lines end in \n, as on the board */
#endif
    pthread_t thread;
    if (pthread_create(&thread, NULL, read_input, NULL) != 0) {
        return 1;
    }
    double last = wall_seconds();
    double budget_us = 0.0;
    for (;;) {
        pthread_mutex_lock(&input_lock);
        while (input_tail != input_head && console_can_receive(&console)) {
            console_receive(&console, input[input_tail++ % sizeof input]);
        }
        const bool finished = input_ended && input_tail == input_head;
        pthread_mutex_unlock(&input_lock);

        /* The simulated clock follows the real one. */
        const double now = wall_seconds();
        budget_us += (now - last) * 1e6;
        last = now;
        while (budget_us > 0.0) {
            const uint32_t before = sim.time_us;
            console_poll(&console);
            sim.time_us += 20U; /* the rest of the main loop */
            budget_us -= (double)(sim.time_us - before);
        }
        if (finished && console_can_receive(&console) && console.listing == LIST_NONE &&
            reader.chain.state != RF_POWERING &&
            (reader.task == TASK_NONE || reader.task == TASK_TONE)) {
            return 0;
        }
        pause_ms(1);
    }
}

int main(int argc, char **argv)
{
    const settings_t settings = settings_default();
    const uint8_t id[PROFILE_READER_SIZE] = {0};
    const bool sweep = argc == 5 && strcmp(argv[1], "sweep") == 0;
    const bool verify = argc == 4 && strcmp(argv[1], "verify") == 0;
    const bool serving = (argc == 2 || argc == 3) && strcmp(argv[1], "serve") == 0;
    if (!sweep && !verify && !serving) {
        printf("sirfa-sim %s, simulated SIRFA reader\n"
               "  sirfa-sim sweep START STOP STEP   sweep of tag 1 in MHz, as CSV\n"
               "  sirfa-sim verify TAG_A TAG_B      registers tag A and verifies tag B\n"
               "  sirfa-sim serve [TAG]             serial protocol on stdin and stdout\n",
               SIRFA_VERSION);
        return argc == 1 ? 0 : 1;
    }

    sim_init(&sim, &hal);
    sim_store_init(&memory, &store);
    reader_init(&reader, &hal, &store, &settings, id);
    if (serving) {
        if (argc == 3) {
            sim.tag = sim_make_tag((uint32_t)strtoul(argv[2], NULL, 10));
        }
        console_init(&console, &reader, SIRFA_VERSION, true, write_line, NULL);
        return serve();
    }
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
