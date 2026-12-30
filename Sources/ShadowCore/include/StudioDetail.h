#ifndef SHADOW_STUDIO_DETAIL_H
#define SHADOW_STUDIO_DETAIL_H
#include "ShadowCore.h"
#ifdef __cplusplus
extern "C" {
#endif

// Version 4 stock-template designs. All angles and lengths are signed percentages.
// L = anatomical left (+X, screen right from the front). RGB -1 means automatic.
typedef struct {
    int32_t eyeL, eyeR;                 // 0 inherit 3D pair, 1 round, 2 oval, 3 almond, 4 soft square, 5 droopy
    int32_t pupil, brow, lash;           // pupil 0 round, 1 slit, 2 heart, 3 star, 4 wide
                                         // brow 0 none, 1 soft, 2 bold, 3 curious, 4 earnest; lashes 0..3
    int32_t browColor;
    int32_t earL, earR;                 // 0 natural, 1 point, 2 round, 3 fold, 4 sweep
    int32_t lengthL, lengthR, tiltL, tiltR;  // -100...100
    int32_t fur, earTufts, cheekTufts;   // 0...100
    int32_t mane, hair;                 // 0...3 off, ruff, full, tousled; 0...4 off, sweep, crest, bob, curls
    int32_t furColor, hairColor;
    int32_t bounce;                     // 0...100
} SCStudioDetail;
enum { SCDecalLimit = 32 };
typedef struct {
    int32_t mount, shape, x, y, size, color; // mount 1..4, shape 0 dot, 1 heart, 2 star, 3 stripe
} SCDecal; // x,y -100...100, size 20...160, color 0..0xffffff

int32_t sc_detail_valid(SCStudioDetail, const SCDecal *, int32_t decalCount);
// Call once after sc_creator_face. Never pass the immutable model vertices.
int32_t sc_detail_fit(const SCModel *, SCStudioDetail, SCVertex *fitted, int32_t count);
// Use in place of the ordinary functions for designs with detail. These kits
// use the same output format, ownership and corresponding free functions.
// Make the face kit even without custom eyes for brows, tufts, mane or hair.
SCFaceKit *sc_detail_face(const SCModel *, SCFaceParts, SCStudioDetail, const SCVertex *fitted,
                          int32_t count, SCMemeMesh *out);
SCWearKit *sc_detail_wear(const SCModel *, const SCWearPart *, int32_t partCount,
                          const SCVertex *fitted, int32_t count, SCStudioDetail,
                          const SCDecal *, int32_t decalCount, SCMemeMesh *out);
// offset = screen position minus portrait anchor, in the same units as span.
// ink receives mount-relative x and y in -100..100. Use the kits-only pose.
// Pick works on ordinary or detailed wear kits. Decal order is the supplied
// array order, including dormant decals. A hidden or floating mark returns 0.
int32_t sc_detail_pick(const SCWearKit *, const SCPortrait *kitsOnly, double faceWidth,
                       int32_t mount, SCPoint offset, SCPoint *ink);
int32_t sc_detail_decal_anchor(const SCWearKit *, int32_t decalIndex, SCVertex *anchor);
// Keep sc_face_pose in the usual place. AFTER drawing body, muzzle and ordinary
// costumes, give a private copy of that pose to this function for the two kits
// above only. Temporary slots 49..63 overlap the original dog's tongue.
void sc_detail_pose(const SCModel *, SCStudioDetail, SCPortrait *kitsOnly);

#ifdef __cplusplus
}
#endif
#endif
