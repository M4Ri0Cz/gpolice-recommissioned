#pragma once
// Jets and flames of our own at Effects = low and higher, drawn as flat, textured cards (docs/WEAPON-EFFECTS.md#jets): the
// flash of a Havoc's or Venom's cannon (SHP 4979), the plumes of their engines (4985 and 4989, with the engine family's glow
// for 4981 at each pod), the star behind a missile (4905 and 4906) and the flame of the Raptor's cannon (4957 and 4942).
//
// A card is a quad that is added to the picture and tested against its depth. An axial card is laid through an axis and
// turned about it to face the eye. Where, when and how large is the engine's; the pictures and the numbers of the look are
// the design's (tools/jets/). The pictures are one block of 256 x 256 in the fire's atlas (shared/fire_art.h), so all cards
// of a frame go out with the fire cards in one draw (fire_cards_flush()). Which picture is shown, and how it is turned, comes
// from hash(): never from the random numbers the game shares. Here is the part without OpenGL, in eye space.
#include <cstdint>
#include <vector>

namespace woj::mission::jets {
enum Cell {TONGUE,STAR=TONGUE+4,EXH_ROSE=STAR+2,EXH_WHITE,NEEDLE,POD,MID=POD+2,CAP_POD=MID+2,CAP_MID,KNOTS,GOUT,BURST=GOUT+3,CELLS};
struct Place {short x,y,w,h;};             // in the block, texels
const Place& place(int cell);
constexpr int BLOCK=256,LEVELS=5;          // the block's side and how many of its copies it has
constexpr float EXHAUST_HALF=4141.f;       // SHP 4905's and 4906's half-width at scale 256
constexpr int BLOCK_CELL=110;              // its first place in the fire's atlas: 110, 111, 126 and 127
// Write the block and its copies into the atlas's levels (RGBA, width >> level wide); curve: the Gamma Correction table, or
// null. False: it cannot be unpacked.
bool paint(std::uint8_t* const* levels,int width,int height,const std::uint8_t* curve);

using Vec=double[3];
struct View {
    double x=1,x0=0,y=1,y0=0,near=1;       // the projection's terms and its near plane
    int width=1920,height=1080;            // of the picture, pixels
};
struct Card {
    Vec at[4];                             // eye space; the corners of the picture's top left, top right, bottom right, bottom left
    float uv[4][2];                        // in the block, texels
    std::uint8_t rgb[3];
    bool twice;                            // a star: rgb is half its colour, which may pass 1, and the draw doubles it
    int cell;                              // for the checks: what it shows,
    float level;                           // and its light
};
using Cards=std::vector<Card>;
bool in_view(const View&,const double centre[3],double radius);   // whether a part of this ball can be on the screen
float hash(std::uint32_t,std::uint32_t,std::uint32_t=0x80000000u);   // 0 to 1
double end_on(const Vec from,const Vec to);     // how far the eye looks along this axis: 0 from the side, 1 along it

// The flash: origin at the muzzle, across, up and out the craft's axes; scale: the engine's; shot: the number of the shot.
void flash(Cards&,const View&,const Vec origin,const Vec across,const Vec up,const Vec out,float scale,std::uint32_t shot);
// A plume from its root along `axis` (unit length). root_half, tip_half: half-widths of the newest and of the oldest of the
// sprites the original would show, far: how far the oldest has flown. key: the pod's number; ms: the game's time.
struct Plume {float root_half=0,tip_half=0,far=0;};
void plume(Cards&,const View&,const Vec root,const Vec axis,const Plume&,bool middle,std::uint32_t key,double ms);
// The star behind a missile: half, the original quad's half-width; roll, its turn in radians; tint, 1 the picture as
// it is, up to 2 as the console's; field: the game's clock.
void star(Cards&,const View&,const Vec centre,float half,float roll,const float tint[3],bool rose,std::uint32_t key,std::uint32_t field);
// The Raptor's flame along `axis` from the muzzle, for one shot.
void gout(Cards&,const View&,const Vec muzzle,const Vec axis,std::uint32_t shot);
}
