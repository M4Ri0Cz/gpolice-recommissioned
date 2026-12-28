#pragma once
// Fire cards: an animated fire drawn from textures in place of a fireball's mesh (docs/WEAPON-EFFECTS.md). The
// pictures and their times are shared/fire_art.h, their levels and the card's shape shared/fx_card.h, the same in
// both games; this is the sequel's drawing of them (the first game's: fire_cards.inc and fx_art.inc).
//
// A card is a flat picture that faces the camera, additive and depth-tested as every other shape here, where the
// original's sprite stands; it fades into the surface it burns on, where that is known (fx_card_sink()). It costs the corners of the parts that hold light (at most 2 x 81), their
// triangles (at most 256 for two pictures) and nothing at all when it is off the screen, under two pixels wide or black. The cards of a
// frame are gathered and drawn together, one draw for each atlas and bloom gain, by fire_cards_flush(): before
// anything that is not added (smoke) and after the last effect. Added light gives the same sum in any order.
#include "../../../shared/fire_art.h"
#include "../../../shared/fx_card.h"
#include <SDL_opengl.h>
#include <climits>
#include <cstdint>

namespace woj::mission {
struct FireAtlas {
    GLuint texture=0;
    int gamma=INT_MIN;           // the Gamma Correction its texels were made for
    fx_card_atlas layout{};
};
struct FirePlane {double at[3],normal[3];};   // the surface a fire burns on, eye space: a point and the unit normal out of it
struct FireCard {
    const FireAtlas* atlas;
    int a,b;float t;             // from picture a to picture b: t of the way
    float half;                  // half the card's width, world units
    float turn;                  // about the line of sight, radians
    const FirePlane* plane;      // what it sinks into; null: it is flat
    float rgb[3];                // its colour with its light, 0 to 1: 1 is the picture as it is
    float bloom;                 // the bloom gain: 0 none, 1 the usual, more for glare
};
// A fire a bomb leaves on the ground: a small torn card, the late pictures of two of the explosions' fires, a torn tongue
// (2klam) and a ragged clump (4klam). They cool by themselves, so no palette is read. Each fire has its own by its seed:
// which of the two, where in its pictures it starts and with that its pace, how large, wide, high and bright it is, its
// turn and its side. The first game's ground_card() (weapon_fx.c), value for value.
constexpr float FLAME_GLOW=2.4f,FLAME_CARD_LEVEL=.6f,FLAME_CARD_LIFT=.7f;   // half its width against the fire's size, its light, how far it stands off the surface in halves of its width
constexpr float FLAME_CARD_BLOOM=1.f;                                      // its bloom gain at every level: the fires' cards have it at Low, so they share a draw
struct GroundCard {
    int a,b;float t;             // from place a of the atlas to place b: t of the way
    float wide,high;             // half its width and height on the screen, world units
    float turn;bool mirror;      // about the line of sight, radians; the picture is the other way round
    float level;                 // its light, 0 to 1
};
GroundCard ground_card(float half,float age,float level,std::uint32_t seed);   // age: 0 to 1 of the fire's life
}
