#include "jvm.h"

#include <float.h>

/* Each value is the retail reciprocal of a power of ten, up through the last power that fits in int32_t. */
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
};

static float jass_truncate_real(double value) {
    float const rounded = (float)value;
    return fabsf(rounded) > fabs(value) ? nextafterf(rounded, 0.0f) : rounded;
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

static uint32_t jass_decimal_digits(cstring_t start, cstring_t end) {
    uint32_t value = 0;
    for (cstring_t digit = start; digit < end; ++digit)
        value = value * 10u + (uint32_t)(*digit - '0');
    return value;
}

float jass_real_literal(cstring_t text) {
    static char const digits[] = "0123456789";
    cstring_t point = text + strspn(text, digits);
    if (*point != '.') return atof(text);
    cstring_t fraction = point + 1;
    size_t const count = strspn(fraction, digits);
    if (fraction[count]) return atof(text);

    uint32_t const whole = jass_decimal_digits(text, point);
    double const signed_whole = whole > INT32_MAX ? whole - 0x1p32 : whole;
    if (count >= sizeof(decimal_reciprocals) / sizeof(decimal_reciprocals[0])) {
        /* More digits exceed the measured signed scale. Retain the previous literal conversion. */
        double const value = atof(text);
        return value >= 0x1p31 ? signed_whole + atof(point) : value;
    }
    float const numerator = jass_truncate_real(jass_decimal_digits(fraction, fraction + count));
    float const scaled = jass_truncate_real((double)numerator * decimal_reciprocals[count]);
    return jass_real_add(jass_truncate_real(signed_whole), scaled);
}
