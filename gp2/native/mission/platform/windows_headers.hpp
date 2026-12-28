#pragma once
// Win32's segmented-memory macros collide with GP2 geometry and effect identifiers.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#undef near
#undef far
