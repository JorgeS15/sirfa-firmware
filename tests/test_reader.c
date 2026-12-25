/* The whole reader on the simulated hardware. */
#include <string.h>

#include "check.h"
#include "sim_reader.h"
#include "sim_store.h"
#include "sirfa/attenuator.h"
#include "sirfa/reader.h"

static sim_reader_t sim;
static sirfa_hal_t hal;
static sim_store_t memory;
static sirfa_store_t store;
static reader_t reader;
static profile_t stored;
static const uint8_t reader_id[PROFILE_READER_SIZE] = {1, 2, 3};

static unsigned points, wrong_points, wrong_filter, low_attenuation_tunes;

/* Compares each result with the state of the simulated hardware. */
static void watch(void *user, uint32_t index, const sweep_point_t *p)
{
    (void)user;
    (void)index;
    points++;
    if (!sweep_point_usable(p)) {
        return;
    }
    const double f = (double)p->freq_hz / 1e9;
    if (fabs(sim_output_ghz(&sim, SIRFA_OUT_TX) - f) > 1e-10 ||
        fabs(sim_tx_dbm(&sim) - 13.0) > 0.5 || fabs((double)p->tx_dbm - sim_tx_dbm(&sim)) > 0.25 ||
        fabs((double)p->response_db - sim_path_db(&sim, f)) > 0.35) {
        wrong_points++;
    }
    if (sim.filter != (p->freq_hz <= 6000000000ULL)) {
        wrong_filter++;
    }
}

static void run(void)
{
    for (long i = 0; i < 100000000L && reader_poll(&reader); i++) {
        if (sim.vco_ghz > 0.0 && sim.time_us - sim.tuned_at < 3000U && sim.tx_lines != 0U) {
            low_attenuation_tunes++;
        }
    }
}

static void turn_on(void)
{
    const settings_t settings = settings_default();
    sim_init(&sim, &hal);
    sim_store_free(&memory);
    sim_store_init(&memory, &store);
    reader_init(&reader, &hal, &store, &settings, reader_id);
    reader.on_point = watch;
    points = wrong_points = wrong_filter = low_attenuation_tunes = 0;
    CHECK_EQ(reader_register(&reader, "early"), SIRFA_ERR_STATE);
    CHECK_EQ(reader_rf_on(&reader), SIRFA_OK);
    while (reader.chain.state == RF_POWERING) {
        reader_poll(&reader);
    }
    CHECK_EQ(reader.chain.state, RF_READY);
}

static void register_tag(void)
{
    CHECK_EQ(reader_register(&reader, "Tag A"), SIRFA_OK);
    CHECK_EQ(reader.chain.state, RF_EMITTING);
    run();
    CHECK_EQ(reader.result, RESULT_DONE);
    CHECK_EQ(store_load(&store, (uint32_t)reader.saved_slot, &stored), SIRFA_OK);
    CHECK(memcmp(&stored, &reader.measured, sizeof stored) == 0);
}

static void check_silent(void)
{
    for (int o = 0; o < SIRFA_OUT_COUNT; o++) {
        CHECK(sim_output_ghz(&sim, o) == 0.0);
    }
    CHECK_EQ(sim.tx_lines, 0);
    CHECK_EQ(sim.rx_lines, 0);
}

static void test_register_and_verify(void)
{
    turn_on();
    const uint32_t start = sim.time_us;
    register_tag();
    const double seconds = (sim.time_us - start) / 1e6;
    const double expected = (double)reader_register_time_us(&reader, &reader.settings) / 1e6;
    printf("register: %u points in %.2f s, expected %.2f s (simulated clock)\n", points, seconds,
           expected);
    CHECK_NEAR(seconds, expected, 0.02 * expected);
    CHECK_EQ(points, 3 * 401); /* three sweeps */
    CHECK_EQ(stored.sweeps, 3);
    CHECK_EQ(wrong_points, 0);
    CHECK_EQ(wrong_filter, 0);
    CHECK_EQ(low_attenuation_tunes, 0);
    CHECK_EQ(profile_valid_points(&stored), 401);
    CHECK_EQ(stored.range.stop_hz, 8000000000ULL);
    CHECK_EQ(reader.chain.state, RF_READY);
    check_silent();
    CHECK(!reader_profile_is_foreign(&reader, &stored));

    /* The same tag passes, even with other settings for Register. */
    settings_t s = reader.settings;
    s.register_range.step_hz = 100000000U;
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    CHECK_EQ(reader_verify(&reader, &reader.measured), SIRFA_ERR_ARG);
    CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_ERR_STATE);
    CHECK_EQ(reader_tone(&reader, SIRFA_OUT_TX, 5000000000ULL), SIRFA_ERR_STATE);
    run();
    CHECK_EQ(reader.compared, 401);
    CHECK_EQ(reader.result, RESULT_PASS);
    CHECK(reader.score > 0.99f);

    /* Other tags do not. */
    for (uint32_t seed = 2; seed < 6; seed++) {
        sim.tag = sim_make_tag(seed);
        CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
        run();
        CHECK_EQ(reader.result, RESULT_FAIL);
    }
    CHECK_EQ(sim.violations, 0);
}

static void test_missing_points(void)
{
    /* 5 % of the band without lock: those points are left out. */
    turn_on();
    register_tag();
    sim.no_lock_from_ghz = 5.0;
    sim.no_lock_to_ghz = 5.1901;
    CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
    const unsigned tunes = sim.tunes;
    run();
    CHECK_EQ(reader.compared, 381);
    CHECK_EQ(sim.tunes - tunes, 401 + 20); /* one more attempt on each */
    CHECK_EQ(reader.result, RESULT_PASS);

    /* 25 %: no verdict. */
    sim.no_lock_to_ghz = 6.0;
    CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
    run();
    CHECK_EQ(reader.result, RESULT_NO_DATA);

    /* The share of points is a setting, and so are the sweeps of Verify. */
    settings_t s = reader.settings;
    s.min_usable_pct = 70;
    s.verify_sweeps = 2;
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    points = 0;
    CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
    run();
    CHECK_EQ(points, 2 * 401);
    CHECK_EQ(reader.compared, 300);
    CHECK_EQ(reader.result, RESULT_PASS);
    CHECK_EQ(sim.violations, 0);
}

static void test_bad_levels(void)
{
    /* TX chain without gain: no point can be used. */
    turn_on();
    sim.tx_loss_db = 60.0;
    CHECK_EQ(reader_register(&reader, "weak"), SIRFA_OK);
    run();
    CHECK_EQ(reader.result, RESULT_NO_DATA);
    CHECK(reader.last_point.flags & POINT_TX_LEVEL);
    CHECK_EQ(reader.last_point.tx_code, 0);

    /* Too much loss between the antennas. */
    turn_on();
    sim.path_loss_db = 90.0;
    CHECK_EQ(reader_register(&reader, "no signal"), SIRFA_OK);
    run();
    CHECK_EQ(reader.result, RESULT_NO_DATA);
    CHECK(reader.last_point.flags & POINT_RX_LEVEL);

    /* Almost no loss: the RX attenuators take it. */
    turn_on();
    sim.path_loss_db = 0.0;
    register_tag();
    CHECK_EQ(wrong_points, 0);
    CHECK_EQ(sim.violations, 0);
}

static void test_stop_and_faults(void)
{
    turn_on();
    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    while (points < 10U) {
        reader_poll(&reader);
    }
    reader_stop(&reader);
    CHECK_EQ(reader.result, RESULT_STOPPED);
    CHECK_EQ(reader.chain.state, RF_READY);
    check_silent();
    CHECK(!reader_poll(&reader));
    CHECK_EQ(points, 10);

    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    while (points < 20U) {
        reader_poll(&reader);
    }
    sim.supply = false;
    CHECK(!reader_poll(&reader));
    CHECK_EQ(reader.result, RESULT_RF_FAULT);
    CHECK_EQ(reader.chain.state, RF_FAULT);
    check_silent();

    /* It works again after the user confirms. */
    sim.supply = true;
    rf_chain_confirm_fault(&reader.chain);
    CHECK_EQ(reader_rf_on(&reader), SIRFA_OK);
    while (reader.chain.state == RF_POWERING) {
        reader_poll(&reader);
    }
    register_tag();
    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    reader_poll(&reader);
    reader_rf_off(&reader);
    CHECK_EQ(reader.chain.state, RF_OFF);
    CHECK_EQ(reader.task, TASK_NONE);
    CHECK_EQ(sim.violations, 0);
}

static void poll_for_us(uint32_t us)
{
    const uint32_t start = sim.time_us;
    while (sim.time_us - start < us) {
        reader_poll(&reader);
    }
}

static void test_manual(void)
{
    turn_on();
    reader.on_point = NULL;
    static const struct {
        sirfa_output_t output;
        uint64_t hz;
    } tones[] = {
        {SIRFA_OUT_TX, 6500000000ULL},
        {SIRFA_OUT_RF8, 100000000ULL},
        {SIRFA_OUT_RF16, 11000000000ULL},
        {SIRFA_OUT_RF32, 28000000000ULL},
    };
    for (size_t i = 0; i < sizeof tones / sizeof tones[0]; i++) {
        CHECK_EQ(reader_tone(&reader, tones[i].output, tones[i].hz), SIRFA_OK);
        poll_for_us(100000);
        CHECK_EQ(reader.task, TASK_TONE);
        for (int o = 0; o < SIRFA_OUT_COUNT; o++) {
            CHECK_NEAR(sim_output_ghz(&sim, o),
                       o == (int)tones[i].output ? (double)tones[i].hz / 1e9 : 0.0, 1e-10);
        }
        if (tones[i].output == SIRFA_OUT_TX) {
            CHECK_NEAR(sim_tx_dbm(&sim), 13.0, 0.5);
        } else {
            CHECK_EQ(sim.tx_lines, 0);
        }
        reader_stop(&reader);
        check_silent();
    }

    /* A tone that loses its lock goes off. */
    CHECK_EQ(reader_tone(&reader, SIRFA_OUT_TX, 5000000000ULL), SIRFA_OK);
    poll_for_us(100000);
    sim.never_lock = true;
    CHECK(!reader_poll(&reader));
    CHECK_EQ(reader.result, RESULT_LOCK_LOST);
    check_silent();
    sim.never_lock = false;

    /* Linear sweep with 1 ms on each point. */
    points = 0;
    reader.on_point = watch;
    const sirfa_range_t range = {16000000000ULL, 17000000000ULL, 100000000ULL};
    const uint32_t start = sim.time_us;
    CHECK_EQ(reader_sweep(&reader, SIRFA_OUT_RF32, &range, 1000), SIRFA_OK);
    reader.on_point = NULL;
    run();
    CHECK_EQ(reader.points_done, 11);
    CHECK_EQ(reader.result, RESULT_DONE);
    CHECK(sim.time_us - start >= 11U * (3254U + 1000U));
    CHECK_NEAR(sim.time_us - start, 11U * (SWEEP_POINT_US + 1000U), 0.02 * 47000.0);
    check_silent();

    /* Values the screen must refuse. */
    CHECK_EQ(reader_tone(&reader, SIRFA_OUT_TX, 3000000000ULL), SIRFA_ERR_ARG);
    CHECK_EQ(reader_tone(&reader, SIRFA_OUT_RF32, 33000000000ULL), SIRFA_ERR_ARG);
    const sirfa_range_t fine = {4000000000ULL, 8000000000ULL, 1000000ULL};
    const sirfa_range_t zero = {4000000000ULL, 8000000000ULL, 0};
    const sirfa_range_t backwards = {8000000000ULL, 4000000000ULL, 10000000ULL};
    CHECK_EQ(reader_sweep(&reader, SIRFA_OUT_TX, &fine, 0), SIRFA_ERR_ARG);
    CHECK_EQ(reader_sweep(&reader, SIRFA_OUT_TX, &zero, 0), SIRFA_ERR_ARG);
    CHECK_EQ(reader_sweep(&reader, SIRFA_OUT_TX, &backwards, 0), SIRFA_ERR_ARG);
    CHECK_EQ(reader.chain.state, RF_READY);
    CHECK_EQ(sim.violations, 0);
}

static void test_memory(void)
{
    turn_on();
    memory.failing = true;
    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    run();
    CHECK_EQ(reader.result, RESULT_NOT_SAVED);
    memory.failing = false;

    register_tag();
}

/* The mean of the sweeps, with points that fail in some of them. */
static uint64_t bad_hz;
static unsigned bad_sweeps;

static void break_sweeps(void *user, uint32_t index, const sweep_point_t *p)
{
    (void)user;
    (void)index;
    /* Called at the end of each point: prepares the next one. */
    const bool next_is_bad = p->freq_hz + 10000000U == bad_hz && reader.sweep_number <= bad_sweeps;
    sim.no_lock_from_ghz = next_is_bad ? (double)bad_hz / 1e9 - 0.001 : 0.0;
    sim.no_lock_to_ghz = next_is_bad ? (double)bad_hz / 1e9 + 0.001 : 0.0;
}

static void test_average(void)
{
    static double noise[2];
    for (int k = 0; k < 2; k++) {
        turn_on();
        settings_t s = reader.settings;
        s.register_sweeps = (k == 0) ? 1 : SETTINGS_MAX_SWEEPS;
        s.register_samples = 1;
        CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
        sim.noise_v = 0.01;
        CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
        run();
        CHECK_EQ(points, 401U * s.register_sweeps);
        for (int i = 0; i < 401; i++) {
            const double error =
                reader.measured.response_cdb[i] / 100.0 - sim_path_db(&sim, 4.0 + 0.01 * i);
            noise[k] += error * error;
        }
        noise[k] = sqrt(noise[k] / 401.0);
    }
    printf("error with 1 sweep %.3f dB, with 10 sweeps %.3f dB\n", noise[0], noise[1]);
    CHECK(noise[1] < noise[0] / 2.0);

    turn_on();
    reader.on_point = break_sweeps;
    bad_hz = 5000000000ULL;
    bad_sweeps = 1; /* two good readings in three */
    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    run();
    CHECK_EQ(profile_valid_points(&reader.measured), 401);
    CHECK_EQ(reader.valid[100], 2);
    CHECK_NEAR(reader.measured.response_cdb[100] / 100.0, sim_path_db(&sim, 5.0), 0.35);
    bad_sweeps = 2;
    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    run();
    CHECK_EQ(profile_valid_points(&reader.measured), 400);
    CHECK_EQ(reader.measured.response_cdb[100], PROFILE_NO_DATA);

    /* STOP in the second sweep saves nothing. */
    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    while (reader.sweep_number < 2U) {
        reader_poll(&reader);
    }
    reader_stop(&reader);
    CHECK_EQ(reader.result, RESULT_STOPPED);
    CHECK_EQ(reader.saved_slot, -1);
    CHECK(!store_used(&store, 2));
}

/* Without AGC the attenuators stay where the user put them. */
static unsigned moved;

static void watch_fixed(void *user, uint32_t index, const sweep_point_t *p)
{
    (void)user;
    (void)index;
    const double f = (double)p->freq_hz / 1e9;
    if (sim.tx_lines != att_code_to_lines(14) || sim.rx_lines != att_code_to_lines(5) ||
        p->tx_code != 14U || p->rx_code != 5U || p->flags != POINT_VALID ||
        fabs((double)p->tx_dbm - sim_tx_dbm(&sim)) > 0.25 ||
        fabs((double)p->response_db - sim_path_db(&sim, f)) > 0.35) {
        moved++;
    }
}

static void test_without_agc(void)
{
    turn_on();
    register_tag();
    settings_t s = reader.settings;
    s.tx_agc = false;
    s.tx_att_db = 7.0f;
    s.rx_agc = false;
    s.rx_att_db = 5.0f;
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    reader.on_point = watch_fixed;
    CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
    run();
    CHECK_EQ(moved, 0);
    CHECK_EQ(reader.result, RESULT_PASS); /* the response does not depend on the level */
    check_silent();

    /* A profile made without the AGC is verified with it. */
    CHECK_EQ(reader_register(&reader, "Tag"), SIRFA_OK);
    run();
    CHECK_EQ(store_load(&store, (uint32_t)reader.saved_slot, &stored), SIRFA_OK);
    CHECK_EQ(stored.tx_target_cdbm, PROFILE_NO_DATA);
    CHECK_EQ(reader_apply_settings(&reader, &(settings_t){0}), SIRFA_ERR_ARG);
    s = settings_default();
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    reader.on_point = watch;
    wrong_points = 0;
    CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
    run();
    CHECK_EQ(wrong_points, 0);
    CHECK_EQ(reader.result, RESULT_PASS);

    /* Too much fixed attenuation: the detector is out of its range. */
    s.rx_agc = false;
    s.rx_att_db = 63.0f;
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    CHECK_EQ(reader_verify(&reader, &stored), SIRFA_OK);
    run();
    CHECK_EQ(reader.result, RESULT_NO_DATA);
    CHECK_EQ(sim.violations, 0);
}

static void add_profile(const char *name, uint32_t tag)
{
    sim.tag = sim_make_tag(tag);
    CHECK_EQ(reader_register(&reader, name), SIRFA_OK);
    run();
    CHECK_EQ(reader.result, RESULT_DONE);
}

static reader_result_t identify(uint32_t tag)
{
    sim.tag = sim_make_tag(tag);
    CHECK_EQ(reader_identify(&reader), SIRFA_OK);
    run();
    CHECK_EQ(reader.task, TASK_NONE);
    CHECK_EQ(reader.chain.state, RF_READY);
    check_silent();
    return reader.result;
}

static void test_identify(void)
{
    turn_on();
    CHECK_EQ(identify(1), RESULT_NO_PROFILES);
    CHECK_EQ(reader.best_slot, -1);

    for (uint32_t tag = 1; tag <= 6U; tag++) {
        add_profile("Tag", tag);
    }
    for (uint32_t tag = 1; tag <= 6U; tag++) {
        CHECK_EQ(identify(tag), RESULT_PASS);
        CHECK_EQ(reader.best_slot, tag - 1U);
        CHECK_EQ(reader.profiles, 6);
        CHECK(reader.second_slot >= 0 && reader.second_slot != reader.best_slot);
        CHECK(reader.score > 0.99f && reader.second_score < reader.score);
    }
    CHECK_EQ(identify(7), RESULT_FAIL); /* not in the memory */

    /* Damaged profiles and those with another range are left out. */
    memory.sector[2][200] ^= 1U;
    settings_t s = reader.settings;
    s.register_range.step_hz = 20000000U;
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    add_profile("Other step", 7);
    CHECK_EQ(identify(7), RESULT_PASS);
    CHECK_EQ(reader.best_slot, 6);
    CHECK_EQ(reader.second_slot, -1);
    CHECK_EQ(reader.profiles, 1);
    CHECK_EQ(reader.skipped, 6);
    s = settings_default();
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    CHECK_EQ(identify(3), RESULT_FAIL);
    CHECK_EQ(reader.profiles, 5);
    CHECK_EQ(reader.skipped, 2);

    /* The same tag registered twice. */
    add_profile("Copy", 1);
    CHECK_EQ(identify(1), RESULT_AMBIGUOUS);
    CHECK_EQ(reader.best_slot + reader.second_slot, 0 + 7);
    s.identify_margin = 0.0f;
    CHECK_EQ(reader_apply_settings(&reader, &s), SIRFA_OK);
    CHECK_EQ(identify(1), RESULT_PASS);

    /* STOP, a fault and RF OFF while comparing: the output is already silent. */
    for (int k = 0; k < 3; k++) {
        CHECK_EQ(reader_identify(&reader), SIRFA_OK);
        while (!reader.comparing) {
            CHECK(reader_poll(&reader));
        }
        CHECK_EQ(reader.chain.state, RF_READY);
        check_silent();
        CHECK_EQ(reader_register(&reader, "x"), SIRFA_ERR_STATE);
        if (k == 0) {
            reader_stop(&reader);
            CHECK_EQ(reader.result, RESULT_STOPPED);
            CHECK_EQ(reader.chain.state, RF_READY);
        } else if (k == 1) {
            reader_rf_off(&reader);
            CHECK_EQ(reader.result, RESULT_STOPPED);
            CHECK_EQ(reader_rf_on(&reader), SIRFA_OK);
            while (reader.chain.state == RF_POWERING) {
                reader_poll(&reader);
            }
        } else {
            sim.supply = false;
            run();
            CHECK_EQ(reader.result, RESULT_PASS); /* the measurement was complete */
            CHECK_EQ(reader.chain.state, RF_FAULT);
        }
    }
    CHECK_EQ(sim.violations, 0);
}

int main(void)
{
    test_identify();
    test_without_agc();
    test_memory();
    test_average();
    test_register_and_verify();
    test_missing_points();
    test_bad_levels();
    test_stop_and_faults();
    test_manual();
    if (sim.violations != 0U) {
        printf("last violation: %s\n", sim.violation);
    }
    sim_store_free(&memory);
    return CHECK_RESULT();
}
