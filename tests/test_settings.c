/* Copy of the settings that is kept in the flash. */
#include <string.h>

#include "check.h"
#include "sirfa/settings.h"

int main(void)
{
    uint8_t bytes[SETTINGS_PACKED_SIZE], again[SETTINGS_PACKED_SIZE];
    settings_t s = settings_default(), t = settings_default();
    uint32_t sequence = 0;
    s.register_range = (sirfa_range_t){4500000000ULL, 7500000000ULL, 5000000ULL};
    s.register_samples = 1024;
    s.verify_threshold = 0.875f;
    s.tx_agc = false;
    s.tx_att_db = 31.5f;
    s.rx_target_dbm = -45.5f;
    s.rf_idle_minutes = 60;
    s.privacy = true;
    s.language = 1;
    CHECK(settings_valid(&s));

    settings_pack(&s, 0xFFFFFFFEU, bytes);
    CHECK(settings_unpack(&t, &sequence, bytes));
    CHECK_EQ(sequence, 0xFFFFFFFEU);
    CHECK_EQ(t.register_range.start_hz, 4500000000ULL);
    CHECK_EQ(t.register_samples, 1024);
    CHECK(t.verify_threshold == 0.875f && t.tx_att_db == 31.5f && t.rx_target_dbm == -45.5f);
    CHECK(!t.tx_agc && t.rx_agc && t.privacy);
    CHECK_EQ(t.language, 1);
    /* Every field survives: packing the copy gives the same bytes. */
    settings_pack(&t, 0xFFFFFFFEU, again);
    CHECK(memcmp(bytes, again, sizeof bytes) == 0);

    /* Any changed bit is noticed, and an erased sector is not a copy. */
    for (unsigned bit = 0; bit < 8U * SETTINGS_PACKED_SIZE; bit++) {
        bytes[bit / 8U] ^= (uint8_t)(1U << (bit % 8U));
        CHECK(!settings_unpack(&t, &sequence, bytes));
        bytes[bit / 8U] ^= (uint8_t)(1U << (bit % 8U));
    }
    memset(bytes, 0xFF, sizeof bytes);
    CHECK(!settings_unpack(&t, &sequence, bytes));

    /* Intact, but with a value that is not allowed. */
    s.verify_threshold = 2.0f;
    settings_pack(&s, 1, bytes);
    CHECK(!settings_unpack(&t, &sequence, bytes));
    return CHECK_RESULT();
}
