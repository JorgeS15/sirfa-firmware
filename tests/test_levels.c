/* Attenuators and detectors. */
#include "check.h"
#include "sirfa/ad8318.h"
#include "sirfa/attenuator.h"

static void test_attenuator_lines(void)
{
    static const double section[6] = {16.0, 8.0, 4.0, 2.0, 1.0, 0.5};
    CHECK_EQ(att_code_to_lines(0), 0x3F);
    CHECK_EQ(att_code_to_lines(63), 0x00);
    CHECK_EQ(att_code_to_lines(200), 0x00);
    CHECK_EQ(att_code_to_lines(1), 0x1F);  /* 0.5 dB: only line 6 low */
    CHECK_EQ(att_code_to_lines(32), 0x3E); /* 16 dB: only line 1 low */
    for (unsigned code = 0; code <= ATT_CODE_MAX; code++) {
        const uint8_t lines = att_code_to_lines((uint8_t)code);
        double db = 0.0;
        for (unsigned i = 0; i < 6U; i++) {
            db += (lines & (1U << i)) ? 0.0 : section[i];
        }
        CHECK_NEAR(db, code * 0.5, 1e-9);
    }
}

static void test_adjust(void)
{
    CHECK_EQ(att_adjust(10, 3.0f, 0.5f), 16);
    CHECK_EQ(att_adjust(10, -3.0f, 1.0f), 7);
    CHECK_EQ(att_adjust(10, 0.2f, 0.5f), 10);
    CHECK_EQ(att_adjust(10, -40.0f, 0.5f), 0);
    CHECK_EQ(att_adjust(10, 40.0f, 0.5f), 63);
    CHECK_EQ(att_adjust(10, NAN, 0.5f), 0);
}

static void test_detector(void)
{
    const ad8318_law_t low = ad8318_law(3600000000ULL);
    const ad8318_law_t mid = ad8318_law(5800000000ULL);
    const ad8318_law_t high = ad8318_law(8000000000ULL);
    CHECK_NEAR(low.intercept_dbm, 19.8, 1e-4);
    CHECK_NEAR(mid.intercept_dbm, 25.0, 1e-4);
    CHECK_NEAR(high.slope_v_per_db, -0.023, 1e-6);
    CHECK_NEAR(high.max_dbm, 3.0, 1e-4);
    CHECK_NEAR(ad8318_law(6900000000ULL).intercept_dbm, 31.0, 1e-3); /* halfway */

    /* -10 dBm at 5.8 GHz: 24.3 mV/dB x 35 dB. */
    CHECK_NEAR(ad8318_voltage(&mid, -10.0f), 0.8505, 1e-4);
    for (float dbm = -55.0f; dbm <= 0.0f; dbm += 5.0f) {
        CHECK_NEAR(ad8318_power_dbm(&mid, ad8318_voltage(&mid, dbm)), dbm, 1e-3);
    }
}

int main(void)
{
    test_attenuator_lines();
    test_adjust();
    test_detector();
    return CHECK_RESULT();
}
