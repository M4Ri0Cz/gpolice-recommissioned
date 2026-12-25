# GTK supplies the current OpenGL 3.2 core context and its own destination FBO.
add_library(gped-preview SHARED native/mission/gped_preview.cpp native/mission/graphics.cpp
    native/mission/bloom_catalog.cpp native/mission/palette_gamma.cpp)
target_compile_features(gped-preview PRIVATE cxx_std_17)
target_compile_definitions(gped-preview PRIVATE GPED_CORE)
target_compile_options(gped-preview PRIVATE -Wall -Wextra -fvisibility=hidden -ffunction-sections -fdata-sections)
target_link_options(gped-preview PRIVATE -Wl,--gc-sections -Wl,-z,defs)
target_link_libraries(gped-preview PRIVATE SDL2::SDL2 OpenGL::GL)
add_dependencies(woj-native-mission gped-preview)
