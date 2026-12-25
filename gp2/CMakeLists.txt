cmake_minimum_required(VERSION 3.16)
project(WeaponsOfJustice LANGUAGES CXX)
# Code and data both games share (../shared/README.md).
include("${CMAKE_CURRENT_SOURCE_DIR}/../shared/shared.cmake")
set_property(SOURCE native/mission/frontend.cpp APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/settings")
find_package(SDL2 REQUIRED CONFIG)
add_executable(woj-recommissioned host/main.cpp host/session.cpp)
target_compile_features(woj-recommissioned PRIVATE cxx_std_17)
target_compile_options(woj-recommissioned PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(woj-recommissioned SYSTEM PRIVATE ".local/deps/beetle-pristine")
target_link_libraries(woj-recommissioned PRIVATE SDL2::SDL2)

find_package(OpenGL REQUIRED)
find_package(Freetype REQUIRED)
find_package(ZLIB REQUIRED)
function(embed_hud_face name variable)
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/${name}.ttf")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" bytes HEX)
    string(REGEX REPLACE "(..)" "0x\\1," bytes "${bytes}")
    set(${variable} "${bytes}" PARENT_SCOPE)
endfunction()
embed_hud_face(GPMapKim hud_kim)
embed_hud_face(GPHudMaz hud_maz)
embed_hud_face(GPHUDSegmentDigits hud_segments)
configure_file(native/mission/hud_faces.hpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/hud_faces.hpp" @ONLY)
add_library(woj-mission STATIC
    native/mission/crt/monitor.cpp native/mission/crt/room_motion.cpp
    native/mission/session.cpp native/mission/main_menu.cpp native/mission/graphics_menu.cpp native/mission/graphics_page.cpp native/mission/presentation.cpp native/mission/controls_page.cpp native/mission/frontend_blur.cpp native/mission/frame_parts.cpp native/mission/campaign_profile.cpp
    native/mission/fonts.cpp native/mission/frontend.cpp native/mission/menu_preview.cpp native/mission/loading_art.cpp native/mission/render.cpp
    native/mission/hud.cpp native/mission/hud_emblems.cpp native/mission/hud_police_mark.cpp native/mission/hud_letters.cpp native/mission/hud_phosphor.cpp native/mission/urban_hud.cpp native/mission/orbital_hud.cpp
    native/mission/audio.cpp native/mission/music.cpp native/mission/world.cpp native/mission/mission_files.cpp native/mission/program.cpp native/mission/scenario.cpp
    native/mission/steering.cpp native/mission/steering_duel.cpp native/mission/steering_road.cpp native/mission/steering_traffic.cpp native/mission/ambient_traffic.cpp
    native/mission/scenario_steering.cpp
    native/mission/collision.cpp native/mission/collision_debris.cpp native/mission/asteroid.cpp native/mission/sky.cpp
    native/mission/vehicle.cpp native/mission/vehicle_road.cpp native/mission/vehicle_raptor.cpp
    native/mission/armament.cpp
    native/mission/flight.cpp native/mission/flight_combat.cpp native/mission/remaster_effects.cpp native/mission/surface_marks.cpp
    native/mission/crash_log.cpp native/mission/display_config.cpp native/mission/display.cpp native/mission/graphics.cpp native/mission/palette_gamma.cpp native/mission/shadows.cpp native/mission/bloom_catalog.cpp
    native/mission/frame_interpolation.cpp native/mission/frame_pacing.cpp native/mission/fps_counter.cpp
    native/mission/frame_queue.cpp native/mission/controls_config.cpp native/mission/controls.cpp native/mission/debug_tools.cpp native/mission/save_game.cpp)
target_compile_features(woj-mission PUBLIC cxx_std_17)
target_compile_options(woj-mission PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(woj-mission PUBLIC native/mission)
# [Graphics] Effects = low draws the first game's baked weapon-effect meshes
# (docs/WEAPON-EFFECTS.md). The generated header is shared, not copied.
set_property(SOURCE native/mission/remaster_effects.cpp APPEND PROPERTY INCLUDE_DIRECTORIES
    "${CMAKE_CURRENT_SOURCE_DIR}/../gp1/src/render")
# GPoliceWOJ.ini: the tracked template is also the executable's built-in first-run file.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceWOJ.ini)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceWOJ.ini WOJ_CONFIG_TEMPLATE)
configure_file(native/mission/config_template.hpp.in ${CMAKE_CURRENT_BINARY_DIR}/generated/config_template.hpp @ONLY)
target_include_directories(woj-mission PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(crt_dir "${CMAKE_CURRENT_SOURCE_DIR}/native/mission/crt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${crt_dir}/crt_composite.glsl" "${crt_dir}/crt_glow.glsl")
file(READ "${crt_dir}/crt_composite.glsl" CRT_COMPOSITE)
file(READ "${crt_dir}/crt_glow.glsl" CRT_GLOW)
configure_file("${crt_dir}/shaders.hpp.in" "${CMAKE_CURRENT_BINARY_DIR}/generated/crt_shaders.hpp" @ONLY)
set(monitor_master "${CMAKE_CURRENT_SOURCE_DIR}/docs/images/dispatch-console-deck-final.png")
set(monitor_pack "${CMAKE_CURRENT_BINARY_DIR}/WOJMonitor.bin")
add_custom_command(OUTPUT "${monitor_pack}"
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-monitor-pack.py" "${monitor_master}" "${monitor_pack}"
    DEPENDS tools/build-monitor-pack.py "${monitor_master}" VERBATIM)
add_custom_target(woj-monitor-pack DEPENDS "${monitor_pack}")
# A check program: not built by default, one source, linked with the game
# library. Checks with extra link options, or that link nothing, are written out.
function(woj_check name source)
    add_executable(${name} EXCLUDE_FROM_ALL ${source})
    target_link_libraries(${name} PRIVATE woj-mission)
endfunction()
woj_check(woj-menu-audio-check verification/native-menu-audio.cpp)
target_link_options(woj-menu-audio-check PRIVATE -Wl,--wrap=SDL_QueueAudio)

woj_check(woj-remaster-audio-check verification/native-remaster-audio.cpp)
target_link_options(woj-remaster-audio-check PRIVATE -Wl,--wrap=SDL_QueueAudio)

woj_check(woj-save-check native/mission/tests/saves.cpp)
woj_check(woj-campaign-profile-check native/mission/tests/campaign_profile.cpp)
woj_check(woj-bolt-render-check verification/native-bolt-render.cpp)
woj_check(woj-blast-render-check verification/native-blast-render.cpp)
woj_check(woj-marks-render-check verification/native-marks-render.cpp)
woj_check(woj-fall-render-check verification/native-fall-render.cpp)
woj_check(woj-hud-phosphor-check verification/native-hud-phosphor.cpp)

woj_check(woj-faction-emblems-check verification/native-faction-emblems.cpp)

woj_check(woj-hud-letter-check verification/native-hud-letters.cpp)

woj_check(woj-font-check verification/native-fonts.cpp)
woj_check(woj-loading-art-check verification/native-loading-art.cpp)
woj_check(woj-frontend-blur-check verification/native-frontend-blur.cpp)

woj_check(woj-graphics-orbit-check verification/native-graphics-orbit.cpp)
woj_check(woj-display-check native/mission/tests/display_config.cpp)
woj_check(woj-presentation-check native/mission/tests/presentation.cpp)
woj_check(woj-controls-check native/mission/tests/controls.cpp)
woj_check(woj-hover-down-check native/mission/tests/hover_down.cpp)
woj_check(woj-frame-interpolation-check native/mission/tests/frame_interpolation.cpp)
woj_check(woj-remaster-effects-check native/mission/tests/remaster_effects.cpp)
woj_check(woj-surface-marks-check native/mission/tests/surface_marks.cpp)
woj_check(woj-frame-pacing-check native/mission/tests/frame_pacing.cpp)
woj_check(woj-depth-precision-check verification/native-depth-precision.cpp)
woj_check(woj-civilian-contact-check native/mission/tests/civilian_contacts.cpp)
woj_check(woj-civilian-destruction-check verification/native-civilian-destruction.cpp)
woj_check(woj-wide-breakup-check verification/native-wide-breakup.cpp)
woj_check(woj-wide-gameplay-check verification/native-wide-gameplay.cpp)
target_link_libraries(woj-mission PUBLIC SDL2::SDL2 OpenGL::GL PRIVATE Freetype::Freetype ZLIB::ZLIB)
add_executable(woj-native-mission native/mission/mission_loading.cpp native/mission/main.cpp native/mission/video.cpp)
if(EXISTS "${monitor_master}")
    add_dependencies(woj-native-mission woj-monitor-pack)
endif()
include(native/mission/gped_preview.cmake)
target_compile_options(woj-native-mission PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(woj-native-mission PRIVATE woj-mission)
woj_check(woj-patrol-pilot verification/native-patrol-pilot.cpp)
woj_check(woj-urban-destruction-check verification/native-urban-destruction.cpp)
woj_check(woj-placed-view verification/native-placed-view.cpp)
woj_check(woj-campaign-pilot verification/native-mission-pilot.cpp)
woj_check(woj-camera-check verification/native-camera.cpp)
woj_check(woj-epp-check verification/native-epp.cpp)
woj_check(woj-team-defense-check verification/native-team-defense.cpp)
woj_check(woj-ground-orders-check verification/native-ground-orders.cpp)
woj_check(woj-restart-check verification/native-restart.cpp)
woj_check(woj-audio-pause-check native/mission/tests/audio_pause.cpp)
woj_check(woj-camera-motion-check native/mission/tests/camera_motion.cpp)
woj_check(woj-camera-schedule-check verification/native-camera-schedule.cpp)
woj_check(woj-aircraft-schedule-check verification/native-aircraft-schedule-integration.cpp)
woj_check(woj-orbital-residue-check verification/native-orbital-residue.cpp)
woj_check(woj-target-acquisition-check verification/native-target-acquisition-integration.cpp)
woj_check(woj-target-hud-check verification/native-target-hud-render.cpp)
woj_check(woj-target-scan-check verification/native-target-scan-render.cpp)
woj_check(woj-movie-timing-check verification/native-movie-timing.cpp)
woj_check(woj-movie-tail-check verification/native-movie-tail.cpp)
woj_check(woj-movie-fade-check verification/native-movie-fade-render.cpp)
woj_check(woj-music-one-shot-check native/mission/tests/music_one_shot.cpp)

woj_check(woj-cannon-effects-check verification/native-cannon-effects.cpp)

woj_check(woj-raptor-orders-check verification/native-raptor-orders.cpp)
woj_check(woj-explosive-effects-check verification/native-explosive-render.cpp)
woj_check(woj-smoke-effects-check verification/native-smoke-render.cpp)
woj_check(woj-epp-orbit-render-check verification/native-epp-orbit-render.cpp)
woj_check(woj-orion-render-check verification/native-orion-render.cpp)
woj_check(woj-fragment-render-check verification/native-fragment-render.cpp)
woj_check(woj-fragment-check verification/native-fragments.cpp)
woj_check(woj-fragment-secondary-check verification/native-fragment-secondary.cpp)
woj_check(woj-missile-visibility-check verification/native-missile-visibility.cpp)
woj_check(woj-effect-transform-check verification/native-effect-transform.cpp)

woj_check(woj-ground-dispatch-check verification/native-ground-dispatch.cpp)

woj_check(woj-radar-render-check verification/native-radar-render.cpp)

woj_check(woj-starburst-check verification/native-starburst.cpp)
woj_check(woj-starburst-render-check verification/native-starburst-render.cpp)
woj_check(woj-orbital-hud-check verification/native-orbital-hud.cpp)
woj_check(woj-dropship-departure-check verification/native-dropship-departure.cpp)
woj_check(woj-orbital-hud-render-check verification/native-orbital-hud-render.cpp)
add_executable(woj-camera-axes-check EXCLUDE_FROM_ALL verification/native-camera-axes.cpp)
target_include_directories(woj-camera-axes-check PRIVATE native/mission)
woj_check(woj-placed-turrets-check verification/native-placed-turrets.cpp)
woj_check(woj-placed-turret-render-check verification/native-placed-turret-render.cpp)
woj_check(woj-flyby-camera-check verification/native-flyby-camera.cpp)
woj_check(woj-cockpit-render-check verification/native-cockpit-render.cpp)
woj_check(woj-proximity-poll-check verification/native-proximity-poll.cpp)

add_executable(woj-destruction-feedback-check EXCLUDE_FROM_ALL verification/native-destruction-feedback.cpp)
target_include_directories(woj-destruction-feedback-check PRIVATE native/mission)
add_executable(woj-destruction-feedback-render-check EXCLUDE_FROM_ALL verification/native-destruction-feedback-render.cpp)
target_link_libraries(woj-destruction-feedback-render-check PRIVATE woj-mission)

woj_check(woj-aircraft-pending-check verification/native-aircraft-pending.cpp)
add_executable(woj-special-cannon-check EXCLUDE_FROM_ALL verification/native-special-cannon.cpp)
target_include_directories(woj-special-cannon-check PRIVATE native/mission)

woj_check(woj-target-registry-check verification/native-target-registry.cpp)

woj_check(woj-ground-phase-check verification/native-ground-phase.cpp)

woj_check(woj-aircraft-motion-sample-check verification/native-aircraft-motion-sample.cpp)

add_executable(woj-gate-field-check EXCLUDE_FROM_ALL verification/native-gate-field.cpp)
target_include_directories(woj-gate-field-check PRIVATE native/mission)
add_executable(woj-moving-lights-check EXCLUDE_FROM_ALL verification/native-moving-lights.cpp)
target_include_directories(woj-moving-lights-check PRIVATE native/mission)
woj_check(woj-turret-scheduler-check verification/native-turret-scheduler.cpp)
woj_check(woj-urban-presentation-check verification/native-urban-presentation.cpp)


woj_check(woj-missile-contact-visibility-check verification/native-missile-contact-visibility.cpp)

woj_check(woj-infantry-idle-check verification/native-infantry-idle.cpp)

woj_check(woj-aircraft-breakup-check verification/native-aircraft-breakup.cpp)

woj_check(woj-aircraft-breakup-route-check verification/native-aircraft-breakup-route.cpp)

woj_check(woj-aircraft-breakup-render-check verification/native-aircraft-breakup-render.cpp)

woj_check(woj-aircraft-fragments-check verification/native-aircraft-fragments.cpp)

woj_check(woj-urban-drawable-check verification/native-urban-drawable.cpp)

woj_check(woj-orbital-breakup-render-check verification/native-orbital-breakup-render.cpp)

woj_check(woj-orbital-combat-render-check verification/native-orbital-combat-render.cpp)

woj_check(woj-aircraft-lethal-check verification/native-aircraft-lethal.cpp)

woj_check(woj-scripted-asteroid-effects-check verification/native-scripted-asteroid-effects.cpp)

woj_check(woj-scripted-asteroid-check verification/native-scripted-asteroid.cpp)

woj_check(woj-scripted-asteroid-route-check verification/native-scripted-asteroid-route.cpp)

woj_check(woj-scripted-asteroid-render-check verification/native-scripted-asteroid-render.cpp)

woj_check(woj-motion-blur-check verification/native-motion-blur.cpp)
woj_check(woj-shadows-check verification/native-shadows.cpp)
woj_check(woj-profile-check verification/native-profile.cpp)
woj_check(woj-shadow-scenes-check verification/native-shadow-scenes.cpp)

woj_check(woj-context-check verification/native-context-check.cpp)

# Continuous rendered catalogue checks; private configuration is mandatory.
woj_check(woj-tier-sweep verification/native-tier-sweep.cpp)

# Private synthetic menu states; no runtime fixture switch in the player binary.
woj_check(woj-menu-flow-check verification/native-menu-flow.cpp)
# Campaign route authoring (docs/EARNED-CAMPAIGN.md); not part of the game.
woj_check(woj-story-dump verification/pilot/story-dump.cpp)
woj_check(woj-story-pilot verification/pilot/story-pilot.cpp)
# Forced-state success-tail check (docs/native-mission-scenario.md#success-tail--1-december-2026).
woj_check(woj-success-tail-check verification/pilot/success-tail-check.cpp)
# Hoop-course route authoring (docs/HOOP-ROUTES.md); not part of the game.
woj_check(woj-hoop-pilot verification/pilot/hoop-pilot.cpp)

# The reference test uses locally reproduced OEM gamma values.
set(gamma_ref "${CMAKE_CURRENT_BINARY_DIR}/generated/gamma_reference.inc")
add_custom_command(OUTPUT "${gamma_ref}"
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/tools/build-gamma-reference.py" "${gamma_ref}"
    DEPENDS tools/build-gamma-reference.py ../gp1/scripts/catalog_bloom_gamma.py VERBATIM)
target_sources(woj-display-check PRIVATE "${gamma_ref}")
target_include_directories(woj-display-check PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
