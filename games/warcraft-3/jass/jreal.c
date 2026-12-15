#include "jvm.h"

#include <float.h>

/* Retail reciprocals of 10^digits wrapped to signed 32 bits. real-long-fraction.j measures
 * the high scales with a unit numerator and a 2^54 multiplier, up to the last nonzero scale. */
static float const decimal_reciprocals[] = {
    0x1p0f,
    0x1.99999cp-4f,
    0x1.47ae16p-7f,
    0x1.0624dep-10f,
    0x1.a36e30p-14f,
    0x1.4f8b5cp-17f,
    0x1.0c6f7cp-20f,
    0x1.ad7f2ep-24f,
    0x1.5798f0p-27f,
    0x1.12e0c0p-30f,
    0x1.85e134p-31f,
    0x1.c431b0p-31f,
    -0x1.79e6c6p-30f,
    0x1.a1b470p-31f,
    0x1.f1296ap-29f,
    -0x1.67338cp-31f,
    0x1.25373ap-31f,
    0x1.5e5048p-31f,
    -0x1.71cd8ap-31f,
    -0x1.157978p-31f,
    0x1.4ac7f6p-31f,
    -0x1.eae80ap-30f,
    -0x1.a57412p-31f,
    -0x1.af286ep-28f,
    -0x1.58ed24p-31f,
    0x1.bacf94p-31f,
    -0x1.24924ap-29f,
    -0x1.555556p-29f,
    0x1p-28f,
    -0x1.555556p-31f,
    0x1p-30f,
    -0x1p-31f,
};

static float jass_truncate_real(double value) {
    float const rounded = (float)value;
    return fabsf(rounded) > fabs(value) ? nextafterf(rounded, 0.0f) : rounded;
}

/* A binary64 product holds both 24-bit significands exactly. Host float multiplication
 * rounded up across integer boundaries before R2I could truncate the result. */
float jass_real_mul(float a, float b) {
    if (a == 0.0f || b == 0.0f) return 0.0f;
    double const product = (double)a * b;
    if (!isfinite(product) || fabs(product) > FLT_MAX || fabs(product) < FLT_MIN) return a * b;
    return jass_truncate_real(product);
}

/* Retail divides by multiplying by a single-precision reciprocal. Direct host division
 * loses a bit on percentage round trips. Powers of two only shift the exponent.
 * TODO: The preceding significand fits the integer sweep, but some fractional divisors
 * differ by one reciprocal ULP in real-reciprocal.j (#1914). */
float jass_real_div(float a, float b) {
    if (a == 0.0f) return 0.0f;
    int exp;
    if (!isnormal(a) || !isnormal(b) || frexpf(fabsf(b), &exp) == 0.5f) return a / b;
    double const reciprocal = 1.0 / nextafterf(b, 0.0f);
    if (fabs(reciprocal) < FLT_MIN || fabs(reciprocal) > FLT_MAX) return a / b;
    return jass_real_mul(a, jass_truncate_real(reciprocal));
}

float jass_real_add(float a, float b) {
    if (!isnormal(a) || !isnormal(b)) return a + b;
    if (fabsf(a) < fabsf(b)) {
        float const larger = b;
        b = a;
        a = larger;
    }
    int a_exp, b_exp;
    double const a_mantissa = frexp(a, &a_exp);
    double const b_mantissa = frexp(b, &b_exp);
    int const gap = a_exp - b_exp;
    if (gap >= FLT_MANT_DIG - 1) return a;
    /* Align signed mantissas with one guard bit. Aligning a negative term rounds down toward -infinity. */
    int const guard_precision = FLT_MANT_DIG + 1;
    double const aligned = floor(ldexp(b_mantissa, guard_precision - gap));
    double const sum = ldexp(ldexp(a_mantissa, guard_precision) + aligned, a_exp - guard_precision);
    if (fabs(sum) > FLT_MAX || (sum != 0.0 && fabs(sum) < FLT_MIN)) return a + b;
    return jass_truncate_real(sum);
}

/* Both sides of the decimal point accumulate independently with signed 32-bit wrap. */
static double jass_decimal_digits(cstring_t start, cstring_t end) {
    uint32_t value = 0;
    for (cstring_t digit = start; digit < end; ++digit)
        value = value * 10u + (uint32_t)(*digit - '0');
    return value > INT32_MAX ? value - 0x1p32 : value;
}

float jass_real_literal(cstring_t text) {
    static char const digits[] = "0123456789";
    cstring_t point = text + strspn(text, digits);
    if (*point != '.') return atof(text);
    cstring_t fraction = point + 1;
    size_t const count = strspn(fraction, digits);
    if (fraction[count]) return atof(text);

    double const signed_whole = jass_decimal_digits(text, point);
    if (count >= sizeof(decimal_reciprocals) / sizeof(decimal_reciprocals[0])) {
        /* TODO: The scale wraps to zero at 32 digits. Retain prior parsing beyond the measured range. */
        double const value = atof(text);
        return value >= 0x1p31 ? signed_whole + atof(point) : value;
    }
    float const numerator = jass_truncate_real(jass_decimal_digits(fraction, fraction + count));
    float const scaled = jass_real_mul(numerator, decimal_reciprocals[count]);
    return jass_real_add(jass_truncate_real(signed_whole), scaled);
}
