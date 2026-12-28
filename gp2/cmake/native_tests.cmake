# Keep original checks EXCLUDE_FROM_ALL. Registration is not a native build pass.
foreach(pair IN ITEMS
    "save|woj-save-check" "campaign-profile|woj-campaign-profile-check"
    "display|woj-display-check" "presentation|woj-presentation-check"
    "controls|woj-controls-check" "frame-interpolation|woj-frame-interpolation-check"
    "frame-pacing|woj-frame-pacing-check")
    string(REPLACE "|" ";" fields "${pair}")
    list(GET fields 0 name)
    list(GET fields 1 target)
    if(WIN32)
        target_compile_definitions(${target} PRIVATE SDL_MAIN_HANDLED)
    endif()
    set(work "${CMAKE_CURRENT_BINARY_DIR}/test-work/${name}")
    file(MAKE_DIRECTORY "${work}/home" "${work}/config" "${work}/temp")
    if(name STREQUAL "display" OR name STREQUAL "presentation")
        add_test(NAME gp2-native-${name} COMMAND ${target} "${work}")
    else()
        add_test(NAME gp2-native-${name} COMMAND ${target})
    endif()
    set_tests_properties(gp2-native-${name} PROPERTIES
        WORKING_DIRECTORY "${work}" RUN_SERIAL TRUE LABELS "gp2-native;requires-native-library"
        ENVIRONMENT "HOME=${work}/home;USERPROFILE=${work}/home;XDG_CONFIG_HOME=${work}/config;TEMP=${work}/temp;TMP=${work}/temp;TMPDIR=${work}/temp;SDL_AUDIODRIVER=dummy")
    if(WIN32 AND name STREQUAL "controls")
        # This fixture expects only SDL virtual joysticks. Real Windows
        # devices otherwise affect its disconnect and device-count assertions.
        set_property(TEST gp2-native-controls APPEND PROPERTY ENVIRONMENT
            "SDL_JOYSTICK_HIDAPI=0" "SDL_JOYSTICK_RAWINPUT=0" "SDL_JOYSTICK_WGI=0"
            "SDL_XINPUT_ENABLED=0" "SDL_DIRECTINPUT_ENABLED=0")
    endif()
endforeach()

# Real generated-input verification; this is deliberately not the native player.
add_executable(gp2-s0-input-check EXCLUDE_FROM_ALL verification/s0_embedded_inputs.cpp)
target_compile_features(gp2-s0-input-check PRIVATE cxx_std_17)
target_include_directories(gp2-s0-input-check PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated" "${CMAKE_CURRENT_BINARY_DIR}/settings")
add_test(NAME gp2-s0-embedded-inputs COMMAND gp2-s0-input-check)
set_tests_properties(gp2-s0-embedded-inputs PROPERTIES LABELS "gp2-s0")
if(WIN32)
    add_test(NAME gp2-s0-build-graph COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/check-windows-i3.py"
        --build "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(gp2-s0-build-graph PROPERTIES LABELS "gp2-s0")
    add_test(NAME gp2-s2-unicode-cli COMMAND "${Python3_EXECUTABLE}" -X utf8
        "${CMAKE_CURRENT_SOURCE_DIR}/verification/windows_native_cli.py"
        "$<TARGET_FILE:woj-native-mission>" "$<TARGET_FILE:woj-save-check>"
        "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceWOJ.ini"
        "${CMAKE_CURRENT_BINARY_DIR}/test-work")
    set_tests_properties(gp2-s2-unicode-cli PROPERTIES LABELS "gp2-s2" TIMEOUT 60)
endif()
