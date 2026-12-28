#pragma once
// The last parts of a hit that were the original's picture, of our own at Effects = low and higher (docs/WEAPON-EFFECTS.md):
// the ring (SHP 4902) of a Sonic's and a BBQ-ROCKET's third missile, the light rays (SHP 5092) of missile hits, of the EPP's
// hit and of a destroyed craft, and the glow (SHP 4978) as a knot of fire, in a BBQ-ROCKET's small hits and round a craft
// that the EPP has struck. Where, when, how large and how strong is the engine's; pictures and numbers are the design's
// (tools/hit-parts/). The pictures are two blocks of 128 x 128 in the fire's atlas (shared/fire_art.h), so these cards go
// out with the fire's and the jets' (jet_cards.hpp) in one draw. Choices come from jets::hash(), never from the game's own
// random numbers. This is the part without OpenGL, in eye space: every shape faces the camera, y up.
#include "jet_cards.hpp"
namespace woj::mission::hit_parts {
enum Cell {RING_IN,RING_OUT,THIN,MED=THIN+2,FAN=MED+2,KNOT=FAN+2,CELLS=KNOT+3};
const jets::Place& place(int cell);        // in the two blocks, texels
constexpr int WIDTH=256,HEIGHT=128,LEVELS=5;
constexpr int BLOCK_CELL=113;              // its first place in the fire's atlas: 113 and 114
constexpr float RING_HALF=1670.f,GLOW_HALF=2973.f;   // SHP 4902's and 4978's half-width at scale 256
constexpr int SECTORS=30,RAYS=11;
// Write the blocks and their copies into the atlas's levels, as jets::paint() does.
bool paint(std::uint8_t* const* levels,int width,int height,const std::uint8_t* curve);
// tint: the engine's colour of the shape, 1 its picture as it is. ms: the time since it was first drawn. key: the shape's number.
// size: units of the original's mesh by which its scale stands in eye space (scale / 256).
void ring(jets::Cards&,const jets::View&,const jets::Vec centre,double radius,const float tint[3],std::uint32_t key,double ms);
void rays(jets::Cards&,const jets::View&,const jets::Vec centre,double size,double turn,const float tint[3],bool cold,std::uint32_t key,double ms);
void knot(jets::Cards&,const jets::View&,const jets::Vec centre,double half,double roll,const float tint[3],int picture);
}
