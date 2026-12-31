/* UCRT x86 implements these float math functions as header inlines.
 * GCC-built FFmpeg objects still call the out-of-line symbols.
 * MediaInfo already provides them for the player, so this library is
 * linked only into standalone MSVC Win32 AX filters that pull those objects. */

double acos(double x);
double log10(double x);

float acosf(float x)
{
    return (float)acos((double)x);
}

float log10f(float x)
{
    return (float)log10((double)x);
}
