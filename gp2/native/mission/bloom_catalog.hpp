#pragma once
// Selective bloom catalogue (docs/BLOOM.md): which world textures glow, how
// strongly and which texels. Generated rows come from
// native/mission/bloom_catalog.py (bloom_catalog.inc); the texel rules are the
// first G-Police port's (scripts/bloom_selection.py there). A row applies only
// to the exact reviewed image: same size and FNV-64 fingerprint.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace woj::mission::bloom {
// cockpit (10 December 2026): cockpit screens and lamps. Their lit texels
// also stay out of the cockpit shadows (docs/SHADOWS.md#cockpit-shadows).
enum class Kind : std::uint8_t { windows, lights, billboards, effects, barriers, halos, cockpit };
enum class Rule : std::uint8_t { full, bright, red, cool, warm, chromatic, neutral, signal };
struct Rect { int left, top, right, bottom; };   // texels; right and bottom exclusive
struct Source {
    int id, width, height;
    std::uint64_t fnv64;
    Kind kind;
    float gain;
    Rule rule;
    int threshold, rect_count;
    Rect rects[2];
};
// The catalogue row for a TEX id, or null.
const Source* find(int id);
std::size_t size();
// The first game's identity: FNV-64 of the RGBA bytes with colour bytes 0..4 read as 0.
std::uint64_t fingerprint(const unsigned char* rgba,std::size_t bytes);
// True when texel (x, y) with this RGBA emits under the source's rule.
bool selected(const Source&,int x,int y,const unsigned char* rgba);
// What the renderer uses for one world texture: the gain, and a mask of
// 0/255 bytes when the rule selects only some texels (empty: every texel).
// Nothing when the texture is not catalogued or is not the reviewed image.
struct Emission { float gain=0; std::vector<unsigned char> mask; };
enum class Match { none, matched, different_image };
Match emission_for(int id,int width,int height,const unsigned char* rgba,Emission&);
}
