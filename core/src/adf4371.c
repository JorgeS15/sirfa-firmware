#include "sirfa/adf4371.h"

#define VCO_BAND_DIV 42U /* ceil(100 MHz / 2.4 MHz), Eq. 18 */
#define TIMEOUT 904U
#define SYNTH_LOCK_TIMEOUT 2U /* (2 x 1024 + 904) / 100 MHz = 29.5 us, at least 20 us */
#define VCO_ALC_TIMEOUT 4U    /* (4 x 1024 + 904) / 100 MHz = 50 us, at least 50 us */
#define ADC_CLK_DIV 250U      /* 100 MHz / (250 x 4 + 2) = 99.8 kHz, target 100 kHz */

#define CP_CURRENT_CODE 4U /* 1.75 mA, the closest to the 1.8 mA of the loop filter */
#define CP_CURRENT_UA 1750U

#define REG25_X4_EN 0x10U
#define REG25_X2_EN 0x08U
#define REG25_RF8_EN 0x04U
/* Power code 1 (-1 dBm). Codes 2 and 3 need external inductors, not fitted. */
#define REG25_POWER 0x01U
/* RFAUX8 takes the VCO directly, power code 1. Bit 1 keeps its default. */
#define REG72_BASE 0x52U
#define REG72_AUX_ON 0x08U

#define FRAC1_MODULUS (1ULL << 25)

typedef struct {
    uint8_t reg;
    uint8_t value;
} reg_value_t;

/* Register map in the order of the initialization sequence (0x7C down to 0x10),
 * without the read-only registers. The registers that set the frequency (0x10 to
 * 0x1A, 0x24, 0x26, 0x27, 0x2B) are here with their defaults; adf4371_tune()
 * writes the final values. */
static const reg_value_t init_table[] = {
    {0x73, 0x00}, {0x72, REG72_BASE}, {0x71, 0x60}, {0x70, 0x03}, {0x52, 0xF4},
    {0x47, 0xC0}, {0x42, 0x00}, {0x41, 0x28}, {0x40, 0x50}, {0x3F, 0x80},
    {0x3E, 0x0C}, {0x3D, 0x00}, {0x3A, 0x55}, {0x39, 0x07}, {0x38, 0x00},
    {0x37, 0x00}, {0x36, 0x30}, {0x35, ADC_CLK_DIV},
    {0x34, 0x80 | VCO_ALC_TIMEOUT}, {0x33, SYNTH_LOCK_TIMEOUT},
    {0x32, 0x04 | (TIMEOUT >> 8)}, {0x31, TIMEOUT & 0xFF}, {0x30, VCO_BAND_DIV},
    {0x2F, 0x92}, {0x2E, 0x10}, {0x2D, 0x11}, {0x2C, 0x44}, /* 5 V VCO supply */
    {0x2B, 0x01}, {0x2A, 0x00}, {0x28, 0x03}, {0x27, 0xC5}, {0x26, 0x32},
    {0x25, REG25_POWER}, {0x24, 0x80}, {0x23, 0x00}, {0x22, 0x00},
    {0x20, 0x1C}, /* MUXOUT = digital lock detect, 3.3 V level */
    {0x1F, 0x01}, {0x1E, (CP_CURRENT_CODE << 4) | 0x08},
    {0x1D, 0x00}, {0x1C, 0x00}, {0x1B, 0x00}, {0x1A, 0x03}, {0x19, 0xE8},
    {0x18, 0x00}, {0x17, 0x00}, {0x16, 0x00}, {0x15, 0x00}, {0x14, 0x00},
    {0x12, 0x40}, /* automatic calibration on, prescaler 4/5 */
    {0x11, 0x00}, {0x10, 0x32},
};

static void write_reg(const sirfa_hal_t *hal, uint16_t reg, uint32_t value)
{
    hal->synth_write(hal->ctx, reg, (uint8_t)(value & 0xFFU));
}

static uint64_t gcd64(uint64_t a, uint64_t b)
{
    while (b != 0U) {
        const uint64_t r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* Table 8: filter and bias of the quadrupled output. */
static void x4_settings(uint64_t f_hz, adf4371_plan_t *plan)
{
    static const struct {
        uint64_t below_hz;
        uint8_t filter;
        uint8_t bias;
    } rows[] = {
        {18000000000ULL, 7, 3},
        {19000000000ULL, 3, 3},
        {20500000000ULL, 1, 0},
        {26000000000ULL, 0, 0},
    };
    plan->x4_filter = 0;
    plan->x4_bias = 1;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        if (f_hz < rows[i].below_hz) {
            plan->x4_filter = rows[i].filter;
            plan->x4_bias = rows[i].bias;
            return;
        }
    }
}

sirfa_range_t adf4371_output_range(sirfa_output_t output)
{
    static const sirfa_range_t ranges[SIRFA_OUT_COUNT] = {
        [SIRFA_OUT_TX] = {4000000000ULL, 8000000000ULL, ADF4371_VCO_GRID_HZ},
        [SIRFA_OUT_RF8] = {62500000ULL, 8000000000ULL, ADF4371_VCO_GRID_HZ},
        [SIRFA_OUT_RF16] = {8000000000ULL, 16000000000ULL, 2U * ADF4371_VCO_GRID_HZ},
        [SIRFA_OUT_RF32] = {16000000000ULL, 32000000000ULL, 4U * ADF4371_VCO_GRID_HZ},
    };
    static const sirfa_range_t none = {0, 0, 0};
    return ((unsigned)output < SIRFA_OUT_COUNT) ? ranges[output] : none;
}

sirfa_status_t adf4371_plan(sirfa_output_t output, uint64_t freq_hz, adf4371_plan_t *plan)
{
    const sirfa_range_t range = adf4371_output_range(output);
    if (range.stop_hz == 0U || freq_hz < range.start_hz || freq_hz > range.stop_hz) {
        return SIRFA_ERR_ARG;
    }

    *plan = (adf4371_plan_t){0};
    uint64_t vco = freq_hz;
    if (output == SIRFA_OUT_RF16 || output == SIRFA_OUT_RF32) {
        const uint64_t multiplier = (output == SIRFA_OUT_RF16) ? 2U : 4U;
        if (freq_hz % multiplier != 0U) {
            return SIRFA_ERR_ARG;
        }
        vco = freq_hz / multiplier;
        x4_settings(freq_hz, plan);
    } else {
        while (vco < ADF4371_VCO_MIN_HZ) {
            vco *= 2U;
            plan->div_sel++;
        }
    }
    if (vco % ADF4371_VCO_GRID_HZ != 0U) {
        return SIRFA_ERR_ARG;
    }

    /* Eq. 23 to 26, in integers. */
    const uint64_t rest = vco % ADF4371_PFD_HZ;
    plan->integer = (uint16_t)(vco / ADF4371_PFD_HZ);
    plan->mod2 = 2;
    if (rest != 0U) {
        const uint64_t mod2 = ADF4371_PFD_HZ / gcd64(ADF4371_PFD_HZ, rest);
        const uint64_t scaled = rest * FRAC1_MODULUS;
        plan->mod2 = (uint16_t)mod2;
        plan->frac1 = (uint32_t)(scaled / ADF4371_PFD_HZ);
        plan->frac2 = (uint16_t)((scaled % ADF4371_PFD_HZ) * mod2 / ADF4371_PFD_HZ);
    }
    return SIRFA_OK;
}

void adf4371_init(const sirfa_hal_t *hal)
{
    /* 3-wire SPI. The part starts in 4-wire mode, where MUXOUT is the data
     * output; here MUXOUT is the lock detect line. */
    write_reg(hal, 0x00, 0x00);
    write_reg(hal, 0x01, 0x00);

    for (size_t i = 0; i < sizeof init_table / sizeof init_table[0]; i++) {
        write_reg(hal, init_table[i].reg, init_table[i].value);
    }

    /* Older revision with a 5 V VCO: other calibration thresholds (page 22). */
    if ((hal->synth_read(hal->ctx, 0x06) & 0x0FU) == 0x09U) {
        write_reg(hal, 0x2E, 0x12);
        write_reg(hal, 0x2F, 0x94);
    }
}

void adf4371_tune(const sirfa_hal_t *hal, const adf4371_plan_t *plan)
{
    const bool fractional = plan->frac1 != 0U || plan->frac2 != 0U;
    /* REG0026: optimum bleed current, (4 / N) x I_CP / 3.75. */
    const uint32_t bleed = (4U * CP_CURRENT_UA * 100U) / (375U * plan->integer);

    write_reg(hal, 0x71, ((uint32_t)plan->x4_filter << 5) | plan->x4_bias);
    write_reg(hal, 0x24, 0x80U | ((uint32_t)plan->div_sel << 4));
    write_reg(hal, 0x26, bleed);
    /* Lock detect window and bleed current: integer or fractional mode. */
    write_reg(hal, 0x27, fractional ? 0xCDU : 0xE5U);
    /* The modulators stop when FRAC1 = FRAC2 = 0; the second one is only
     * used when FRAC2 is not zero. */
    write_reg(hal, 0x2B, (plan->frac2 != 0U) ? 0x11U : 0x01U);

    write_reg(hal, 0x1A, plan->mod2 >> 8);
    write_reg(hal, 0x19, plan->mod2);
    write_reg(hal, 0x18, plan->frac2 >> 7);
    write_reg(hal, 0x17, ((uint32_t)plan->frac2 << 1) | (plan->frac1 >> 24));
    write_reg(hal, 0x16, plan->frac1 >> 16);
    write_reg(hal, 0x15, plan->frac1 >> 8);
    write_reg(hal, 0x14, plan->frac1);
    write_reg(hal, 0x11, plan->integer >> 8);
    write_reg(hal, 0x10, plan->integer);
}

void adf4371_output_on(const sirfa_hal_t *hal, sirfa_output_t output)
{
    uint32_t reg25 = REG25_POWER;
    uint32_t reg72 = REG72_BASE;
    bool manual_filter = false;

    switch (output) {
    case SIRFA_OUT_TX:
        reg72 |= REG72_AUX_ON;
        break;
    case SIRFA_OUT_RF8:
        reg25 |= REG25_RF8_EN;
        break;
    case SIRFA_OUT_RF16:
        reg25 |= REG25_X2_EN;
        break;
    case SIRFA_OUT_RF32:
        reg25 |= REG25_X4_EN;
        manual_filter = true; /* the automatic mode does not cover this output */
        break;
    default:
        break;
    }
    write_reg(hal, 0x23, manual_filter ? 0x02U : 0x00U);
    write_reg(hal, 0x25, reg25);
    write_reg(hal, 0x72, reg72);
}

void adf4371_outputs_off(const sirfa_hal_t *hal)
{
    write_reg(hal, 0x25, REG25_POWER);
    write_reg(hal, 0x72, REG72_BASE);
}
