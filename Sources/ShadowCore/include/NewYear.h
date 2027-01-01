#ifndef SHADOW_NEW_YEAR_H
#define SHADOW_NEW_YEAR_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// Logical 612 x 400 print, y increasing down. Paint in order, clipped
// to the print. The time-zero frame is the still, also used for reduced motion.
enum {
    SCNewYearLine = 1, // (x,y) to (u,v), round caps, thickness width
    SCNewYearDisc,     // centered at (x,y), radii (u,v)
    SCNewYearRect,     // top left at (x,y), size (u,v)
    SCNewYearGlow,     // elliptical, alpha at center fading to zero at radii (u,v)
    SCNewYearSpark,    // four-point star centered at (x,y), radius u
    SCNewYearTri,      // corners (x,y), (u,v), (width,height)
    SCNewYearWash,     // rect (x,y,u,v), vertical gradient rgb to endRGB
    SCNewYearLimit = 4096,
    SCNewYearSeconds = 6
};

typedef struct {
    int32_t kind;
    uint32_t rgb;
    float alpha, x, y, u, v, width, height;
    uint32_t endRGB;
} SCNewYearMark;

// Use a local Gregorian calendar. December looks forward to January.
int32_t sc_new_year_number(int32_t year, int32_t month);
// Returns the number written, never more than capacity. A nonzero burstOnly
// omits the scenic artwork and lettering for a transparent fireworks effect.
int32_t sc_new_year_draw(SCNewYearMark *dest, int32_t capacity, double seconds, int32_t year, int32_t burstOnly);

#ifdef __cplusplus
}
#endif
#endif
