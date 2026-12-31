#ifndef PLAYER_H
#define PLAYER_H

#include "raylib.h"

#include "../animation/animation.h"

// Whether an attack of the player, besides its own tile and the one in
// front, also reaches the two tiles diagonally in front
#define PLAYER_HIT_BOX_IS_WIDE true

// What the player is doing. Each state plays its own animation.
typedef enum {
  PLAYER_IDLE = 0,
  PLAYER_WALK,
  PLAYER_ATTACK, // ends when its animation does
  PLAYER_HURT,   // ends when its animation does
  PLAYER_ROLL,   // ends when its animation does
  PLAYER_STATE_COUNT
} PlayerState;

// The attacks there are pictures of. Every sheet has the swing; the others
// are in the sheets that have a second band of rows under the first (the
// sheets of the jobs, job.h).
typedef enum {
  PLAYER_ATTACK_SWING = 0, // a long blow from over the head
  PLAYER_ATTACK_THRUST,    // a short jab
  PLAYER_ATTACK_SHOOT,     // an arrow let go from a bow
  PLAYER_ATTACK_CAST,      // a spell sent from a staff
  PLAYER_ATTACK_KIND_COUNT
} PlayerAttackKind;

// What a character is told to do this frame: by the keyboard for the player,
// by its own rules for anything else that uses the same body.
typedef struct {
  int directionX; // -1 = left, 0 = none, 1 = right, on screen
  int directionY; // -1 = up, 0 = none, 1 = down, on screen
  bool walk;      // false = only turn to face the direction
  bool attack;    // start an attack
  bool roll;      // start a roll
} PlayerInput;

// The player character: movement, state and sprite animation.
// Treat the fields as read-only outside player.c.
typedef struct {
  Vector2 position; // where the player stands: the middle of its footprint
  Vector2 velocity; // pixels per game frame

  // Width and height of the ground the player takes up, a diamond.
  // Set with PlayerSetFootprint.
  Vector2 footprintSize;

  Texture2D spriteSheet; // the sheet it is drawn from
  Texture2D ownSheet;    // the one PlayerCreate loaded, which it frees
  float frameWidth;  // size of one frame in the sheet
  float frameHeight;
  bool sheetHasMoreAttacks; // the sheet has the band of the other attacks
  float spriteScale; // size on screen / size in the sheet

  int facingRow;  // sheet row of the direction the player faces
  int facingSide; // 1 = as drawn in the sheet, -1 = mirrored (left)

  PlayerState state;
  Animation animation; // playback of the current state's clip

  // True only on the one frame in which an attack lands its blow
  bool isStriking;

  // The blow its attacks are. Set with PlayerSetAttackKind.
  PlayerAttackKind attackKind;

  // How long an attack takes, in seconds: its animation is played faster or
  // slower to fit. 0 = as long as the animation is. Set with
  // PlayerSetAttackSeconds.
  float attackSeconds;

  // A roll in progress: the whole way it covers, on screen, and how much of
  // it is done, 0 (just started) .. 1 (over)
  Vector2 rollTravel;
  float rollProgress;
} Player;

// Loads the sprite sheet. Call after InitWindow.
Player PlayerCreate(Vector2 startPosition);

// Sets the size of the player's footprint, e.g. the top face of one tile.
// The sprite is resized with it: a frame gets a little wider than the
// footprint.
void PlayerSetFootprint(Player *player, Vector2 size);

// Draws the player from another sprite sheet, laid out like its own: e.g.
// the sheet of its job (job.h). A sheet may have 8 more frames after the
// rolling ones, of the thrust: its frames are as wide as they are high, and
// that is how such a sheet is told from one without them. The sheet stays
// the caller's, to unload after the player is done with it. A sheet with id
// 0 gives the player its own sheet back.
void PlayerSetSpriteSheet(Player *player, Texture2D sheet);

// Makes the player's attacks this blow, e.g. the one that goes with the
// weapon in its hand (WeaponAttackKind, weapon.h). An attack under way goes
// on from the same frame of the other blow.
void PlayerSetAttackKind(Player *player, PlayerAttackKind kind);

// The attack the player shows: its attack kind, or the swing where the
// sheet it is drawn from has no frames of the others.
PlayerAttackKind PlayerShownAttack(const Player *player);

// Makes an attack take this many seconds, e.g. the time between two attacks
// that its attack speed allows: the attack animation is played faster or
// slower to fit. 0 = as long as the animation is.
void PlayerSetAttackSeconds(Player *player, float seconds);

// Does what input says, moves the player and picks its frame.
// The footprint stops at the edges of the play area: a convex polygon given
// by its corners, in order around it. Call once per game frame.
void PlayerControl(Player *player, PlayerInput input,
                   const Vector2 *areaCorners, int cornerCount);

// PlayerControl with the keyboard as input: arrow keys to walk, A to attack,
// space to roll. Call once per game frame.
//
// A roll covers two tiles along the ground the way the player faces (two tiles
// diagonally when it faces a diagonal), stopped short by the edge of the play
// area. It can't be steered.
void PlayerUpdate(Player *player, const Vector2 *areaCorners, int cornerCount);

// The direction the player faces, on screen: x is -1 (left), 0 or 1 (right),
// y is -1 (up), 0 or 1 (down).
Vector2 PlayerFacing(const Player *player);

// The player takes a blow struck from the position from: it is hurt and
// bounces away from there. Does nothing while it is already hurt, or during
// the first half of a roll, when blows pass it by.
void PlayerHit(Player *player, Vector2 from);

// Where a point of the picture the player shows now is on screen, e.g. its
// hand, to draw something there. framePoint is in pixels of a frame as it is
// in the sprite sheet, from the frame's top left corner; a player facing left
// shows the frame mirrored, and so the point is mirrored too. Takes the same
// elevation as PlayerDraw.
Vector2 PlayerFramePoint(const Player *player, float elevation,
                         Vector2 framePoint);

// Draws the player's shadow lying on the ground: its outline, dark and
// see-through. shadow goes from the feet to the tip of the shadow, on screen;
// opacity is 0 (invisible) .. 1 (solid). Takes the same elevation as
// PlayerDraw. Call after whatever the shadow falls on is drawn, between
// BeginDrawing and EndDrawing.
void PlayerDrawShadow(const Player *player, float elevation, Vector2 shadow,
                      float opacity);

// Draws the player elevation pixels above its position (0 = on flat ground),
// with its picture multiplied by light (WHITE = as it is).
// Call between BeginDrawing and EndDrawing.
void PlayerDraw(const Player *player, float elevation, Color light);

// Frees the sprite sheet. Call before CloseWindow.
void PlayerUnload(Player *player);

#endif // PLAYER_H
