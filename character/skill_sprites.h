// Written by tools/make_effect_sheets.py: change the frames there, not
// here.
//
// Where the frames of every picture of the skills are in
// resources/effects.png: the first cell, the size of a cell, how many
// frames there are and how many to a line, and whether a frame stands on
// the lower edge of its cell (else it is in its middle).
// Included by skill_fx.c only.

static const SpriteArea SPRITE_AREAS[SKILL_SPRITE_COUNT] = {
    [SKILL_SPRITE_FIRE_RING] = {0, 0, 152, 152, 18, 13, false},
    [SKILL_SPRITE_EXPLOSION] = {0, 304, 112, 92, 8, 8, true},
    [SKILL_SPRITE_LAVA_BLAST] = {0, 396, 73, 65, 8, 8, true},
    [SKILL_SPRITE_DUST_RING] = {0, 461, 116, 77, 7, 7, false},
    [SKILL_SPRITE_HIT] = {0, 538, 47, 54, 9, 9, false},
    [SKILL_SPRITE_STRIKE] = {0, 592, 71, 84, 7, 7, false},
    [SKILL_SPRITE_LIGHT_BALL] = {0, 676, 154, 103, 6, 6, false},
    [SKILL_SPRITE_BLUE_FIRE] = {0, 779, 181, 186, 10, 10, true},
    [SKILL_SPRITE_FLAME] = {0, 965, 181, 186, 8, 8, true},
    [SKILL_SPRITE_CLAW] = {0, 1151, 111, 108, 10, 10, true},
    [SKILL_SPRITE_FLASH_SIGN] = {0, 1259, 89, 86, 6, 6, false},
    [SKILL_SPRITE_IMPACT_DUST] = {0, 1345, 91, 78, 6, 6, false},
    [SKILL_SPRITE_POISON] = {0, 1423, 117, 95, 9, 9, true},
    [SKILL_SPRITE_CRACKS] = {0, 1518, 155, 78, 5, 5, false},
    [SKILL_SPRITE_RINGS] = {0, 1596, 42, 61, 12, 12, false},
    [SKILL_SPRITE_SPIKE] = {0, 1657, 224, 159, 1, 1, false},
    [SKILL_SPRITE_FIREBALL] = {0, 1816, 42, 64, 6, 6, false},
    [SKILL_SPRITE_ROCK] = {0, 1880, 94, 94, 6, 6, false},
    [SKILL_SPRITE_THUNDER_BALL] = {0, 1974, 80, 80, 6, 6, false},
    [SKILL_SPRITE_LIGHTNING] = {0, 2054, 98, 264, 5, 5, true},
    [SKILL_SPRITE_ICE_SHARD] = {0, 2318, 30, 85, 4, 4, false},
    [SKILL_SPRITE_RAINBOW] = {0, 2403, 64, 64, 17, 17, false},
    [SKILL_SPRITE_WOLF] = {0, 2467, 69, 72, 4, 4, false},
    [SKILL_SPRITE_WINGS] = {0, 2539, 132, 131, 3, 3, false},
    [SKILL_SPRITE_ANGEL] = {0, 2670, 106, 122, 4, 4, true},
    [SKILL_SPRITE_FEATHER] = {0, 2792, 23, 17, 16, 16, false},
    [SKILL_SPRITE_CHERUB] = {0, 2809, 40, 47, 6, 6, false},
    [SKILL_SPRITE_FIST] = {0, 2856, 40, 31, 2, 2, false},
};
