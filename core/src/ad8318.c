#include "sirfa/ad8318.h"

static float mix(float a, float b, float t)
{
    return a + (b - a) * t;
}

ad8318_law_t ad8318_law(uint64_t freq_hz)
{
    static const float f_ghz[3] = {3.6f, 5.8f, 8.0f};
    static const ad8318_law_t points[3] = {
        {-0.0243f, 19.8f, -60.0f, -2.0f},
        {-0.0243f, 25.0f, -58.0f, -1.0f},
        {-0.0230f, 37.0f, -55.0f, 3.0f},
    };
    const float f = (float)((double)freq_hz / 1e9);
    if (f <= f_ghz[0]) {
        return points[0];
    }
    if (f >= f_ghz[2]) {
        return points[2];
    }
    const int i = (f < f_ghz[1]) ? 0 : 1;
    const float t = (f - f_ghz[i]) / (f_ghz[i + 1] - f_ghz[i]);
    return (ad8318_law_t){
        mix(points[i].slope_v_per_db, points[i + 1].slope_v_per_db, t),
        mix(points[i].intercept_dbm, points[i + 1].intercept_dbm, t),
        mix(points[i].min_dbm, points[i + 1].min_dbm, t),
        mix(points[i].max_dbm, points[i + 1].max_dbm, t),
    };
}

float ad8318_power_dbm(const ad8318_law_t *law, float volts)
{
    return volts / law->slope_v_per_db + law->intercept_dbm;
}

float ad8318_voltage(const ad8318_law_t *law, float dbm)
{
    return law->slope_v_per_db * (dbm - law->intercept_dbm);
}
