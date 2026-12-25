#include <string.h>

#include "check.h"
#include "sirfa/profile.h"
#include "sirfa/settings.h"

static profile_t p, q;
static uint8_t buffer[PROFILE_MAX_BYTES];

static void fill(uint16_t count)
{
    memset(&p, 0, sizeof p);
    strcpy(p.name, "Sample 01");
    for (int i = 0; i < (int)PROFILE_READER_SIZE; i++) {
        p.reader[i] = (uint8_t)(i * 17);
    }
    p.range = (sirfa_range_t){4000000000ULL, 4000000000ULL + (count - 1U) * 2000000ULL, 2000000ULL};
    p.tx_target_cdbm = -50;
    p.samples = 16;
    p.sweeps = 3;
    p.count = count;
    for (int i = 0; i < count; i++) {
        p.response_cdb[i] = (int16_t)(-4000 + 7 * i);
    }
    p.response_cdb[1] = PROFILE_NO_DATA;
}

static void test_storage(void)
{
    fill(SIRFA_MAX_POINTS);
    CHECK_EQ(profile_valid_points(&p), SIRFA_MAX_POINTS - 1U);
    const size_t size = profile_pack(&p, buffer, sizeof buffer);
    CHECK_EQ(size, PROFILE_MAX_BYTES);
    CHECK_EQ(profile_unpack(&q, buffer, size), SIRFA_OK);
    CHECK(memcmp(&p, &q, sizeof p) == 0);

    CHECK_EQ(profile_pack(&p, buffer, size - 1U), 0);
    CHECK_EQ(profile_unpack(&q, buffer, size - 1U), SIRFA_ERR_DATA);
}

/* The tag of AES-GCM finds damaged data. These checks are for old or wrong files. */
static void test_wrong_fields(void)
{
    fill(20);
    const size_t size = profile_pack(&p, buffer, sizeof buffer);
    CHECK_EQ(profile_unpack(&q, buffer, size), SIRFA_OK);
    CHECK_EQ(profile_packed_size(buffer), size);
    buffer[4]++; /* version */
    CHECK_EQ(profile_unpack(&q, buffer, size), SIRFA_ERR_DATA);
    CHECK(profile_has_magic(buffer));
    buffer[4]--;
    buffer[5] = 0; /* sweeps */
    CHECK_EQ(profile_unpack(&q, buffer, size), SIRFA_ERR_DATA);
    buffer[5] = 3;
    buffer[50] ^= 1U; /* start frequency beyond 8 GHz */
    CHECK_EQ(profile_unpack(&q, buffer, size), SIRFA_ERR_DATA);
    memset(buffer, 0xFF, sizeof buffer); /* erased flash */
    CHECK(!profile_has_magic(buffer));
    CHECK_EQ(profile_packed_size(buffer), 0);
}

static void test_names(void)
{
    CHECK(profile_name_ok("A"));
    CHECK(profile_name_ok("12345678901234567890123"));
    CHECK(!profile_name_ok("123456789012345678901234"));
    CHECK(!profile_name_ok(""));
    CHECK(!profile_name_ok("a\n"));
}

static void test_encoding(void)
{
    CHECK_EQ(profile_encode_db(-42.337f), -4234);
    CHECK_EQ(profile_encode_db(400.0f), PROFILE_NO_DATA);
    CHECK_EQ(profile_encode_db(NAN), PROFILE_NO_DATA);
}

static void test_ncc(void)
{
    const int16_t a[] = {100, 200, 400, 300, 250};
    const int16_t gain[] = {1200, 1300, 1500, 1400, 1350}; /* a + 1100 */
    const int16_t scaled[] = {200, 400, 800, 600, 500};
    const int16_t opposite[] = {-100, -200, -400, -300, -250};
    const int16_t flat[] = {7, 7, 7, 7, 7};
    const int16_t hole[] = {100, PROFILE_NO_DATA, 400, 300, 250};
    size_t used = 0;
    CHECK_NEAR(ncc(a, a, 5, &used), 1.0, 1e-6);
    CHECK_EQ(used, 5);
    CHECK_NEAR(ncc(a, gain, 5, NULL), 1.0, 1e-6);
    CHECK_NEAR(ncc(a, scaled, 5, NULL), 1.0, 1e-6);
    CHECK_NEAR(ncc(a, opposite, 5, NULL), -1.0, 1e-6);
    CHECK_NEAR(ncc(a, flat, 5, NULL), 0.0, 1e-9);
    CHECK_NEAR(ncc(a, hole, 5, &used), 1.0, 1e-6);
    CHECK_EQ(used, 4);
    CHECK_NEAR(ncc(a, a, 0, &used), 0.0, 1e-9);

    /* {1,2,3,4} and {1,3,2,4}: 4 / 5 by hand. */
    const int16_t x[] = {1, 2, 3, 4}, y[] = {1, 3, 2, 4};
    CHECK_NEAR(ncc(x, y, 4, NULL), 0.8, 1e-6);

    /* Extreme values must not overflow. */
    static int16_t big[SIRFA_MAX_POINTS];
    for (size_t i = 0; i < SIRFA_MAX_POINTS; i++) {
        big[i] = (i & 1U) ? 32767 : -32767;
    }
    CHECK_NEAR(ncc(big, big, SIRFA_MAX_POINTS, NULL), 1.0, 1e-6);
}

static void test_settings(void)
{
    settings_t s = settings_default();
    CHECK(settings_valid(&s));
    s.verify_threshold = 1.1f;
    CHECK(!settings_valid(&s));
    s = settings_default();
    s.register_range.step_hz = 1000000U; /* 4001 points */
    CHECK(!settings_valid(&s));
    s = settings_default();
    s.register_range.start_hz = 3000000000U;
    CHECK(!settings_valid(&s));
    s = settings_default();
    s.verify_samples = 0;
    CHECK(!settings_valid(&s));
}

int main(void)
{
    test_storage();
    test_wrong_fields();
    test_names();
    test_encoding();
    test_ncc();
    test_settings();
    return CHECK_RESULT();
}
