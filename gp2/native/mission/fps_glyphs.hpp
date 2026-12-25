#pragma once
// The first game's vector text glyphs, used by its gameplay FPS counter
// ([Overlay] ShowFPS). The table lives once, in shared/hud_glyphs.h (since 18
// December 2026; before that this file held a copy made unchanged from the
// first game's port, native-recomp src/render/hud_glyphs.h, SHA-256
// 9eb98cd7…14ca18, commit 5e8a8b0, 7 November 2026). It is included here
// inside this namespace so the sequel's names stay fps_glyphs::text_segments
// and fps_glyphs::text_glyphs. See docs/FRAME-RATE.md.
namespace woj::mission::fps_glyphs {
#include "../../../shared/hud_glyphs.h"
} // namespace woj::mission::fps_glyphs
