#include "check.h"
#include "sim_reader.h"
#include "sirfa/adf4371.h"

static sim_reader_t sim;
static sirfa_hal_t hal;

static void turn_on(void)
{
    sim_init(&sim, &hal);
    for (int i = 0; i < SIRFA_RAIL_COUNT; i++) {
        sim.rail[i] = true;
    }
    hal.synth_enable(hal.ctx, true);
}

static void test_plan_values(void)
{
    adf4371_plan_t p;

    /* 5.002 GHz worked out by hand: N = 50.02. */
    CHECK_EQ(adf4371_plan(SIRFA_OUT_TX, 5002000000ULL, &p), SIRFA_OK);
    CHECK_EQ(p.integer, 50);
    CHECK_EQ(p.frac1, 671088);
    CHECK_EQ(p.frac2, 32);
    CHECK_EQ(p.mod2, 50);

    CHECK_EQ(adf4371_plan(SIRFA_OUT_TX, 8000000000ULL, &p), SIRFA_OK);
    CHECK_EQ(p.integer, 80);
    CHECK_EQ(p.frac1, 0);
    CHECK_EQ(p.frac2, 0);

    CHECK_EQ(adf4371_plan(SIRFA_OUT_RF8, 62500000ULL, &p), SIRFA_OK);
    CHECK_EQ(p.div_sel, 6);
    CHECK_EQ(p.integer, 40);

    CHECK_EQ(adf4371_plan(SIRFA_OUT_RF32, 17999999960ULL, &p), SIRFA_ERR_ARG);
    CHECK_EQ(adf4371_plan(SIRFA_OUT_RF32, 18000000000ULL, &p), SIRFA_OK);
    CHECK_EQ(p.integer, 45);
    CHECK_EQ(p.x4_filter, 3);
    CHECK_EQ(p.x4_bias, 3);
}

static void test_plan_limits(void)
{
    adf4371_plan_t p;
    CHECK_EQ(adf4371_plan(SIRFA_OUT_TX, 3999990000ULL, &p), SIRFA_ERR_ARG);
    CHECK_EQ(adf4371_plan(SIRFA_OUT_TX, 8000010000ULL, &p), SIRFA_ERR_ARG);
    CHECK_EQ(adf4371_plan(SIRFA_OUT_TX, 5000000001ULL, &p), SIRFA_ERR_ARG);
    CHECK_EQ(adf4371_plan(SIRFA_OUT_RF8, 62000000ULL, &p), SIRFA_ERR_ARG);
    CHECK_EQ(adf4371_plan(SIRFA_OUT_RF16, 7999980000ULL, &p), SIRFA_ERR_ARG);
    CHECK_EQ(adf4371_plan(SIRFA_OUT_RF32, 32000040000ULL, &p), SIRFA_ERR_ARG);
    CHECK_EQ(adf4371_plan(SIRFA_OUT_COUNT, 5000000000ULL, &p), SIRFA_ERR_ARG);
}

/* The registers written must give back the frequency asked for, exactly. */
static void test_plan_is_exact(void)
{
    for (uint64_t f = ADF4371_VCO_MIN_HZ; f <= ADF4371_VCO_MAX_HZ; f += 1230000ULL) {
        adf4371_plan_t p;
        if (adf4371_plan(SIRFA_OUT_TX, f, &p) != SIRFA_OK) {
            CHECK(false);
            return;
        }
        /* f x 2^25 x MOD2 / fPFD = (INT x 2^25 + FRAC1) x MOD2 + FRAC2 */
        const unsigned __int128 left = (unsigned __int128)f * (1U << 25) * p.mod2;
        const unsigned __int128 right =
            (((unsigned __int128)p.integer * (1U << 25) + p.frac1) * p.mod2 + p.frac2) *
            ADF4371_PFD_HZ;
        if (left != right || p.mod2 < 2U || p.mod2 > 16383U || p.frac2 >= p.mod2) {
            printf("wrong plan at %llu Hz\n", (unsigned long long)f);
            check_failures++;
            return;
        }
    }
}

static void test_registers(void)
{
    static const struct {
        sirfa_output_t output;
        uint64_t hz;
    } cases[] = {
        {SIRFA_OUT_TX, 4000000000ULL},    {SIRFA_OUT_TX, 5002000000ULL},
        {SIRFA_OUT_TX, 7999990000ULL},    {SIRFA_OUT_RF8, 62500000ULL},
        {SIRFA_OUT_RF8, 2450000000ULL},   {SIRFA_OUT_RF16, 12345680000ULL},
        {SIRFA_OUT_RF32, 24123440000ULL}, {SIRFA_OUT_RF32, 32000000000ULL},
    };
    turn_on();
    adf4371_init(&hal);
    CHECK_EQ(sim.reg[0x20], 0x1C);
    CHECK_EQ(sim.reg[0x2F], 0x92);
    for (int o = 0; o < SIRFA_OUT_COUNT; o++) {
        CHECK(sim_output_ghz(&sim, o) == 0.0);
    }

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        adf4371_plan_t p;
        CHECK_EQ(adf4371_plan(cases[i].output, cases[i].hz, &p), SIRFA_OK);
        adf4371_tune(&hal, &p);
        adf4371_output_on(&hal, cases[i].output);
        for (int o = 0; o < SIRFA_OUT_COUNT; o++) {
            const double expected = (o == (int)cases[i].output) ? (double)cases[i].hz / 1e9 : 0.0;
            CHECK_NEAR(sim_output_ghz(&sim, o), expected, 1e-10);
        }
        /* Automatic calibration on and prescaler 4/5. */
        CHECK_EQ(sim.reg[0x12], 0x40);
    }
    adf4371_outputs_off(&hal);
    for (int o = 0; o < SIRFA_OUT_COUNT; o++) {
        CHECK(sim_output_ghz(&sim, o) == 0.0);
    }
    CHECK_EQ(sim.violations, 0);
}

static void test_old_revision(void)
{
    turn_on();
    sim.reg[0x06] = 0x09;
    adf4371_init(&hal);
    CHECK_EQ(sim.reg[0x2E] & 7, 2);
    CHECK_EQ(sim.reg[0x2F] & 7, 4);
    CHECK_EQ(sim.reg[0x2F] & 0x80, 0x80);
}

int main(void)
{
    test_plan_values();
    test_plan_limits();
    test_plan_is_exact();
    test_registers();
    test_old_revision();
    return CHECK_RESULT();
}
