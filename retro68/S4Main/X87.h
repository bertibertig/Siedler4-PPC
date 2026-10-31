// Port helper: the x87 as S4_Main.exe sets it up (WinMain,
// _controlfp(0xA031F, 0x30F031F)): 24-bit precision and rounding toward
// zero. A result that is not exact in float is cut toward zero; int times
// float products are exact in double, so only quotients and sums of
// fractions need this.
#ifndef S4MAIN_X87_H
#define S4MAIN_X87_H

#include <math.h>

// The value rounded toward zero to float (the double result is rounded
// once more than the x87 does; harmless for the quotients used so far).
inline float X87Chop(double value)
{
    float result = (float)value;

    if (fabs((double)result) > fabs(value))
        result = nextafterf(result, 0.0f);
    return result;
}

#endif
