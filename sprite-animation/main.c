/*******************************************************************************************
*
*   raylib [textures] example - sprite animation
*
*   A character built from two spritesheets (a body and a head) that walks in 8 directions
*   and can sit, attack, take damage, pick things up and die. The body sheet depends on the
*   character's class and gender, the head sheet only on the gender.
*
*   Two monsters stand in the scene, turn to face the character and loop one of their animations.
*   The Muspellskoll has small flames on its back and tail, and no dying frames: it burns up
*   into flames. The Pyuriel kicks up dust
*   while walking and attacks with a magic circle and a burst. The sheets draw most of these
*   effects on a black background, which is turned into transparency when they are loaded.
*   Based on the raylib sprite animation example by Ramon Santamaria (@raysan5),
*   licensed under an unmodified zlib/libpng license.
*
********************************************************************************************/

#include "raylib.h"

#include "sprite_frames.h"
#include "monster_frames.h"

#define SPRITE_SCALE       2.0f     // On-screen scale of the character
#define WALK_SPEED       140.0f     // Movement speed in pixels per second
#define WALK_FRAME_RATE      10     // Walk cycle frames shown per second
#define ATTACK_FRAME_RATE    12     // Attack frames shown per second
#define DAMAGE_FRAME_RATE     8     // Damage frames shown per second
#define PICKUP_FRAME_RATE     6     // Pickup frames shown per second
#define MONSTER_FRAME_RATE    8     // Monster frames shown per second

#define MUSPELLSKOLL_BODY_BURN_FRAMES    5      // Flame frames during which the body is still visible
#define MUSPELLSKOLL_FLAME_HEIGHT    45.0f      // Height of the center of the flames above the feet, in sheet pixels
#define MUSPELLSKOLL_SMALL_FLAME_LIFT 0.3f      // How far the small flames rise above their point, as a fraction of their height

#define PYURIEL_CIRCLE_SCALE          0.7f      // Size of the magic circle relative to the other sprites
#define PYURIEL_CIRCLE_FLATTEN       0.45f      // Vertical squash that lays the magic circle on the ground
#define PYURIEL_BURST_REACH          70.0f      // Distance of the burst from the monster, in sheet pixels
#define PYURIEL_BURST_HEIGHT_FRONT   35.0f      // Height of the burst above the feet when facing front, in sheet pixels
#define PYURIEL_BURST_HEIGHT_BACK    70.0f      // Height of the burst above the feet when facing back, in sheet pixels

typedef enum Direction { DIR_S = 0, DIR_SW, DIR_W, DIR_NW, DIR_N, DIR_NE, DIR_E, DIR_SE } Direction;

typedef enum Gender { GENDER_MALE = 0, GENDER_FEMALE } Gender;

typedef enum CharacterClass { CLASS_APPRENTICE = 0, CLASS_THIEF, CLASS_ASSASSIN } CharacterClass;

typedef enum CharacterState { STATE_STAND = 0, STATE_WALK, STATE_SIT, STATE_ATTACK, STATE_DAMAGE, STATE_PICKUP, STATE_DEAD } CharacterState;

// Draw body and head so that the character's feet rest on the given position
// NOTE: bodySheet is class*2 + gender, the index used by the body tables in sprite_frames.h
// NOTE: frame is only used by the animated states (walk, attack, damage, pickup and dead)
static void DrawCharacter(Texture2D bodyTexture, Texture2D headTexture, int bodySheet, Gender gender, int hairstyle,
                          Direction direction, CharacterState state, int frame, Vector2 feet, float scale)
{
    // The sheets only hold S, SW, W, NW and N: the east-facing directions are those frames mirrored
    bool mirrored = (direction > DIR_N);
    int stored = mirrored? (8 - direction) : direction;

    // Attack, damage, pickup and dead frames only exist facing front (SW) and back (NW)
    int facing = (stored >= DIR_NW)? 1 : 0;
    int headDirection = stored;

    bool lying = false;             // Dead on the ground: the head uses its own frames

    BodyFrame body = { 0 };

    switch (state)
    {
        case STATE_WALK: body = bodyWalkFrames[bodySheet][stored][frame]; break;
        case STATE_SIT: body = bodySitFrames[bodySheet][stored]; break;
        case STATE_ATTACK:
        {
            body = bodyAttackFrames[bodySheet][facing][frame];
            headDirection = (facing == 1)? DIR_NW : DIR_SW;
        } break;
        case STATE_DAMAGE:
        {
            body = bodyDamageFrames[bodySheet][facing][frame];
            headDirection = (facing == 1)? DIR_NW : DIR_SW;
        } break;
        case STATE_PICKUP:
        {
            body = bodyPickupFrames[bodySheet][facing][frame];
            headDirection = (facing == 1)? DIR_NW : DIR_SW;
        } break;
        case STATE_DEAD:
        {
            // Recoil through the damage frames first, then stay down
            if (frame < DAMAGE_FRAMES) body = bodyDamageFrames[bodySheet][facing][frame];
            else { body = bodyDeadFrames[bodySheet][facing]; lying = true; }

            headDirection = (facing == 1)? DIR_NW : DIR_SW;
        } break;
        default: body = bodyIdleFrames[bodySheet][stored]; break;
    }

    HeadFrame head = headFrames[gender][hairstyle][headDirection];

    if (lying) head = headDeadFrames[gender][hairstyle][facing];
    else if (state == STATE_PICKUP) head = headPickupFrames[gender][hairstyle][facing][pickupHeadFrame[frame]];   // Head bows with the body

    // Some sheets draw their pickup body frames facing the other way: those are mirrored back,
    // the head is not
    bool bodyMirrored = mirrored;
    if ((state == STATE_PICKUP) && pickupDrawnFacingRight[bodySheet][facing]) bodyMirrored = !mirrored;

    // Body: feet on the ground, frame origin on the character's vertical axis
    int origin = bodyMirrored? (body.width - body.origin) : body.origin;
    Rectangle bodySource = { (float)body.x, (float)body.y, (bodyMirrored? -1.0f : 1.0f)*body.width, (float)body.height };   // A negative source width draws the frame mirrored
    Rectangle bodyDest = { feet.x - origin*scale, feet.y - body.height*scale, body.width*scale, body.height*scale };
    DrawTexturePro(bodyTexture, bodySource, bodyDest, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);

    // Head: upright heads sit over the neck of the body frame and overlap it, bowed and lying
    // heads are centered on the point measured for that frame
    bool headCentered = (lying || (state == STATE_PICKUP));
    float neckX = bodyDest.x + (bodyMirrored? (body.width - body.neckX) : body.neckX)*scale;
    float neckY = bodyDest.y + body.neckY*scale;
    Rectangle headSource = { (float)head.x, (float)head.y, (mirrored? -1.0f : 1.0f)*head.width, (float)head.height };
    float headTop = headCentered? (neckY - head.height*scale/2.0f) : (neckY - headRise[bodySheet]*scale);
    Rectangle headDest = { neckX - head.width*scale/2.0f, headTop, head.width*scale, head.height*scale };
    DrawTexturePro(headTexture, headSource, headDest, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);
}

// Draw a monster so that its feet rest on the given position
// NOTE: frame can be any running counter, it wraps to the length of the animation
static void DrawMonster(Texture2D texture, int monster, MonsterAnimation animation, int frame,
                        bool back, bool faceRight, Vector2 feet, float scale)
{
    // A sheet without the requested animation keeps the monster standing
    if (monsterFrameCount[monster][animation] == 0) animation = MONSTER_STAND;

    MonsterFrame sprite = monsterFrames[monster][animation][back? 1 : 0][frame%monsterFrameCount[monster][animation]];

    // Front frames are drawn facing left, back frames depend on the sheet
    bool drawnFacingRight = (back && monsterBackFacesRight[monster]);
    bool mirrored = (faceRight != drawnFacingRight);

    int origin = mirrored? (sprite.width - sprite.origin) : sprite.origin;
    Rectangle source = { (float)sprite.x, (float)sprite.y, (mirrored? -1.0f : 1.0f)*sprite.width, (float)sprite.height };
    Rectangle dest = { feet.x - origin*scale, feet.y - sprite.height*scale, sprite.width*scale, sprite.height*scale };
    DrawTexturePro(texture, source, dest, (Vector2){ 0.0f, 0.0f }, 0.0f, WHITE);
}

// Load a spritesheet whose effects are drawn on an opaque black background, from the given row down,
// turning that background into transparency: every pixel there becomes as opaque as it is bright
static Texture2D LoadEffectsTexture(const char *fileName, int effectsTop)
{
    Image image = LoadImage(fileName);
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

    Color *pixels = (Color *)image.data;

    for (int i = effectsTop*image.width; i < image.width*image.height; i++)
    {
        Color pixel = pixels[i];
        int brightness = pixel.r;

        if (pixel.g > brightness) brightness = pixel.g;
        if (pixel.b > brightness) brightness = pixel.b;

        if (brightness > 0)
        {
            // Scale the color back up so that blending it at this opacity gives the original light
            pixel.r = (unsigned char)(pixel.r*255/brightness);
            pixel.g = (unsigned char)(pixel.g*255/brightness);
            pixel.b = (unsigned char)(pixel.b*255/brightness);
        }

        pixel.a = (unsigned char)brightness;
        pixels[i] = pixel;
    }

    Texture2D texture = LoadTextureFromImage(image);
    UnloadImage(image);

    return texture;
}

// Draw an effect frame centered on a position, with separate horizontal and vertical scales
static void DrawEffectFrame(Texture2D texture, EffectFrame effect, Vector2 center, float scaleX, float scaleY, Color tint)
{
    Rectangle source = { (float)effect.x, (float)effect.y, (float)effect.width, (float)effect.height };
    Rectangle dest = { center.x - effect.width*scaleX/2.0f, center.y - effect.height*scaleY/2.0f,
                       effect.width*scaleX, effect.height*scaleY };

    DrawTexturePro(texture, source, dest, (Vector2){ 0.0f, 0.0f }, 0.0f, tint);
}

// Draw one frame of the flames the Muspellskoll burns up into, over the monster standing on the given position
// NOTE: effectsTexture must come from LoadEffectsTexture(), the flames have a black background in the sheet
static void DrawMuspellskollFlames(Texture2D effectsTexture, int frame, Vector2 feet, float scale)
{
    Vector2 center = { feet.x, feet.y - MUSPELLSKOLL_FLAME_HEIGHT*scale };

    DrawEffectFrame(effectsTexture, muspellskollFlameFrames[frame%MUSPELLSKOLL_FLAME_FRAMES], center, scale, scale, WHITE);
}

// Draw the small flames that burn on the back and tail of the Muspellskoll, over a body drawn by DrawMonster()
// with the same arguments
// NOTE: effectsTexture must come from LoadEffectsTexture(). The animation must be one the sheet has body frames for
static void DrawMuspellskollSmallFlames(Texture2D effectsTexture, MonsterAnimation animation, int frame,
                                        bool back, bool faceRight, Vector2 feet, float scale)
{
    int bodyFrame = frame%monsterFrameCount[MONSTER_MUSPELLSKOLL][animation];
    MonsterFrame sprite = monsterFrames[MONSTER_MUSPELLSKOLL][animation][back? 1 : 0][bodyFrame];

    // Same placement as DrawMonster(): find where the frame's left edge and top are on screen
    bool drawnFacingRight = (back && monsterBackFacesRight[MONSTER_MUSPELLSKOLL]);
    bool mirrored = (faceRight != drawnFacingRight);
    float left = feet.x - (mirrored? (sprite.width - sprite.origin) : sprite.origin)*scale;
    float top = feet.y - sprite.height*scale;

    for (int i = 0; i < 2; i++)
    {
        EffectPoint point = muspellskollFlamePoints[animation][back? 1 : 0][bodyFrame][i];
        EffectFrame flame = muspellskollSmallFlameFrames[(frame + i*3)%MUSPELLSKOLL_SMALL_FLAME_FRAMES];   // Out of step with each other

        // Flames rise from their point: draw them with their base on it
        Vector2 center = { left + (mirrored? (sprite.width - point.x) : point.x)*scale,
                           top + (point.y - flame.height*MUSPELLSKOLL_SMALL_FLAME_LIFT)*scale };

        DrawEffectFrame(effectsTexture, flame, center, scale, scale, WHITE);
    }
}

// Draw the Pyuriel effects that lie on the ground, under the monster: the dust ring while it walks,
// the magic circle and its glow while it attacks
// NOTE: frame can be any running counter. The dust is in the monster texture, the attack effects
// have a black background in the sheet and need the texture from LoadEffectsTexture()
static void DrawPyurielGroundEffects(Texture2D monsterTexture, Texture2D effectsTexture, MonsterAnimation animation,
                                     int frame, Vector2 feet, float scale)
{
    if (animation == MONSTER_WALK)
    {
        // One ring spreads out with every step: the walk cycle has two steps
        DrawEffectFrame(monsterTexture, pyurielDustFrames[frame%PYURIEL_DUST_FRAMES], feet, scale, scale, WHITE);
    }
    else if (animation == MONSTER_ATTACK)
    {
        int attackFrame = frame%monsterFrameCount[MONSTER_PYURIEL][MONSTER_ATTACK];

        // The circle fades in while the attack charges and fades out on the last frame
        float opacity = 1.0f;

        if (attackFrame == 0) opacity = 0.35f;
        else if (attackFrame == 1) opacity = 0.7f;
        else if (attackFrame == monsterFrameCount[MONSTER_PYURIEL][MONSTER_ATTACK] - 1) opacity = 0.5f;

        // The sheet draws the circle face-on: squash it to lay it on the ground
        float flat = scale*PYURIEL_CIRCLE_FLATTEN;

        DrawEffectFrame(effectsTexture, pyurielGlowFrame, feet, scale, flat, Fade(WHITE, opacity*0.6f));
        DrawEffectFrame(effectsTexture, pyurielCircleFrame, feet, scale*PYURIEL_CIRCLE_SCALE, flat*PYURIEL_CIRCLE_SCALE, Fade(WHITE, opacity));
    }
}

// Draw the burst of the Pyuriel attack in front of the monster, once the attack has charged
static void DrawPyurielBurst(Texture2D effectsTexture, int frame, bool back, bool faceRight, Vector2 feet, float scale)
{
    int attackFrame = frame%monsterFrameCount[MONSTER_PYURIEL][MONSTER_ATTACK];
    int burstFrame = attackFrame - (monsterFrameCount[MONSTER_PYURIEL][MONSTER_ATTACK] - PYURIEL_BURST_FRAMES);

    if (burstFrame < 0) return;     // Still charging

    // The burst appears where the monster is facing: to its side, lower when facing front
    Vector2 center = { feet.x + (faceRight? 1.0f : -1.0f)*PYURIEL_BURST_REACH*scale,
                       feet.y - (back? PYURIEL_BURST_HEIGHT_BACK : PYURIEL_BURST_HEIGHT_FRONT)*scale };

    DrawEffectFrame(effectsTexture, pyurielBurstFrames[burstFrame], center, scale, scale, WHITE);
}

//------------------------------------------------------------------------------------
// Program main entry point
//------------------------------------------------------------------------------------
int main(void)
{
    // Initialization
    //--------------------------------------------------------------------------------------
    const int screenWidth = 1000;
    const int screenHeight = 600;

    InitWindow(screenWidth, screenHeight, "raylib [textures] example - sprite animation");

    // NOTE: Textures MUST be loaded after Window initialization (OpenGL context is required)
    // Body sheets in the order used by sprite_frames.h: class*2 + gender
    Texture2D bodyTextures[BODY_SHEETS] = {
        LoadTexture("resources/male-apprentice.png"),
        LoadTexture("resources/female-apprentice.png"),
        LoadTexture("resources/male-thief.png"),
        LoadTexture("resources/female-thief.png"),
        LoadTexture("resources/male-assassin.png"),
        LoadTexture("resources/female-assassin.png")
    };
    Texture2D headTextures[2] = {
        LoadTexture("resources/male-head.png"),
        LoadTexture("resources/female-head.png")
    };

    const char *classNames[3] = { "APPRENTICE", "THIEF", "ASSASSIN" };

    Texture2D monsterTextures[MONSTERS] = { 0 };
    for (int i = 0; i < MONSTERS; i++) monsterTextures[i] = LoadTexture(monsterTextureFiles[i]);

    // Copies of the monster sheets whose effects on black are transparent instead
    Texture2D flamesTexture = LoadEffectsTexture(monsterTextureFiles[MONSTER_MUSPELLSKOLL], MUSPELLSKOLL_EFFECTS_TOP);
    Texture2D pyurielEffectsTexture = LoadEffectsTexture(monsterTextureFiles[MONSTER_PYURIEL], PYURIEL_EFFECTS_TOP);

    const char *monsterAnimationNames[MONSTER_ANIMATIONS] = { "STANDING", "WALKING", "ATTACK", "HURT AND DYING" };
    const Vector2 monsterPositions[MONSTERS] = { { 230.0f, 420.0f }, { 790.0f, 420.0f } };     // Position of the feet

    MonsterAnimation monsterAnimation = MONSTER_STAND;
    int monsterFrame = 0;           // Running frame counter shared by the monsters
    float monsterTimer = 0.0f;

    // Direction faced for each combination of vertical and horizontal input: [dy + 1][dx + 1]
    const Direction directionFromInput[3][3] = {
        { DIR_NW, DIR_N, DIR_NE },
        { DIR_W,  DIR_S, DIR_E  },      // The middle entry (no input) is never used
        { DIR_SW, DIR_S, DIR_SE }
    };

    Vector2 position = { screenWidth/2.0f, screenHeight/2.0f + 150.0f };   // Position of the feet
    Direction direction = DIR_S;
    Gender gender = GENDER_MALE;
    CharacterClass characterClass = CLASS_APPRENTICE;
    int hairstyle = 0;

    CharacterState state = STATE_STAND;
    int frame = 0;                  // Current frame of the walk, attack or damage animation
    float frameTimer = 0.0f;

    SetTargetFPS(60);               // Set our game to run at 60 frames-per-second
    //--------------------------------------------------------------------------------------

    // Main game loop
    while (!WindowShouldClose())    // Detect window close button or ESC key
    {
        // Update
        //----------------------------------------------------------------------------------
        float deltaTime = GetFrameTime();

        if (IsKeyPressed(KEY_TAB))
        {
            gender = (gender == GENDER_MALE)? GENDER_FEMALE : GENDER_MALE;
            hairstyle %= hairstyleCount[gender];
        }

        if (IsKeyPressed(KEY_ONE)) characterClass = CLASS_APPRENTICE;
        else if (IsKeyPressed(KEY_TWO)) characterClass = CLASS_THIEF;
        else if (IsKeyPressed(KEY_THREE)) characterClass = CLASS_ASSASSIN;

        int bodySheet = characterClass*2 + gender;

        // The attack has a different number of frames on each body sheet: restart it if the
        // sheet changed to one with fewer frames than the one being shown
        if ((state == STATE_ATTACK) && (frame >= attackFrameCount[bodySheet])) frame = 0;

        if (IsKeyPressed(KEY_C)) hairstyle = (hairstyle + 1)%hairstyleCount[gender];

        // Dying interrupts anything; pressing the key again brings the character back to life
        if (IsKeyPressed(KEY_D))
        {
            state = (state == STATE_DEAD)? STATE_STAND : STATE_DEAD;
            frame = 0;
            frameTimer = 0.0f;
        }

        // Attack, damage and pickup play once from the first frame and cannot be interrupted
        bool busy = ((state == STATE_ATTACK) || (state == STATE_DAMAGE) || (state == STATE_PICKUP));

        if (!busy && (state != STATE_DEAD))
        {
            if (IsKeyPressed(KEY_SPACE)) { state = STATE_ATTACK; frame = 0; frameTimer = 0.0f; }
            else if (IsKeyPressed(KEY_H)) { state = STATE_DAMAGE; frame = 0; frameTimer = 0.0f; }
            else if (IsKeyPressed(KEY_P)) { state = STATE_PICKUP; frame = 0; frameTimer = 0.0f; }
            else if (IsKeyPressed(KEY_INSERT)) state = (state == STATE_SIT)? STATE_STAND : STATE_SIT;   // Sit down or stand up

            busy = ((state == STATE_ATTACK) || (state == STATE_DAMAGE) || (state == STATE_PICKUP));
        }

        if (state == STATE_DEAD)
        {
            // Recoil through the damage frames, then stay down on the frame after them
            if (frame < DAMAGE_FRAMES)
            {
                frameTimer += deltaTime;

                if (frameTimer >= 1.0f/DAMAGE_FRAME_RATE)
                {
                    frameTimer = 0.0f;
                    frame++;
                }
            }
        }
        else if (busy)
        {
            int frameCount = DAMAGE_FRAMES;
            int frameRate = DAMAGE_FRAME_RATE;

            if (state == STATE_ATTACK) { frameCount = attackFrameCount[bodySheet]; frameRate = ATTACK_FRAME_RATE; }
            else if (state == STATE_PICKUP) { frameCount = PICKUP_FRAMES; frameRate = PICKUP_FRAME_RATE; }

            frameTimer += deltaTime;

            if (frameTimer >= 1.0f/frameRate)
            {
                frameTimer = 0.0f;
                frame++;

                if (frame >= frameCount) { state = STATE_STAND; frame = 0; }
            }
        }
        else
        {
            int dx = (int)IsKeyDown(KEY_RIGHT) - (int)IsKeyDown(KEY_LEFT);
            int dy = (int)IsKeyDown(KEY_DOWN) - (int)IsKeyDown(KEY_UP);

            if ((dx != 0) || (dy != 0))
            {
                // Walking also stands the character up
                if (state != STATE_WALK) { state = STATE_WALK; frame = 0; frameTimer = 0.0f; }

                direction = directionFromInput[dy + 1][dx + 1];

                // Keep the same speed when moving diagonally
                float step = WALK_SPEED*deltaTime*(((dx != 0) && (dy != 0))? 0.7071f : 1.0f);
                position.x += dx*step;
                position.y += dy*step;

                if (position.x < 40.0f) position.x = 40.0f;
                else if (position.x > screenWidth - 40.0f) position.x = screenWidth - 40.0f;

                if (position.y < 260.0f) position.y = 260.0f;
                else if (position.y > screenHeight - 30.0f) position.y = screenHeight - 30.0f;

                // Advance the walk cycle
                frameTimer += deltaTime;

                if (frameTimer >= 1.0f/WALK_FRAME_RATE)
                {
                    frameTimer = 0.0f;
                    frame = (frame + 1)%WALK_FRAMES;
                }
            }
            else if (state == STATE_WALK) { state = STATE_STAND; frame = 0; }
        }

        // Monsters loop their current animation, M switches all of them to the next one
        if (IsKeyPressed(KEY_M))
        {
            monsterAnimation = (MonsterAnimation)((monsterAnimation + 1)%MONSTER_ANIMATIONS);
            monsterFrame = 0;
            monsterTimer = 0.0f;
        }

        monsterTimer += deltaTime;

        if (monsterTimer >= 1.0f/MONSTER_FRAME_RATE)
        {
            monsterTimer = 0.0f;
            monsterFrame++;
        }
        //----------------------------------------------------------------------------------

        // Draw
        //----------------------------------------------------------------------------------
        BeginDrawing();

            ClearBackground(RAYWHITE);

            DrawText("ARROW KEYS to WALK in 8 DIRECTIONS", 20, 20, 10, DARKGRAY);
            DrawText("TAB to SWITCH between MALE and FEMALE", 20, 40, 10, DARKGRAY);
            DrawText(TextFormat("1, 2, 3 to CHANGE CLASS: %s", classNames[characterClass]), 420, 20, 10, DARKGRAY);
            DrawText("P to PICK UP", 420, 40, 10, DARKGRAY);
            DrawText(TextFormat("M to CHANGE MONSTER ANIMATION: %s", monsterAnimationNames[monsterAnimation]), 420, 60, 10, DARKGRAY);
            DrawText(TextFormat("C to CHANGE HAIRSTYLE: %02i/%02i", hairstyle + 1, hairstyleCount[gender]), 20, 60, 10, DARKGRAY);
            DrawText("INSERT to SIT DOWN or STAND UP", 20, 80, 10, DARKGRAY);
            DrawText("SPACE to ATTACK", 20, 100, 10, DARKGRAY);
            DrawText("H to TAKE DAMAGE", 20, 120, 10, DARKGRAY);
            DrawText("D to DIE or COME BACK TO LIFE", 20, 140, 10, DARKGRAY);

            // Draw from the back of the scene to the front: monsters behind the character first,
            // then the character, then the monsters in front of it
            for (int pass = 0; pass < 2; pass++)
            {
                for (int i = 0; i < MONSTERS; i++)
                {
                    bool inFront = (monsterPositions[i].y > position.y);

                    if (inFront == (pass == 1))
                    {
                        // Monsters turn to face the character
                        bool back = (position.y < monsterPositions[i].y);
                        bool faceRight = (position.x > monsterPositions[i].x);

                        if ((i == MONSTER_MUSPELLSKOLL) && (monsterAnimation == MONSTER_HURT))
                        {
                            // Dying: the flames grow over the standing body, then burn out on their own
                            int flameFrame = monsterFrame%MUSPELLSKOLL_FLAME_FRAMES;

                            if (flameFrame < MUSPELLSKOLL_BODY_BURN_FRAMES)
                            {
                                DrawMonster(monsterTextures[i], i, MONSTER_STAND, 0, back, faceRight,
                                            monsterPositions[i], SPRITE_SCALE);
                            }

                            DrawMuspellskollFlames(flamesTexture, flameFrame, monsterPositions[i], SPRITE_SCALE);
                        }
                        else
                        {
                            if (i == MONSTER_PYURIEL)
                            {
                                DrawPyurielGroundEffects(monsterTextures[i], pyurielEffectsTexture, monsterAnimation,
                                                         monsterFrame, monsterPositions[i], SPRITE_SCALE);
                            }

                            DrawMonster(monsterTextures[i], i, monsterAnimation, monsterFrame, back, faceRight,
                                        monsterPositions[i], SPRITE_SCALE);

                            if (i == MONSTER_MUSPELLSKOLL)
                            {
                                DrawMuspellskollSmallFlames(flamesTexture, monsterAnimation, monsterFrame, back, faceRight,
                                                            monsterPositions[i], SPRITE_SCALE);
                            }

                            if ((i == MONSTER_PYURIEL) && (monsterAnimation == MONSTER_ATTACK))
                            {
                                DrawPyurielBurst(pyurielEffectsTexture, monsterFrame, back, faceRight,
                                                 monsterPositions[i], SPRITE_SCALE);
                            }
                        }
                    }
                }

                if (pass == 0)
                {
                    DrawCharacter(bodyTextures[bodySheet], headTextures[gender], bodySheet, gender, hairstyle,
                                  direction, state, frame, position, SPRITE_SCALE);
                }
            }

        EndDrawing();
        //----------------------------------------------------------------------------------
    }

    // De-Initialization
    //--------------------------------------------------------------------------------------
    for (int i = 0; i < BODY_SHEETS; i++) UnloadTexture(bodyTextures[i]);
    for (int i = 0; i < 2; i++) UnloadTexture(headTextures[i]);
    for (int i = 0; i < MONSTERS; i++) UnloadTexture(monsterTextures[i]);
    UnloadTexture(flamesTexture);
    UnloadTexture(pyurielEffectsTexture);

    CloseWindow();                // Close window and OpenGL context
    //--------------------------------------------------------------------------------------

    return 0;
}
