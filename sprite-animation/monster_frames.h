// Frame tables for the monster spritesheets in resources/.
// Frame rectangles were measured from the transparent gaps between sprites.
//
// Some effects (the Muspellskoll death flames and the Pyuriel attack effects) are drawn on an
// opaque black background in the sheets: that background has to be turned into transparency
// before they can be drawn over a scene.
//
// Every animation exists facing front and back. Front frames face left; see
// monsterBackFacesRight for which way each sheet draws its back frames.

#ifndef MONSTER_FRAMES_H
#define MONSTER_FRAMES_H

#include <stdbool.h>

#define MONSTERS                 2
#define MONSTER_ANIMATIONS       4
#define MONSTER_FACINGS          2      // Front and back
#define MAX_MONSTER_FRAMES       7

typedef enum MonsterId { MONSTER_MUSPELLSKOLL = 0, MONSTER_PYURIEL } MonsterId;

typedef enum MonsterAnimation { MONSTER_STAND = 0, MONSTER_WALK, MONSTER_ATTACK, MONSTER_HURT } MonsterAnimation;

// origin: x offset inside the frame that is drawn on the monster's vertical axis
typedef struct MonsterFrame { short x, y, width, height, origin; } MonsterFrame;
typedef struct EffectFrame { short x, y, width, height; } EffectFrame;
typedef struct EffectPoint { short x, y; } EffectPoint;

static const char *monsterTextureFiles[MONSTERS] = {
    "resources/monster-muspellskoll.png",
    "resources/monster-pyuriel.png",
};

// Back frames face right on some sheets and left on others
static const bool monsterBackFacesRight[MONSTERS] = { true, false };

// Frames of each animation: [monster][animation], 0 where the sheet has no such animation
static const int monsterFrameCount[MONSTERS][MONSTER_ANIMATIONS] = {
    { 3, 4, 3, 0 },
    { 6, 6, 7, 5 },
};

// [monster][animation][facing][frame]
static const MonsterFrame monsterFrames[MONSTERS][MONSTER_ANIMATIONS][MONSTER_FACINGS][MAX_MONSTER_FRAMES] = {
    {
        {   // Standing
            { { 20, 25, 109, 99, 41 }, { 167, 24, 116, 102, 50 }, { 317, 24, 116, 102, 51 } },
            { { 470, 25, 110, 100, 42 }, { 615, 34, 120, 81, 57 }, { 765, 34, 120, 81, 57 } },
        },
        {   // Walking
            { { 17, 173, 116, 104, 46 }, { 166, 176, 118, 97, 53 }, { 308, 187, 133, 75, 68 }, { 458, 178, 133, 93, 54 } },
            { { 13, 334, 120, 78, 58 }, { 162, 331, 121, 84, 58 }, { 334, 328, 112, 96, 42 }, { 469, 333, 142, 86, 61 } },
        },
        {   // Attack
            { { 21, 475, 125, 96, 55 }, { 171, 477, 125, 91, 54 }, { 352, 470, 107, 101, 50 } },
            { { 499, 474, 128, 95, 56 }, { 648, 477, 129, 89, 61 }, { 820, 475, 106, 81, 43 } },
        },
        { { { 0 } } },    // No hurt and dying frames on this sheet
    },
    {
        {   // Standing
            { { 18, 30, 86, 108, 40 }, { 168, 23, 86, 121, 39 }, { 318, 15, 86, 137, 39 }, { 468, 14, 86, 139, 39 }, { 619, 13, 84, 142, 37 }, { 769, 19, 84, 129, 37 } },
            { { 24, 201, 74, 105, 38 }, { 174, 192, 74, 124, 37 }, { 324, 188, 74, 132, 37 }, { 473, 187, 75, 133, 38 }, { 623, 186, 75, 136, 39 }, { 776, 192, 69, 124, 33 } },
        },
        {   // Walking
            { { 14, 369, 94, 110, 46 }, { 171, 359, 79, 129, 34 }, { 321, 357, 79, 134, 35 }, { 474, 363, 73, 121, 31 }, { 621, 367, 80, 113, 35 }, { 770, 371, 82, 105, 35 } },
            { { 27, 538, 68, 111, 37 }, { 177, 536, 67, 116, 35 }, { 325, 535, 71, 118, 36 }, { 476, 532, 69, 123, 36 }, { 628, 542, 66, 103, 36 }, { 779, 542, 64, 103, 28 } },
        },
        {   // Attack
            { { 23, 820, 81, 106, 38 }, { 173, 816, 81, 114, 39 }, { 293, 822, 93, 108, 43 }, { 442, 820, 95, 111, 45 }, { 591, 819, 98, 113, 48 }, { 742, 818, 96, 115, 46 }, { 897, 834, 86, 84, 37 } },
            { { 29, 996, 70, 109, 34 }, { 155, 986, 68, 115, 32 }, { 296, 989, 86, 110, 43 }, { 443, 987, 92, 113, 47 }, { 591, 986, 96, 115, 49 }, { 742, 985, 94, 117, 48 }, { 905, 1000, 67, 88, 30 } },
        },
        {   // Hurt and dying
            { { 18, 1151, 91, 128, 42 }, { 168, 1149, 92, 131, 43 }, { 319, 1160, 90, 110, 41 }, { 462, 1167, 104, 95, 46 }, { 612, 1168, 104, 94, 46 } },
            { { 17, 1333, 71, 103, 32 }, { 155, 1333, 73, 105, 33 }, { 306, 1335, 71, 101, 31 }, { 447, 1343, 90, 86, 41 }, { 597, 1343, 90, 85, 42 } },
        },
    },
};

#define MUSPELLSKOLL_EFFECTS_TOP     610     // First row of the effects area drawn on opaque black
#define MUSPELLSKOLL_FLAME_FRAMES   14

// Flames the Muspellskoll burns up into, in playing order. Every frame has the same size and
// is centered on its flame, on an opaque black background
static const EffectFrame muspellskollFlameFrames[MUSPELLSKOLL_FLAME_FRAMES] = {
    { 9, 721, 176, 180 }, { 198, 721, 176, 180 }, { 388, 723, 176, 180 }, { 601, 730, 176, 180 }, { 790, 730, 176, 180 },
    { 10, 959, 176, 180 }, { 200, 959, 176, 180 }, { 393, 963, 176, 180 }, { 584, 962, 176, 180 }, { 773, 962, 176, 180 },
    { 16, 1189, 176, 180 }, { 206, 1187, 176, 180 }, { 395, 1189, 176, 180 }, { 614, 1189, 176, 180 },
};

#define MUSPELLSKOLL_SMALL_FLAME_FRAMES   8

// Small flames that burn on the back and tail of the Muspellskoll, on the black background
static const EffectFrame muspellskollSmallFlameFrames[MUSPELLSKOLL_SMALL_FLAME_FRAMES] = {
    { 6, 628, 44, 48 }, { 61, 629, 44, 48 }, { 116, 629, 44, 48 }, { 171, 628, 44, 48 }, { 227, 629, 44, 48 }, { 282, 629, 44, 48 }, { 334, 630, 44, 48 }, { 390, 629, 44, 48 },
};

// Points on each body frame where the small flames burn: [animation][facing][frame][0 = back, 1 = tail]
static const EffectPoint muspellskollFlamePoints[MONSTER_ANIMATIONS - 1][MONSTER_FACINGS][4][2] = {
    {   // Standing
        { { { 65, 6 }, { 103, 16 } }, { { 69, 10 }, { 110, 13 } }, { { 69, 10 }, { 110, 13 } } },
        { { { 44, 20 }, { 6, 62 } }, { { 48, 6 }, { 6, 25 } }, { { 48, 8 }, { 6, 25 } } },
    },
    {   // Walking
        { { { 69, 18 }, { 110, 35 } }, { { 70, 3 }, { 112, 18 } }, { { 79, 7 }, { 127, 32 } }, { { 79, 18 }, { 127, 49 } } },
        { { { 48, 10 }, { 6, 39 } }, { { 48, 4 }, { 6, 25 } }, { { 44, 22 }, { 6, 63 } }, { { 56, 21 }, { 6, 60 } } },
    },
    {   // Attack
        { { { 75, 20 }, { 119, 5 } }, { { 75, 20 }, { 119, 11 } }, { { 64, 15 }, { 101, 27 } } },
        { { { 51, 21 }, { 6, 34 } }, { { 51, 16 }, { 6, 25 } }, { { 42, 5 }, { 6, 43 } } },
    },
};

#define PYURIEL_EFFECTS_TOP        1460     // First row of the effects area drawn on opaque black
#define PYURIEL_DUST_FRAMES           3
#define PYURIEL_BURST_FRAMES          5

// Dust ring kicked up while walking, on a transparent background like the body frames
static const EffectFrame pyurielDustFrames[PYURIEL_DUST_FRAMES] = { { 28, 701, 103, 69 }, { 177, 699, 106, 73 }, { 323, 699, 114, 73 } };

// Attack effects, on the black background: a burst that fades out, a magic circle and a glow
static const EffectFrame pyurielBurstFrames[PYURIEL_BURST_FRAMES] = { { 7, 1558, 60, 60 }, { 87, 1558, 60, 60 }, { 177, 1558, 60, 60 }, { 267, 1558, 60, 60 }, { 357, 1558, 60, 60 } };
static const EffectFrame pyurielCircleFrame = { 434, 1479, 243, 226 };
static const EffectFrame pyurielGlowFrame = { 700, 1522, 131, 131 };

#endif // MONSTER_FRAMES_H
