# What both games' builds take from the top-level shared/ folder (README.md).
# G-Police (gp1/CMakeLists.txt) and Weapons of Justice (gp2/CMakeLists.txt)
# each include this file and nothing from the other game's folder. The two
# exceptions are uses of G-Police by the sequel: its baked weapon-effect meshes,
# and the gamma oracle of woj-display-check (gp2/tools/build-gamma-reference.py
# imports gp1/scripts/catalog_bloom_gamma.py).
#
# Sources reach the shared headers by relative paths, for example
# "../../../shared/opengl_version.h" from gp1/src/render, so scripts that
# compile a single file need no extra include directory.
set(GP_SHARED_DIR "${CMAKE_CURRENT_LIST_DIR}")
# The settings body face, embedded as settings/settings_font_data.h, and the
# embed_settings_face() function that G-Police also uses for its titles.
include("${GP_SHARED_DIR}/settings_font.cmake")
# Compact English caption coverage, including the outline for transparent mode.
embed_settings_face("${GP_SHARED_DIR}/SubtitleFace.bin" "${GP_SHARED_DIR}/subtitle_face.h.in"
    subtitle_face.h)
# The fire's drawn pictures (fire_art.h, fx_card.h).
embed_settings_face("${GP_SHARED_DIR}/FireArt.bin" "${GP_SHARED_DIR}/fire_art_data.h.in"
    fire_art_data.h)
