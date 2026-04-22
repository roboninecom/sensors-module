// Dual-channel FSR driver – resistive force sensor via ADC voltage dividers.

#include "force_sensor.h"
#include <Arduino.h>
#include <math.h>

#define ADC_RESOLUTION  12
#define ADC_MAX         4096.0f
#define SAMPLE_COUNT    8

// FSR lookup table: {resistance_kohm, force_newtons}
// Sorted by resistance descending (force ascending).
// Source: Interlink FSR 400 series datasheet, log-log characterisation.
static const struct { float r_kohm; float force_n; } FSR_TABLE[] = {
    { 30.0f,  0.200f  },
    { 10.5f,  0.490f  },
    {  6.0f,  1.000f  },
    {  3.3f,  2.648f  },
    {  2.2f,  4.903f  },
    {  1.0f, 10.000f  },
    {  0.75f,19.613f  },
    {  0.45f,39.227f  },
    {  0.30f,68.647f  },
    {  0.25f,98.067f  },
};
#define FSR_TABLE_LEN  (int)(sizeof(FSR_TABLE) / sizeof(FSR_TABLE[0]))

static int s_pin_hard;
static int s_pin_soft;

// ---------------------------------------------------------------------------
// Math helpers
// ---------------------------------------------------------------------------

// Pull-down: Vcc → R_fsr → ADC → R_ref → GND
// No force: R_fsr → ∞, ADC → 0.  Full force: R_fsr → 0, ADC → ADC_MAX.
static float adc_to_resistance(uint16_t adc, float r_ref_kohm)
{
    if (adc < 1) return 1e30f;
    return r_ref_kohm * (ADC_MAX - (float)adc) / (float)adc;
}

// Convert FSR resistance (kΩ) to force (N) via log-log interpolation.
// Extrapolates above the table range (light touch); caps below (high force).
static float resistance_to_force(float r_kohm)
{
    int last = FSR_TABLE_LEN - 1;

    if (r_kohm <= 0.0f)
        return FSR_TABLE[last].force_n;

    float ln_r = logf(r_kohm);

    // Above table range (very light touch): extrapolate using first two entries.
    if (r_kohm >= FSR_TABLE[0].r_kohm) {
        float ln_r0 = logf(FSR_TABLE[0].r_kohm);
        float ln_r1 = logf(FSR_TABLE[1].r_kohm);
        float ln_f0 = logf(FSR_TABLE[0].force_n);
        float ln_f1 = logf(FSR_TABLE[1].force_n);
        float slope = (ln_f1 - ln_f0) / (ln_r1 - ln_r0);
        float result = expf(ln_f0 + slope * (ln_r - ln_r0));
        return result > 0.0f ? result : 0.0f;
    }

    // Below table range (high force): cap at table maximum.
    if (r_kohm <= FSR_TABLE[last].r_kohm)
        return FSR_TABLE[last].force_n;

    // Interpolate between bracketing entries.
    for (int i = 0; i < last; i++) {
        float r_hi = FSR_TABLE[i].r_kohm;
        float r_lo = FSR_TABLE[i + 1].r_kohm;
        if (r_kohm <= r_hi && r_kohm >= r_lo) {
            float t = (ln_r - logf(r_hi)) / (logf(r_lo) - logf(r_hi));
            return expf(logf(FSR_TABLE[i].force_n) + t * (logf(FSR_TABLE[i + 1].force_n) - logf(FSR_TABLE[i].force_n)));
        }
    }

    return 0.0f;
}

// ---------------------------------------------------------------------------
// Driver API
// ---------------------------------------------------------------------------

void force_sensor_init(int pin_hard, int pin_soft)
{
    s_pin_hard = pin_hard;
    s_pin_soft = pin_soft;
    analogReadResolution(ADC_RESOLUTION);
    analogSetAttenuation(ADC_11db);  // 0–3.3 V range for the full divider swing
}

static float compute_force(uint16_t adc_hard, uint16_t adc_soft)
{
    float r_max = FSR_TABLE[0].r_kohm;

    float r_hard = adc_to_resistance(adc_hard, R_REF_HARD_KOHM);
    float r_soft = adc_to_resistance(adc_soft, R_REF_SOFT_KOHM);

    bool hard_ok = (r_hard > 0.0f && r_hard < r_max);
    // Soft defers to hard above the sensitivity crossover — but only when hard
    // is actually active.  If hard sees nothing, use soft across its full range.
    bool soft_ok = (r_soft > 0.0f && r_soft < r_max) &&
                   (!hard_ok || r_soft > R_SOFT_MIN_KOHM);

    if (!hard_ok && !soft_ok)
        return 0.0f;

    float sum = 0.0f;
    int n = 0;
    if (hard_ok) { sum += resistance_to_force(r_hard); n++; }
    if (soft_ok) { sum += resistance_to_force(r_soft); n++; }
    return sum / (float)n;
}

static const char *ch_status(uint16_t adc, float r, float r_min, float r_max)
{
    if (adc == 0)    return "open";
    if (r >= r_max)  return "~0N";
    if (r <= r_min)  return "cap";
    return "ok";
}

float force_sensor_read(void)
{
    uint32_t sum_hard = 0, sum_soft = 0;
    for (int i = 0; i < SAMPLE_COUNT; i++) {
        sum_hard += (uint32_t)analogRead(s_pin_hard);
        sum_soft += (uint32_t)analogRead(s_pin_soft);
    }
    uint16_t adc_hard = (uint16_t)(sum_hard / SAMPLE_COUNT);
    uint16_t adc_soft = (uint16_t)(sum_soft / SAMPLE_COUNT);

    float result = compute_force(adc_hard, adc_soft);

    float r_max = FSR_TABLE[0].r_kohm;
    float r_hard = adc_to_resistance(adc_hard, R_REF_HARD_KOHM);
    float r_soft = adc_to_resistance(adc_soft, R_REF_SOFT_KOHM);
    /* Serial.printf("[dbg] hard: adc=%u[%s] | soft: adc=%u[%s] | -> %.1fN\n",
                  adc_hard, ch_status(adc_hard, r_hard, FSR_TABLE[FSR_TABLE_LEN-1].r_kohm, r_max),
                  adc_soft, ch_status(adc_soft, r_soft, R_SOFT_MIN_KOHM, r_max),
                  result); */

    return result;
}
