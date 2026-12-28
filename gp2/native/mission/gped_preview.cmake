# GTK supplies the current OpenGL 3.2 core context and its own destination FBO.
add_library(gped-preview SHARED native/mission/gped_preview.cpp native/mission/graphics.cpp
    native/mission/bloom_catalog.cpp native/mission/palette_gamma.cpp)
target_compile_features(gped-preview PRIVATE cxx_std_17)
target_compile_definitions(gped-preview PRIVATE GPED_CORE)
target_compile_options(gped-preview PRIVATE -Wall -Wextra -fvisibility=hidden -ffunction-sections -fdata-sections)
target_link_libraries(gped-preview PRIVATE SDL2::SDL2 OpenGL::GL)
if(WIN32)
    set_target_properties(gped-preview PROPERTIES EXCLUDE_FROM_ALL TRUE PREFIX "")
    target_compile_definitions(gped-preview PRIVATE GPED_QT_WGL)
    target_link_options(gped-preview PRIVATE -Wl,--gc-sections)
    return()
endif()
target_link_options(gped-preview PRIVATE -Wl,--gc-sections -Wl,-z,defs)
add_dependencies(woj-native-mission gped-preview)

# GPed City routes use the same road controller and world collision as Play.
add_executable(gped-routes native/mission/gped_routes.cpp)
target_link_libraries(gped-routes PRIVATE woj-mission)
add_dependencies(woj-native-mission gped-routes)
