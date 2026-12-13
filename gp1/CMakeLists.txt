cmake_minimum_required(VERSION 3.20)
project(gpolice_native DESCRIPTION "G-Police: Recommissioned native port" LANGUAGES C)
include("${CMAKE_CURRENT_SOURCE_DIR}/../gp2/native/common/settings_font.cmake")
embed_settings_face(SettingsTitles.bin settings_title_data.h)
include_directories("${CMAKE_CURRENT_BINARY_DIR}/settings")
set_property(SOURCE src/graphics_menu.c tests/graphics_menu_input.c APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/settings")
set(CMAKE_C_STANDARD 11)
option(GPOLICE_LIGHT_PROBE "Build bounded private light-streak observation (not a benchmark)" OFF)
if(GPOLICE_LIGHT_PROBE)
  set_property(SOURCE src/render/engine_bridge.c src/render/engine_live_material.c src/render/native_render.c
    APPEND PROPERTY COMPILE_DEFINITIONS GP_LIGHT_PROBE=1)
endif()

option(GPOLICE_BUILD_GAME "Build the native Linux game and its existing test suite" ON)
option(GPOLICE_BUILD_WINDOWS_MEMORY_TEST "Build isolated Windows HLE and VM component tests" OFF)
option(GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST "Build the Windows HLE host boundary integration test" OFF)
option(GPOLICE_BUILD_WINDOWS_KERNEL32_HOST_TEST "Build native kernel32 host-service tests" OFF)
option(GPOLICE_BUILD_WINDOWS_PATH_TEST "Build the isolated native Windows filesystem path-layer test" OFF)
option(GPOLICE_BUILD_WINDOWS_FILE_IO_TEST "Build guest-dispatched root-anchored Windows file I/O tests" OFF)
option(GPOLICE_BUILD_WINDOWS_STARTUP_ADAPTER_TEST "Build isolated Windows diagnostics, path and flush adapter tests" OFF)
option(GPOLICE_BUILD_WINDOWS_CRASH_TEST "Build the isolated Windows crash-report contract test" OFF)
option(GPOLICE_BUILD_WINDOWS_DEMO_STORAGE_TEST "Build isolated Windows native demo-storage contract tests" OFF)
option(GPOLICE_BUILD_WINDOWS_CONFIG_STORE_TEST "Build isolated Windows native config-store transaction tests" OFF)
option(GPOLICE_BUILD_WINDOWS_HLE_FILETRACE_TEST "Build the Windows HLE file-trace compatibility test" OFF)
option(GPOLICE_BUILD_WINDOWS_OEM_PREFLIGHT_TEST "Build isolated production OEM snapshot import binding preflight" OFF)
option(GPOLICE_BUILD_WINDOWS_STARTUP_PREFLIGHT "Build guarded Windows production host-startup diagnostics" OFF)
option(GPOLICE_BUILD_WINDOWS_PRODUCTION_PROBE "Compile Windows HLE sources and the full generated-C production set" OFF)
option(GPOLICE_BUILD_WINDOWS_PRODUCTION "Configure the full native Windows production source graph and executable" OFF)
option(GPOLICE_BUILD_WINDOWS_AUDIO_TEST "Build hardware-free Windows production sound contracts" OFF)

if(NOT GPOLICE_BUILD_GAME AND NOT GPOLICE_BUILD_WINDOWS_MEMORY_TEST AND NOT GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST AND NOT GPOLICE_BUILD_WINDOWS_PATH_TEST AND NOT GPOLICE_BUILD_WINDOWS_FILE_IO_TEST AND NOT GPOLICE_BUILD_WINDOWS_STARTUP_ADAPTER_TEST AND NOT GPOLICE_BUILD_WINDOWS_CRASH_TEST AND NOT GPOLICE_BUILD_WINDOWS_DEMO_STORAGE_TEST AND NOT GPOLICE_BUILD_WINDOWS_CONFIG_STORE_TEST AND NOT GPOLICE_BUILD_WINDOWS_HLE_FILETRACE_TEST AND NOT GPOLICE_BUILD_WINDOWS_OEM_PREFLIGHT_TEST)
  message(FATAL_ERROR "Select GPOLICE_BUILD_GAME or an isolated Windows component-test option")
endif()
if((GPOLICE_BUILD_WINDOWS_MEMORY_TEST OR GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST OR GPOLICE_BUILD_WINDOWS_PATH_TEST OR GPOLICE_BUILD_WINDOWS_FILE_IO_TEST OR GPOLICE_BUILD_WINDOWS_STARTUP_ADAPTER_TEST OR GPOLICE_BUILD_WINDOWS_CRASH_TEST OR GPOLICE_BUILD_WINDOWS_DEMO_STORAGE_TEST OR GPOLICE_BUILD_WINDOWS_CONFIG_STORE_TEST OR GPOLICE_BUILD_WINDOWS_HLE_FILETRACE_TEST OR GPOLICE_BUILD_WINDOWS_OEM_PREFLIGHT_TEST OR GPOLICE_BUILD_WINDOWS_PRODUCTION_PROBE OR GPOLICE_BUILD_WINDOWS_PRODUCTION) AND NOT WIN32)
  message(FATAL_ERROR "Windows HLE component tests require a Windows target toolchain")
endif()
if((GPOLICE_BUILD_WINDOWS_MEMORY_TEST OR GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST OR GPOLICE_BUILD_WINDOWS_PATH_TEST OR GPOLICE_BUILD_WINDOWS_FILE_IO_TEST OR GPOLICE_BUILD_WINDOWS_STARTUP_ADAPTER_TEST OR GPOLICE_BUILD_WINDOWS_CRASH_TEST OR GPOLICE_BUILD_WINDOWS_DEMO_STORAGE_TEST OR GPOLICE_BUILD_WINDOWS_CONFIG_STORE_TEST OR GPOLICE_BUILD_WINDOWS_HLE_FILETRACE_TEST OR GPOLICE_BUILD_WINDOWS_OEM_PREFLIGHT_TEST) AND GPOLICE_BUILD_GAME)
  message(FATAL_ERROR "The Windows game target is not implemented; disable GPOLICE_BUILD_GAME for component tests")
endif()
if(GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST AND NOT GPOLICE_BUILD_WINDOWS_MEMORY_TEST)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST uses the isolated Windows component-test configuration")
endif()
if(GPOLICE_BUILD_WINDOWS_PATH_TEST AND NOT GPOLICE_BUILD_WINDOWS_MEMORY_TEST)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_PATH_TEST uses the isolated Windows component-test configuration")
endif()
if(GPOLICE_BUILD_WINDOWS_FILE_IO_TEST AND NOT GPOLICE_BUILD_WINDOWS_MEMORY_TEST)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_FILE_IO_TEST uses the isolated Windows component-test configuration")
endif()
if(GPOLICE_BUILD_WINDOWS_STARTUP_ADAPTER_TEST AND NOT GPOLICE_BUILD_WINDOWS_MEMORY_TEST)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_STARTUP_ADAPTER_TEST uses the isolated Windows component-test configuration")
endif()
if(GPOLICE_BUILD_WINDOWS_HLE_FILETRACE_TEST AND NOT GPOLICE_BUILD_WINDOWS_MEMORY_TEST)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_HLE_FILETRACE_TEST uses the isolated Windows component-test configuration")
endif()
if(GPOLICE_BUILD_WINDOWS_OEM_PREFLIGHT_TEST AND NOT GPOLICE_BUILD_WINDOWS_PRODUCTION)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_OEM_PREFLIGHT_TEST requires the actual Windows production source graph")
endif()
if(GPOLICE_BUILD_WINDOWS_AUDIO_TEST AND NOT GPOLICE_BUILD_WINDOWS_PRODUCTION)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_AUDIO_TEST requires the actual Windows production source graph")
endif()
if(GPOLICE_BUILD_WINDOWS_STARTUP_PREFLIGHT AND NOT GPOLICE_BUILD_WINDOWS_PRODUCTION)
  message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_STARTUP_PREFLIGHT requires the actual Windows production source graph")
endif()
if((GPOLICE_BUILD_WINDOWS_PRODUCTION_PROBE OR GPOLICE_BUILD_WINDOWS_PRODUCTION) AND NOT GPOLICE_BUILD_WINDOWS_MEMORY_TEST)
  message(FATAL_ERROR "Windows production targets use the pinned Windows component toolchain configuration")
endif()

if(GPOLICE_BUILD_WINDOWS_MEMORY_TEST)
  if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The Windows guest-memory tests require a 64-bit host process")
  endif()
  if(NOT CMAKE_C_COMPILER_ID STREQUAL "Clang")
    message(FATAL_ERROR "The supported Windows test compiler is LLVM/Clang")
  endif()
  if(NOT CMAKE_C_COMPILER_TARGET STREQUAL "x86_64-w64-windows-gnu")
    message(FATAL_ERROR "Expected Clang target x86_64-w64-windows-gnu; got '${CMAKE_C_COMPILER_TARGET}'")
  endif()

  find_package(SDL2 2.32.10 EXACT CONFIG REQUIRED)
  find_package(SDL2_ttf 2.24.0 EXACT CONFIG REQUIRED)
  enable_testing()

  add_executable(windows-guest-memory-probe tests/windows-memory/guest_memory_probe.c)
  target_compile_options(windows-guest-memory-probe PRIVATE -Wall -Wextra -Werror)
  add_test(NAME windows-guest-memory COMMAND windows-guest-memory-probe)

  set(PCRECOMP "${CMAKE_CURRENT_SOURCE_DIR}/third_party/pcrecomp" CACHE PATH "Pinned pcrecomp checkout")
  if(GPOLICE_BUILD_WINDOWS_HLE_FILETRACE_TEST)
    add_executable(windows-hle-filetrace-test
      tests/windows-memory/hle_filetrace_windows_test.c
      src/windows_hle_filetrace.c)
    target_include_directories(windows-hle-filetrace-test PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32")
    target_compile_options(windows-hle-filetrace-test PRIVATE -Wall -Wextra -Werror)
    add_test(NAME windows-hle-filetrace COMMAND windows-hle-filetrace-test)
  endif()
  add_executable(windows-production-guest-memory
    tests/windows-memory/production_guest_memory_test.c
    "${PCRECOMP}/runtime/win32hle/guest_mem.c")
  target_include_directories(windows-production-guest-memory PRIVATE
    "${PCRECOMP}/runtime/win32hle"
    "${PCRECOMP}/runtime/recomp32")
  target_compile_options(windows-production-guest-memory PRIVATE -Wall -Wextra -Werror)
  add_test(NAME windows-production-guest-memory COMMAND windows-production-guest-memory)

  add_executable(windows-kernel32-vm-test
    tests/windows-memory/kernel32_vm_test.c
    "${PCRECOMP}/runtime/win32hle/kernel32_vm.c"
    "${PCRECOMP}/runtime/win32hle/guest_mem.c")
  target_include_directories(windows-kernel32-vm-test PRIVATE
    "${PCRECOMP}/runtime/win32hle"
    "${PCRECOMP}/runtime/recomp32")
  target_compile_options(windows-kernel32-vm-test PRIVATE -Wall -Wextra -Werror)
  add_test(NAME windows-kernel32-vm-api COMMAND windows-kernel32-vm-test)

  add_executable(windows-pe-loader-test
    tests/windows-memory/pe_loader_windows_test.c
    "${PCRECOMP}/runtime/win32hle/pe_loader.c"
    "${PCRECOMP}/runtime/win32hle/guest_mem.c")
  target_include_directories(windows-pe-loader-test PRIVATE
    "${PCRECOMP}/runtime/win32hle"
    "${PCRECOMP}/runtime/recomp32")
  target_compile_options(windows-pe-loader-test PRIVATE -Wall -Wextra -Werror)
  add_test(NAME windows-pe-loader COMMAND windows-pe-loader-test)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/local/oem-disc/GPOLICE.EXE")
    add_test(NAME windows-pe-loader-oem-image
      COMMAND windows-pe-loader-test "${CMAKE_CURRENT_SOURCE_DIR}/local/oem-disc/GPOLICE.EXE")
  endif()

  if(GPOLICE_BUILD_WINDOWS_PATH_TEST)
    add_executable(windows-hle-path-test
      tests/windows-memory/path_layer_test.c
      "${PCRECOMP}/runtime/win32hle/hle_path.c")
    target_include_directories(windows-hle-path-test PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32")
    target_compile_options(windows-hle-path-test PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(windows-hle-path-test PRIVATE bcrypt)
    add_test(NAME windows-hle-path COMMAND windows-hle-path-test)
  endif()

  if(GPOLICE_BUILD_WINDOWS_STARTUP_ADAPTER_TEST)
    add_executable(windows-startup-adapter-test
      tests/windows-memory/startup_adapter_test.c src/windows_startup.c)
    target_include_directories(windows-startup-adapter-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_options(windows-startup-adapter-test PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(windows-startup-adapter-test PRIVATE psapi)
    add_test(NAME windows-startup-adapters COMMAND windows-startup-adapter-test)
  endif()

  if(GPOLICE_BUILD_WINDOWS_CRASH_TEST)
    add_executable(windows-crash-report-test tests/windows-memory/crash_windows_test.c src/crash.c)
    target_compile_definitions(windows-crash-report-test PRIVATE GP_CRASH_TESTING=1)
    target_compile_options(windows-crash-report-test PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(windows-crash-report-test PRIVATE advapi32)
    add_test(NAME windows-crash-report-contract COMMAND windows-crash-report-test)
  endif()

  if(GPOLICE_BUILD_WINDOWS_DEMO_STORAGE_TEST)
    add_executable(windows-demo-storage-test tests/windows-memory/demo_storage_windows_test.c src/windows_demo_storage.c)
    target_include_directories(windows-demo-storage-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_options(windows-demo-storage-test PRIVATE -Wall -Wextra -Werror)
    add_test(NAME windows-demo-storage-contract COMMAND windows-demo-storage-test)
  endif()

  if(GPOLICE_BUILD_WINDOWS_CONFIG_STORE_TEST)
    add_executable(windows-config-store-test
      tests/windows-memory/config_store_windows_test.c src/config.c src/config_store.c)
    target_include_directories(windows-config-store-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_definitions(windows-config-store-test PRIVATE GP_CONFIG_STORE_TEST_HOOKS=1)
    target_compile_options(windows-config-store-test PRIVATE -Wall -Wextra -Werror)
    target_compile_definitions(windows-config-store-test PRIVATE GP_CONFIG_TEMPLATE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini")
    target_link_libraries(windows-config-store-test PRIVATE advapi32 ntdll)
    add_test(NAME windows-config-store-contract COMMAND windows-config-store-test)
  endif()

  if(GPOLICE_BUILD_WINDOWS_FILE_IO_TEST)
    add_executable(windows-kernel32-file-io-test
      tests/windows-memory/kernel32_file_io_test.c
      "${PCRECOMP}/runtime/win32hle/kernel32_file_win32.c"
      "${PCRECOMP}/runtime/win32hle/hle_path.c"
      "${PCRECOMP}/runtime/win32hle/host_lite.c"
      "${PCRECOMP}/runtime/win32hle/guest_mem.c")
    target_include_directories(windows-kernel32-file-io-test PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32")
    target_compile_definitions(windows-kernel32-file-io-test PRIVATE
      RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1 HLE_WINDOWS_FILE_TEST_HOOKS=1)
    target_compile_options(windows-kernel32-file-io-test PRIVATE -Wall -Wextra -Werror)
    target_link_libraries(windows-kernel32-file-io-test PRIVATE bcrypt)
    add_test(NAME windows-kernel32-file-io COMMAND windows-kernel32-file-io-test)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_0025.c")
      find_package(Python3 COMPONENTS Interpreter REQUIRED)
      file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/campaign-test-tmp")
      add_test(NAME windows-campaign-persistence COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/campaign_selection_original.py"
        --cc "${CMAKE_C_COMPILER}"
        --work-root "${CMAKE_CURRENT_BINARY_DIR}/campaign-test-tmp"
        --windows-file-io-test "$<TARGET_FILE:windows-kernel32-file-io-test>"
        --report "${CMAKE_CURRENT_BINARY_DIR}/campaign-persistence-result.json")
      set_tests_properties(windows-campaign-persistence PROPERTIES TIMEOUT 90)
    endif()
  endif()

  if(GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST)
    add_library(windows-hle-host-driver-compile OBJECT
      "${PCRECOMP}/runtime/win32hle/host.c")
    target_include_directories(windows-hle-host-driver-compile PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32")
    target_compile_definitions(windows-hle-host-driver-compile PRIVATE
      RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
    target_compile_options(windows-hle-host-driver-compile PRIVATE -Wall -Wextra -Werror)

    add_executable(windows-hle-host-boundary-test
      tests/windows-memory/hle_host_boundary_test.c
      "${PCRECOMP}/runtime/win32hle/host_lite.c"
      "${PCRECOMP}/runtime/win32hle/guest_mem.c"
      "${PCRECOMP}/runtime/win32hle/pe_loader.c")
    target_include_directories(windows-hle-host-boundary-test PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32")
    target_compile_definitions(windows-hle-host-boundary-test PRIVATE
      RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
    target_compile_options(windows-hle-host-boundary-test PRIVATE -Wall -Wextra -Werror)
    add_dependencies(windows-hle-host-boundary-test windows-hle-host-driver-compile)
    add_test(NAME windows-hle-host-boundary COMMAND windows-hle-host-boundary-test)
  endif()

  if(GPOLICE_BUILD_WINDOWS_KERNEL32_HOST_TEST)
    if(NOT GPOLICE_BUILD_WINDOWS_HLE_HOST_TEST)
      message(FATAL_ERROR "GPOLICE_BUILD_WINDOWS_KERNEL32_HOST_TEST requires the Phase 1D HLE host boundary tests")
    endif()
    add_executable(windows-kernel32-host-services-test
      tests/windows-memory/kernel32_host_services_test.c
      "${PCRECOMP}/runtime/win32hle/kernel32.c"
      "${PCRECOMP}/runtime/win32hle/kernel32_host_services.c"
      "${PCRECOMP}/runtime/win32hle/host_lite.c"
      "${PCRECOMP}/runtime/win32hle/guest_mem.c")
    add_library(windows-kernel32-host-shims-compile OBJECT
      "${PCRECOMP}/runtime/win32hle/kernel32.c"
      "${PCRECOMP}/runtime/win32hle/kernel32_crt.c")
    target_include_directories(windows-kernel32-host-shims-compile PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32")
    target_compile_definitions(windows-kernel32-host-shims-compile PRIVATE
      RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
    target_compile_options(windows-kernel32-host-shims-compile PRIVATE -Wall -Wextra -Werror)
    target_include_directories(windows-kernel32-host-services-test PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32")
    target_compile_definitions(windows-kernel32-host-services-test PRIVATE
      RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
    target_compile_options(windows-kernel32-host-services-test PRIVATE -Wall -Wextra -Werror)
    add_test(NAME windows-kernel32-host-services COMMAND windows-kernel32-host-services-test)
    add_dependencies(windows-kernel32-host-services-test windows-kernel32-host-shims-compile)
  endif()

  add_executable(windows-sdl-gl-probe tests/windows-memory/sdl_gl_probe.c)
  target_compile_definitions(windows-sdl-gl-probe PRIVATE SDL_MAIN_HANDLED)
  target_link_libraries(windows-sdl-gl-probe PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf opengl32)
  add_test(NAME windows-sdl-gl-capability COMMAND windows-sdl-gl-probe)

  if(GPOLICE_BUILD_WINDOWS_PRODUCTION_PROBE OR GPOLICE_BUILD_WINDOWS_PRODUCTION)
    set(PCRECOMP "${CMAKE_CURRENT_SOURCE_DIR}/third_party/pcrecomp" CACHE PATH "Pinned pcrecomp checkout")
    file(GLOB WINDOWS_HLE_PROBE_SOURCES CONFIGURE_DEPENDS "${PCRECOMP}/runtime/win32hle/*.c")
    list(FILTER WINDOWS_HLE_PROBE_SOURCES EXCLUDE REGEX "_selftest\\.c$")
    # The Windows host registers kernel32_file_win32.c in place of the
    # POSIX-only kernel32_ext.c service table.
    list(FILTER WINDOWS_HLE_PROBE_SOURCES EXCLUDE REGEX "kernel32_ext\\.c$")
    if(GPOLICE_BUILD_WINDOWS_PRODUCTION)
      # kernel32_ext.c also provides the portable tracing toggle; retain it
      # through a project-owned adapter without importing POSIX file services.
      list(APPEND WINDOWS_HLE_PROBE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/windows_hle_filetrace.c")
    endif()
    add_library(windows-production-hle-objects OBJECT ${WINDOWS_HLE_PROBE_SOURCES})
    target_include_directories(windows-production-hle-objects PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32"
      "${CMAKE_CURRENT_SOURCE_DIR}/generated")
    target_link_libraries(windows-production-hle-objects PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)
    target_compile_definitions(windows-production-hle-objects PRIVATE
      RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)

    file(GLOB WINDOWS_GENERATED_PROBE_SOURCES CONFIGURE_DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_*.c")
    list(SORT WINDOWS_GENERATED_PROBE_SOURCES)
    file(GLOB WINDOWS_LIFTED_BODIES "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_0*.c")
    set_property(SOURCE ${WINDOWS_LIFTED_BODIES} APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_LOCAL_REGS)
    list(LENGTH WINDOWS_GENERATED_PROBE_SOURCES WINDOWS_GENERATED_PROBE_COUNT)
    if(NOT WINDOWS_GENERATED_PROBE_COUNT EQUAL 177)
      message(FATAL_ERROR "Windows production expected 177 generated C sources (175 lifted, dispatch and callbacks); found ${WINDOWS_GENERATED_PROBE_COUNT}")
    endif()
    foreach(source IN LISTS WINDOWS_GENERATED_PROBE_SOURCES)
      if(NOT EXISTS "${source}")
        message(FATAL_ERROR "Windows generated-C probe input is missing: ${source}")
      endif()
    endforeach()
    add_library(windows-production-generated-objects OBJECT ${WINDOWS_GENERATED_PROBE_SOURCES})
    target_include_directories(windows-production-generated-objects PRIVATE
      "${PCRECOMP}/runtime/win32hle"
      "${PCRECOMP}/runtime/recomp32"
      "${CMAKE_CURRENT_SOURCE_DIR}/generated"
      "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_definitions(windows-production-generated-objects PRIVATE
      RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
    target_compile_options(windows-production-generated-objects PRIVATE
      -include "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_funcs.h")
    add_custom_target(windows-production-compile-probe
      DEPENDS windows-production-hle-objects windows-production-generated-objects)

    add_test(NAME windows-beta2-hq-motion COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_beta2_motion.py"
      --source "${CMAKE_CURRENT_SOURCE_DIR}/assets/monitor/GPoliceMonitor.motion"
      --manifest "${CMAKE_CURRENT_SOURCE_DIR}/assets/monitor/beta2-motion-manifest.json")

    add_test(NAME windows-beta2-settings-fonts COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_beta2_settings_fonts.py"
      --common "${CMAKE_CURRENT_SOURCE_DIR}/../gp2/native/common"
      --manifest "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/ui/beta2-settings-manifest.json")

    add_executable(windows-readonly-audio-test tests/windows-memory/readonly_audio_test.c)
    target_include_directories(windows-readonly-audio-test PRIVATE src)
    target_link_options(windows-readonly-audio-test PRIVATE -municode)
    target_compile_options(windows-readonly-audio-test PRIVATE -Wall -Wextra -Werror -UNDEBUG)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/readonly-audio-private")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/readonly-audio-private/příliš-音.bin" "GPTEST")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/readonly-audio-private/empty.bin" "")
    add_test(NAME windows-readonly-audio-mapping COMMAND windows-readonly-audio-test
      "${CMAKE_CURRENT_BINARY_DIR}/readonly-audio-private/příliš-音.bin"
      "${CMAKE_CURRENT_BINARY_DIR}/readonly-audio-private/empty.bin"
      "${CMAKE_CURRENT_BINARY_DIR}/readonly-audio-private/missing.bin")

    add_executable(windows-host-cpu-count-test
      tests/windows-memory/cpu_count_test.c
      "${PCRECOMP}/runtime/win32hle/host_cpu_count.c")
    target_compile_options(windows-host-cpu-count-test PRIVATE -Wall -Wextra -Werror)
    add_test(NAME windows-host-cpu-count-affinity COMMAND windows-host-cpu-count-test)

    if(GPOLICE_BUILD_WINDOWS_PRODUCTION)
      find_package(Threads REQUIRED)
      find_package(ZLIB REQUIRED)
      # Keep this list aligned with the active Linux production source graph
      # below. A directory glob also picks up dormant experiments and tools.
      set(WINDOWS_GAME_SOURCES
        src/app_icon.c src/gameplay_menu.c src/audio_remaster.c src/sound_menu.c src/bench_input.c
        src/attract_log.c src/model_oracle.c src/native_transform.c src/native_faces.c
        src/control_menu.c src/graphics_settings.c src/graphics_menu.c src/windows_startup.c src/windows_demo_storage.c
        src/render/native_haze.c src/ship_collisions.c src/main.c
        src/projection.c src/mouse_menu.c src/config_store.c
        src/world_options.c src/keyboard_config.c src/diagnostics.c
        src/config.c src/camera_tools.c src/crash.c src/snapshot.c
        src/compat.c src/music.c src/dinput.c src/bindings.c
        src/movie_kernel.c src/controls.c src/controller_weapons.c
        src/controls_strafe.c src/cockpit_extension.c src/loadout_spin.c
        src/debug_tools.c src/debug_tools_draw.c src/demo_tools.c
        src/demo_bar.c src/resource_overrides.c
        src/resource_overrides_runtime.c)
      set(WINDOWS_GAME_SUPPORT_SOURCES ${WINDOWS_GAME_SOURCES})
      list(REMOVE_ITEM WINDOWS_GAME_SUPPORT_SOURCES src/main.c)
      set(WINDOWS_RENDERER_SOURCES
        src/crash_context.c src/render/native_render.c
        src/render/frontend_cache.c src/render/native_smaa.c
        src/render/engine_geometry.c src/render/engine_sprite.c
        src/render/engine_tinted_sprite.c src/render/engine_texture.c
        src/render/engine_bridge.c src/render/resident_world.c src/render/resident_world_draw.c src/render/oem_resources.c
        src/render/oem_runtime.c src/render/native_session.c
        src/render/engine_lines.c src/render/engine_line_variants.c
        src/render/engine_polygon_variants.c
        src/render/engine_aux_primitives.c src/render/engine_quad_family.c
        src/render/engine_scaled_entry.c src/render/engine_aux_triangle.c
        src/render/engine_general_polygon.c
        src/render/engine_general_polygon_entry.c
        src/render/shadows/project.c src/render/shadows/mask.c
        src/render/shadows/receiver-mesh.c
        src/render/shadows/native_shadow_mesh.c
        src/render/shadows/native_shadow_project.c
        src/render/shadows/native_shadow_collision.c
        src/render/shadows/native_shadow_live.c
        src/render/shadows/native_shadow_casters.c
        src/render/shadows/vehicle_shadows.c src/render/shadows/cockpit_shadows.c
        src/render/shadows/vehicle_sources.c
        src/render/shadows/native_shadow_surfaces.c
        src/render/shadows/silhouette.c
        src/render/engine_material_state.c
        src/render/engine_material_resolve.c
        src/render/engine_material_scene.c
        src/render/engine_material_initial.c
        src/render/engine_material_mode.c
        src/render/engine_live_material.c
        src/render/engine_registration_owner.c
        src/render/engine_texture_registration.c
        src/render/engine_texture_slot.c src/render/engine_ui_material.c
        src/render/engine_scaled_material.c
        src/render/engine_textured_material.c
        src/render/engine_textured_variants.c src/render/hud_text.c
        src/render/map_text.c src/render/frontend_art.c
        src/render/frontend_background.c src/render/movie_frame.c
        src/render/fps_overlay.c src/render/bitmap_text.c
        src/render/engine_rect.c)
      list(TRANSFORM WINDOWS_GAME_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
      list(TRANSFORM WINDOWS_RENDERER_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")

      add_library(windows-production-startup-objects OBJECT ${WINDOWS_GAME_SUPPORT_SOURCES})
      target_include_directories(windows-production-startup-objects PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/render"
        "${PCRECOMP}/runtime/win32hle"
        "${PCRECOMP}/runtime/recomp32"
        "${CMAKE_CURRENT_SOURCE_DIR}/generated")
      target_compile_definitions(windows-production-startup-objects PRIVATE SDL_MAIN_HANDLED)
      target_compile_options(windows-production-startup-objects PRIVATE
        -include "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_funcs.h")
      target_link_libraries(windows-production-startup-objects PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)

      add_library(windows-production-renderer STATIC ${WINDOWS_RENDERER_SOURCES})
      target_include_directories(windows-production-renderer PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/render"
        "${PCRECOMP}/runtime/win32hle"
        "${PCRECOMP}/runtime/recomp32"
        "${CMAKE_CURRENT_SOURCE_DIR}/generated")
      target_compile_definitions(windows-production-renderer PRIVATE
        RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
      target_link_libraries(windows-production-renderer PRIVATE
        SDL2::SDL2 SDL2_ttf::SDL2_ttf opengl32 ZLIB::ZLIB winpthread)

      add_library(windows-production-hle STATIC
        $<TARGET_OBJECTS:windows-production-hle-objects>)
      target_include_directories(windows-production-hle PUBLIC
        "${PCRECOMP}/runtime/win32hle"
        "${PCRECOMP}/runtime/recomp32"
        "${CMAKE_CURRENT_SOURCE_DIR}/generated")
      target_link_libraries(windows-production-hle PUBLIC SDL2::SDL2 SDL2_ttf::SDL2_ttf)

      add_executable(gpolice-campaign WIN32 src/windows_campaign_launcher.c)
      target_compile_options(gpolice-campaign PRIVATE -Wall -Wextra -Werror)
      target_link_options(gpolice-campaign PRIVATE -municode -static)
      target_link_libraries(gpolice-campaign PRIVATE shell32 user32)
      add_executable(windows-campaign-launcher-child tests/windows-memory/campaign_launcher_child.c)
      target_link_options(windows-campaign-launcher-child PRIVATE -municode -static)
      find_package(Python3 COMPONENTS Interpreter REQUIRED)
      add_test(NAME windows-campaign-launcher-contract COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/windows_campaign_launcher.py"
        --launcher "$<TARGET_FILE:gpolice-campaign>" --child "$<TARGET_FILE:windows-campaign-launcher-child>"
        --work "${CMAKE_CURRENT_BINARY_DIR}/campaign-launcher-tmp")

      if(GPOLICE_BUILD_WINDOWS_DEMO_STORAGE_TEST)
        add_executable(windows-demo-journal-test tests/windows-memory/demo_journal_test.c
          src/demo_tools.c src/windows_demo_storage.c)
        target_include_directories(windows-demo-journal-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_compile_definitions(windows-demo-journal-test PRIVATE
          SDL_MAIN_HANDLED RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1
          GP_DEMO_TOOLS_TEST_CLOCK=1)
        target_compile_options(windows-demo-journal-test PRIVATE -Wall -Wextra -Werror)
        target_link_libraries(windows-demo-journal-test PRIVATE windows-production-hle
          ws2_32 winmm gdi32 user32 advapi32 ntdll ole32 bcrypt psapi Threads::Threads)
        add_test(NAME windows-demo-journal-lifecycle COMMAND windows-demo-journal-test)
      endif()

      add_executable(gpolice-native-windows
        "${CMAKE_CURRENT_SOURCE_DIR}/src/main.c"
        $<TARGET_OBJECTS:windows-production-startup-objects>
        $<TARGET_OBJECTS:windows-production-generated-objects>)
      target_include_directories(gpolice-native-windows PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/render"
        "${PCRECOMP}/runtime/win32hle"
        "${PCRECOMP}/runtime/recomp32"
        "${CMAKE_CURRENT_SOURCE_DIR}/generated")
      target_compile_definitions(gpolice-native-windows PRIVATE SDL_MAIN_HANDLED)
      target_compile_options(gpolice-native-windows PRIVATE
        -include "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_funcs.h")
      target_link_libraries(gpolice-native-windows PRIVATE
        windows-production-renderer windows-production-hle
        SDL2::SDL2 SDL2_ttf::SDL2_ttf opengl32 ws2_32 winmm gdi32 user32
          advapi32 ntdll ole32 bcrypt psapi Threads::Threads)

      # Beta2 menu state machines: deterministic CPU input, real private INI transactions.
      foreach(menu_test graphics-menu-input control-menu-input graphics-settings)
        string(REPLACE "-" "_" menu_source "${menu_test}")
        add_executable(windows-beta2-${menu_test} tests/${menu_source}.c
          src/config.c src/config_store.c src/windows_startup.c)
        target_include_directories(windows-beta2-${menu_test} PRIVATE src
          "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
        target_compile_definitions(windows-beta2-${menu_test} PRIVATE SDL_MAIN_HANDLED)
        target_compile_options(windows-beta2-${menu_test} PRIVATE -UNDEBUG -ffunction-sections -fdata-sections)
        target_link_options(windows-beta2-${menu_test} PRIVATE -Wl,--gc-sections)
        target_link_libraries(windows-beta2-${menu_test} PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf advapi32 ntdll psapi)
        add_test(NAME windows-beta2-${menu_test} COMMAND windows-beta2-${menu_test})
      endforeach()
      target_sources(windows-beta2-graphics-menu-input PRIVATE src/graphics_settings.c)
      target_sources(windows-beta2-graphics-settings PRIVATE src/graphics_settings.c)
      target_sources(windows-beta2-control-menu-input PRIVATE src/bindings.c src/keyboard_config.c)
      target_link_libraries(windows-beta2-control-menu-input PRIVATE windows-production-hle
        ws2_32 winmm gdi32 user32 ntdll ole32 bcrypt Threads::Threads)
      add_test(NAME windows-beta2-register-handoffs COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/integrate_register_handoffs.py" --check)

      # Pure geometry plus a short hidden-context regression of the real renderer.
      add_executable(windows-bench-pace tests/bench_pace.c)
      add_test(NAME windows-bench-pace COMMAND windows-bench-pace)
      add_executable(windows-light-projection-range tests/projection_range.c)
      target_include_directories(windows-light-projection-range PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
      add_test(NAME windows-light-projection-range COMMAND windows-light-projection-range)
      add_test(NAME windows-light-projection-integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_projection_range_integration.py"
        --exe "${CMAKE_CURRENT_SOURCE_DIR}/local/oem-disc/GPOLICE.EXE")
      add_executable(windows-hud-scan-test tests/hud_scan.c)
      target_include_directories(windows-hud-scan-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
      target_compile_options(windows-hud-scan-test PRIVATE -UNDEBUG)
      add_test(NAME windows-hud-scan-crop-contract COMMAND windows-hud-scan-test)
      add_executable(windows-hud-scan-render-test tests/hud_scan_pixels.c)
      target_include_directories(windows-hud-scan-render-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/render")
      target_compile_definitions(windows-hud-scan-render-test PRIVATE SDL_MAIN_HANDLED)
      target_compile_options(windows-hud-scan-render-test PRIVATE -UNDEBUG)
      target_link_libraries(windows-hud-scan-render-test PRIVATE windows-production-renderer
        SDL2::SDL2 SDL2_ttf::SDL2_ttf opengl32 psapi)
      add_test(NAME windows-hud-scan-render-contract COMMAND windows-hud-scan-render-test)

      execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/extract_native_oracle.py"
        --out "${CMAKE_CURRENT_BINARY_DIR}/native-oracles" RESULT_VARIABLE oracle_result)
      if(NOT oracle_result EQUAL 0)
        message(FATAL_ERROR "Cannot extract exact lifted geometry oracle fixtures")
      endif()
      foreach(native_kind transform faces)
        if(native_kind STREQUAL "transform")
          set(native_address 004875B8)
        else()
          set(native_address 00489434)
        endif()
        set(lifted_oracle "${CMAKE_CURRENT_BINARY_DIR}/native-oracles/${native_address}.c")
        add_executable(windows-beta3-native-${native_kind} tests/native_${native_kind}_harness.c
          src/native_${native_kind}.c "${lifted_oracle}")
        set_source_files_properties("${lifted_oracle}" PROPERTIES COMPILE_DEFINITIONS RECOMP_LOCAL_REGS)
        target_include_directories(windows-beta3-native-${native_kind} PRIVATE
          "${PCRECOMP}/runtime/recomp32" "${PCRECOMP}/runtime/win32hle")
        target_compile_definitions(windows-beta3-native-${native_kind} PRIVATE RECOMP_X87_EXTENDED=1)
        target_compile_options(windows-beta3-native-${native_kind} PRIVATE -UNDEBUG -Wno-overflow)
        foreach(seed 1 2)
          add_test(NAME windows-beta3-native-${native_kind}-${seed}
            COMMAND windows-beta3-native-${native_kind} check 20000 ${seed})
        endforeach()
      endforeach()
      add_executable(windows-beta3-hidden-window tests/windows-memory/hidden_window_test.c)
      target_include_directories(windows-beta3-hidden-window PRIVATE
        "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
      target_compile_options(windows-beta3-hidden-window PRIVATE -UNDEBUG)
      target_compile_definitions(windows-beta3-hidden-window PRIVATE RECOMP_X87_EXTENDED=1)
      target_link_libraries(windows-beta3-hidden-window PRIVATE windows-production-hle
        SDL2::SDL2 SDL2_ttf::SDL2_ttf opengl32 ws2_32 winmm gdi32 user32 advapi32 ntdll ole32 bcrypt psapi Threads::Threads)
      add_test(NAME windows-beta3-hidden-window COMMAND windows-beta3-hidden-window)
      set_tests_properties(windows-beta3-hidden-window PROPERTIES ENVIRONMENT "GP_WINDOW_HIDDEN=1;SDL_AUDIODRIVER=dummy" TIMEOUT 30)
      # Beta3 upstream CPU and hidden real-GL regressions, unchanged algorithms.
      add_executable(windows-beta3-shadow-surfaces tests/native_shadow_surfaces.c
        src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c)
      target_include_directories(windows-beta3-shadow-surfaces PRIVATE src/render)
      target_compile_options(windows-beta3-shadow-surfaces PRIVATE -UNDEBUG)
      target_link_libraries(windows-beta3-shadow-surfaces PRIVATE winpthread m)
      add_test(NAME windows-beta3-receiver-worker COMMAND windows-beta3-shadow-surfaces)
      add_executable(windows-beta3-shadow-indexes tests/shadow_indexes.c
        src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_surfaces.c
        src/render/shadows/cockpit_shadows.c src/render/shadows/silhouette.c src/render/shadows/mask.c
        src/render/shadows/project.c src/render/shadows/receiver-mesh.c)
      target_include_directories(windows-beta3-shadow-indexes PRIVATE src/render)
      target_compile_options(windows-beta3-shadow-indexes PRIVATE -UNDEBUG)
      target_link_libraries(windows-beta3-shadow-indexes PRIVATE winpthread m)
      add_test(NAME windows-beta3-shadow-indexes COMMAND windows-beta3-shadow-indexes)
      add_test(NAME windows-beta3-shadow-indexes-linear COMMAND windows-beta3-shadow-indexes)
      set_tests_properties(windows-beta3-shadow-indexes-linear PROPERTIES ENVIRONMENT "GP_CASTER_INDEX=0")
      add_executable(windows-beta3-batch-pixels tests/native_batch_pixels.c)
      target_include_directories(windows-beta3-batch-pixels PRIVATE src/render)
      target_compile_definitions(windows-beta3-batch-pixels PRIVATE SDL_MAIN_HANDLED)
      target_compile_options(windows-beta3-batch-pixels PRIVATE -UNDEBUG)
      target_link_libraries(windows-beta3-batch-pixels PRIVATE windows-production-renderer SDL2::SDL2 SDL2_ttf::SDL2_ttf psapi)
      foreach(queue_mode 0 1 inplace)
        add_test(NAME windows-beta3-render-queue-${queue_mode} COMMAND windows-beta3-batch-pixels)
        set_tests_properties(windows-beta3-render-queue-${queue_mode} PROPERTIES
          ENVIRONMENT "GP_RENDER_THREAD=${queue_mode};GP_GPU_FRAMES=2;SDL_AUDIODRIVER=dummy" TIMEOUT 60)
      endforeach()

      # The real font loader is tested with only its GPU upload replaced.
      add_executable(windows-settings-font-loader tests/settings_font_loader.c)
      target_compile_options(windows-settings-font-loader PRIVATE -UNDEBUG -Wall -Wextra -Werror)
      find_package(Python3 COMPONENTS Interpreter REQUIRED)
      add_test(NAME windows-settings-font-contract
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_settings_font.py"
          --loader "$<TARGET_FILE:windows-settings-font-loader>" --cmake "${CMAKE_COMMAND}"
          --source "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/ui/GraphicsInterface.bin"
          --manifest "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/ui/graphics-font-manifest.json"
          --work-dir "${CMAKE_CURRENT_BINARY_DIR}/settings-font-contract")

      if(GPOLICE_BUILD_WINDOWS_STARTUP_PREFLIGHT)
        target_sources(gpolice-native-windows PRIVATE src/windows_startup_preflight.c)
        target_compile_definitions(gpolice-native-windows PRIVATE GP_WINDOWS_STARTUP_PREFLIGHT=1)
        target_compile_options(gpolice-native-windows PRIVATE -Wall -Wextra -Werror)
        # Every host-to-guest call from the production graph passes the guard;
        # ordinary launches have no active preflight selector and pass through.
        target_link_options(gpolice-native-windows PRIVATE -Wl,--wrap=hle_call_guest)
        list(APPEND WINDOWS_GAME_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/windows_startup_preflight.c")
      endif()

      # Stage the exact architecture-matched compiler runtime beside the PE.
      # Resolve it from the selected toolchain, never from PATH or a machine-wide
      # installation, and validate its identity before it enters the link graph.
      get_filename_component(GPOLICE_TOOLCHAIN_BIN "${CMAKE_C_COMPILER}" DIRECTORY)
      get_filename_component(GPOLICE_TOOLCHAIN_ROOT "${GPOLICE_TOOLCHAIN_BIN}" DIRECTORY)
      set(GPOLICE_WINPTHREAD_DLL
        "${GPOLICE_TOOLCHAIN_ROOT}/x86_64-w64-mingw32/bin/libwinpthread-1.dll")
      set(GPOLICE_WINPTHREAD_SHA256
        "849D176464140E0705BD4FDEC6974A1D6EFEBA20EFEBC13A364C58B7BF0BA594")
      if(NOT EXISTS "${GPOLICE_WINPTHREAD_DLL}")
        message(FATAL_ERROR "The selected LLVM/MinGW x64 sysroot is missing libwinpthread-1.dll: ${GPOLICE_WINPTHREAD_DLL}")
      endif()
      file(SHA256 "${GPOLICE_WINPTHREAD_DLL}" GPOLICE_WINPTHREAD_ACTUAL_SHA256)
      string(TOLOWER "${GPOLICE_WINPTHREAD_ACTUAL_SHA256}" GPOLICE_WINPTHREAD_ACTUAL_SHA256_LOWER)
      string(TOLOWER "${GPOLICE_WINPTHREAD_SHA256}" GPOLICE_WINPTHREAD_EXPECTED_SHA256_LOWER)
      if(NOT GPOLICE_WINPTHREAD_ACTUAL_SHA256_LOWER STREQUAL GPOLICE_WINPTHREAD_EXPECTED_SHA256_LOWER)
        message(FATAL_ERROR
          "Unexpected libwinpthread-1.dll identity (${GPOLICE_WINPTHREAD_ACTUAL_SHA256}); expected ${GPOLICE_WINPTHREAD_SHA256}")
      endif()
      find_program(GPOLICE_LLVM_READOBJ NAMES llvm-readobj.exe llvm-readobj
        HINTS "${GPOLICE_TOOLCHAIN_BIN}" REQUIRED)
      execute_process(COMMAND "${GPOLICE_LLVM_READOBJ}" --file-headers "${GPOLICE_WINPTHREAD_DLL}"
        RESULT_VARIABLE GPOLICE_WINPTHREAD_READOBJ_STATUS
        OUTPUT_VARIABLE GPOLICE_WINPTHREAD_HEADERS ERROR_VARIABLE GPOLICE_WINPTHREAD_READOBJ_ERROR)
      if(NOT GPOLICE_WINPTHREAD_READOBJ_STATUS EQUAL 0 OR
         NOT GPOLICE_WINPTHREAD_HEADERS MATCHES "Format: COFF-x86-64" OR
         NOT GPOLICE_WINPTHREAD_HEADERS MATCHES "Arch: x86_64")
        message(FATAL_ERROR "libwinpthread-1.dll is not a readable AMD64 PE image: ${GPOLICE_WINPTHREAD_READOBJ_ERROR}\n${GPOLICE_WINPTHREAD_HEADERS}")
      endif()
      add_custom_target(windows-settings-font-assets
        COMMAND "${CMAKE_COMMAND}"
          "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/ui/GraphicsInterface.bin"
          "-DMANIFEST=${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/ui/graphics-font-manifest.json"
          "-DDESTINATION=${CMAKE_CURRENT_BINARY_DIR}/legacy-assets/fonts/ui/GraphicsInterface.bin"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageWindowsUIFont.cmake"
        VERBATIM COMMENT "Staging manifest-verified settings font")
      # Beta2 settings fonts are embedded. This retained recovery target is manual only.

      add_custom_command(TARGET gpolice-native-windows POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
          "-DSOURCE=${GPOLICE_WINPTHREAD_DLL}"
          "-DDESTINATION=$<TARGET_FILE_DIR:gpolice-native-windows>/libwinpthread-1.dll"
          "-DEXPECTED_SHA256=${GPOLICE_WINPTHREAD_SHA256}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageWindowsRuntime.cmake"
        VERBATIM COMMENT "Staging verified x64 libwinpthread runtime")

      if(GPOLICE_BUILD_WINDOWS_AUDIO_TEST)
        find_package(Python3 COMPONENTS Interpreter REQUIRED)
        foreach(pair "music;local-cd-audio" "dsound_notify;sound-playback-notifications")
          list(GET pair 0 audio_source)
          list(GET pair 1 audio_test)
          add_executable(windows-${audio_source}-test tests/${audio_source}.c)
          target_include_directories(windows-${audio_source}-test PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src" "${PCRECOMP}/runtime/recomp32"
            "${PCRECOMP}/runtime/win32hle")
          target_compile_definitions(windows-${audio_source}-test PRIVATE SDL_MAIN_HANDLED)
          target_compile_options(windows-${audio_source}-test PRIVATE -UNDEBUG)
          target_link_libraries(windows-${audio_source}-test PRIVATE
            windows-production-hle SDL2::SDL2 SDL2_ttf::SDL2_ttf
            ws2_32 winmm gdi32 user32 advapi32 ntdll ole32 bcrypt psapi Threads::Threads)
          add_test(NAME windows-${audio_test} COMMAND windows-${audio_source}-test)
        endforeach()
        set(MUSIC_STARTUP_FIXTURE "${CMAKE_CURRENT_BINARY_DIR}/music-startup-original.c")
        add_custom_command(OUTPUT "${MUSIC_STARTUP_FIXTURE}"
          COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/music_startup_fixture.py"
            --exe "${CMAKE_CURRENT_SOURCE_DIR}/local/oem-disc/GPOLICE.EXE"
            --generated "${CMAKE_CURRENT_SOURCE_DIR}/generated" --output "${MUSIC_STARTUP_FIXTURE}"
          DEPENDS tests/music_startup_fixture.py local/oem-disc/GPOLICE.EXE
            generated/recomp_0010.c generated/recomp_0011.c generated/recomp_0082.c generated/recomp_0135.c
          VERBATIM COMMENT "Extracting hash-pinned original music startup fixture")
        set_property(SOURCE "${MUSIC_STARTUP_FIXTURE}" APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_LOCAL_REGS)
        add_executable(windows-music-startup-original-test tests/music.c
          "${MUSIC_STARTUP_FIXTURE}" src/snapshot.c)
      target_sources(windows-music-startup-original-test PRIVATE tests/windows-memory/bench_import_stub.c)
        target_include_directories(windows-music-startup-original-test PRIVATE
          "${CMAKE_CURRENT_SOURCE_DIR}/src" "${PCRECOMP}/runtime/recomp32" "${PCRECOMP}/runtime/win32hle")
        target_compile_definitions(windows-music-startup-original-test PRIVATE
          GP_MUSIC_STARTUP_ORIGINAL=1 SDL_MAIN_HANDLED RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
        target_compile_options(windows-music-startup-original-test PRIVATE -UNDEBUG)
        target_link_libraries(windows-music-startup-original-test PRIVATE
          windows-production-hle SDL2::SDL2 SDL2_ttf::SDL2_ttf
          ws2_32 winmm gdi32 user32 advapi32 ntdll ole32 bcrypt psapi Threads::Threads)
        add_test(NAME windows-music-startup-original COMMAND windows-music-startup-original-test
          "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn")
      endif()

      # Explicit diagnostic image; default game/runtime objects are unchanged.
      add_executable(windows-guest-environment-test tests/windows-memory/guest_environment_test.c)
      target_include_directories(windows-guest-environment-test PRIVATE
        "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
      target_compile_definitions(windows-guest-environment-test PRIVATE
        RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1 SDL_MAIN_HANDLED)
      target_compile_options(windows-guest-environment-test PRIVATE -Wall -Wextra -Werror)
      target_link_libraries(windows-guest-environment-test PRIVATE
        windows-production-hle SDL2::SDL2 SDL2_ttf::SDL2_ttf
        ws2_32 winmm gdi32 user32 advapi32 ntdll ole32 bcrypt psapi Threads::Threads)
      add_test(NAME windows-guest-environment-contract COMMAND windows-guest-environment-test)

      add_library(windows-observer-main OBJECT EXCLUDE_FROM_ALL src/main.c)
      foreach(property INCLUDE_DIRECTORIES COMPILE_DEFINITIONS COMPILE_OPTIONS)
        get_target_property(observer_${property} gpolice-native-windows ${property})
        set_property(TARGET windows-observer-main PROPERTY ${property} "${observer_${property}}")
      endforeach()
      target_compile_definitions(windows-observer-main PRIVATE main=gp_observer_game_main)
      target_link_libraries(windows-observer-main PRIVATE SDL2::SDL2 SDL2_ttf::SDL2_ttf)
      add_executable(gpolice-windows-observe EXCLUDE_FROM_ALL
        tests/windows-memory/runtime_observer.c
        $<TARGET_OBJECTS:windows-observer-main>
        $<TARGET_OBJECTS:windows-production-startup-objects>
        $<TARGET_OBJECTS:windows-production-generated-objects>)
      target_include_directories(gpolice-windows-observe PRIVATE ${observer_INCLUDE_DIRECTORIES})
      target_compile_definitions(gpolice-windows-observe PRIVATE SDL_MAIN_HANDLED)
      target_compile_options(gpolice-windows-observe PRIVATE -Wall -Wextra -Werror)
      get_target_property(observer_libraries gpolice-native-windows LINK_LIBRARIES)
      target_link_libraries(gpolice-windows-observe PRIVATE ${observer_libraries})
      target_link_options(gpolice-windows-observe PRIVATE
        -Wl,--wrap=SDL_GL_SwapWindow,--wrap=SDL_OpenAudioDevice)
      if(GPOLICE_BUILD_WINDOWS_STARTUP_PREFLIGHT)
        target_sources(gpolice-windows-observe PRIVATE src/windows_startup_preflight.c)
        target_link_options(gpolice-windows-observe PRIVATE -Wl,--wrap=hle_call_guest)
      endif()

      add_custom_command(TARGET gpolice-windows-observe POST_BUILD
        COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${GPOLICE_WINPTHREAD_DLL}"
          "-DDESTINATION=$<TARGET_FILE_DIR:gpolice-windows-observe>/libwinpthread-1.dll"
          "-DEXPECTED_SHA256=${GPOLICE_WINPTHREAD_SHA256}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageWindowsRuntime.cmake" VERBATIM)

      if(GPOLICE_BUILD_WINDOWS_OEM_PREFLIGHT_TEST)
        add_executable(windows-oem-import-preflight
          tests/windows-memory/oem_import_preflight.c src/windows_startup_preflight.c
          $<TARGET_OBJECTS:windows-production-startup-objects>
          $<TARGET_OBJECTS:windows-production-generated-objects>)
        target_include_directories(windows-oem-import-preflight PRIVATE
          "${CMAKE_CURRENT_SOURCE_DIR}/src"
          "${CMAKE_CURRENT_SOURCE_DIR}/src/render"
          "${PCRECOMP}/runtime/win32hle"
          "${PCRECOMP}/runtime/recomp32"
          "${CMAKE_CURRENT_SOURCE_DIR}/generated")
        target_compile_definitions(windows-oem-import-preflight PRIVATE SDL_MAIN_HANDLED)
        target_link_options(windows-oem-import-preflight PRIVATE -Wl,--wrap=hle_call_guest)
        target_compile_options(windows-oem-import-preflight PRIVATE
          -Wall -Wextra -Werror -include "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_funcs.h")
        target_link_libraries(windows-oem-import-preflight PRIVATE
          windows-production-renderer windows-production-hle
          SDL2::SDL2 SDL2_ttf::SDL2_ttf opengl32 ws2_32 winmm gdi32 user32
          advapi32 ntdll ole32 bcrypt psapi Threads::Threads)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn")
          add_test(NAME windows-oem-import-preflight
            COMMAND windows-oem-import-preflight "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn")
          add_test(NAME windows-module-filename-contract
            COMMAND windows-oem-import-preflight --module-filename-contract)
          add_test(NAME windows-joystick-capture-contract
            COMMAND windows-oem-import-preflight --joystick-capture-contract)
          add_test(NAME windows-movie-skip-input-contract
            COMMAND windows-oem-import-preflight --movie-skip-input-contract)
          find_package(Python3 COMPONENTS Interpreter REQUIRED)
          add_test(NAME windows-settings-restart-contract
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_windows_settings_restart.py"
              --runner "$<TARGET_FILE:windows-oem-import-preflight>"
              --snapshot "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn"
              --template "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini"
              --work-dir "${CMAKE_CURRENT_BINARY_DIR}/settings-restart-contract")
          add_test(NAME windows-oem-import-preflight-negative
            COMMAND "${Python3_EXECUTABLE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_windows_oem_preflight_negatives.py"
              --runner "$<TARGET_FILE:windows-oem-import-preflight>"
              --snapshot "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn"
              --oem-exe "${CMAKE_CURRENT_SOURCE_DIR}/local/oem-disc/GPOLICE.EXE"
              --work-dir "${CMAKE_CURRENT_SOURCE_DIR}/local/windows-tests/negative-fixtures")
        else()
          message(FATAL_ERROR "The OEM snapshot required by the Phase 1G-4A preflight is missing")
        endif()
      endif()

      set(WINDOWS_PRODUCTION_MANIFEST "${CMAKE_CURRENT_BINARY_DIR}/windows-production-sources.txt")
      set(WINDOWS_PRODUCTION_MANIFEST_CONTENT
        "Generated headers:\ngenerated/recomp_funcs.h\nthird_party/pcrecomp/runtime/recomp32/recomp_types.h\nGenerated C:\n")
      foreach(source IN LISTS WINDOWS_GENERATED_PROBE_SOURCES)
        file(RELATIVE_PATH relative_source "${CMAKE_CURRENT_SOURCE_DIR}" "${source}")
        string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "${relative_source}\n")
      endforeach()
      string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "HLE C:\n")
      foreach(source IN LISTS WINDOWS_HLE_PROBE_SOURCES)
        file(RELATIVE_PATH relative_source "${CMAKE_CURRENT_SOURCE_DIR}" "${source}")
        string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "${relative_source}\n")
      endforeach()
      string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "Startup C:\n")
      foreach(source IN LISTS WINDOWS_GAME_SOURCES)
        file(RELATIVE_PATH relative_source "${CMAKE_CURRENT_SOURCE_DIR}" "${source}")
        string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "${relative_source}\n")
      endforeach()
      string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "Renderer C:\n")
      foreach(source IN LISTS WINDOWS_RENDERER_SOURCES)
        file(RELATIVE_PATH relative_source "${CMAKE_CURRENT_SOURCE_DIR}" "${source}")
        string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "${relative_source}\n")
      endforeach()
      file(WRITE "${WINDOWS_PRODUCTION_MANIFEST}" "${WINDOWS_PRODUCTION_MANIFEST_CONTENT}")
      add_custom_target(windows-production-source-manifest
        DEPENDS "${WINDOWS_PRODUCTION_MANIFEST}")
      add_dependencies(gpolice-native-windows windows-production-compile-probe)
    endif()
  endif()
else()
  if(WIN32)
    message(FATAL_ERROR "The native game still uses the Linux POSIX runtime. Enable only GPOLICE_BUILD_WINDOWS_MEMORY_TEST for isolated Windows tests")
  endif()



if(GPOLICE_BUILD_GAME)
set(PCRECOMP "${CMAKE_CURRENT_SOURCE_DIR}/third_party/pcrecomp" CACHE PATH "Pinned pcrecomp checkout")
file(GLOB HLE CONFIGURE_DEPENDS "${PCRECOMP}/runtime/win32hle/*.c")
list(FILTER HLE EXCLUDE REGEX "_selftest\\.c$")
file(GLOB LIFT CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_*.c")
# Native callbacks and dispatch own the global register ABI. Only the
# numbered lifted translation units have entry locals and exit write-backs.
file(GLOB LIFTED_BODIES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_0*.c")
set_property(SOURCE ${LIFTED_BODIES} APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_LOCAL_REGS)
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  set_property(SOURCE ${LIFTED_BODIES} APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_FLAT_MEMORY)
endif()
find_package(ZLIB REQUIRED)
add_library(hle STATIC ${HLE})
target_compile_definitions(hle PUBLIC RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
target_include_directories(hle PUBLIC "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32"
  "/usr/include/SDL2")
target_compile_options(hle PRIVATE -Wno-incompatible-pointer-types)
target_link_libraries(hle PUBLIC ZLIB::ZLIB -l:libSDL2-2.0.so.0 -l:libSDL2_ttf-2.0.so.0 pthread m)
add_executable(gpolice-native src/app_icon.c src/model_oracle.c src/native_transform.c src/native_faces.c src/gameplay_menu.c src/control_menu.c src/graphics_settings.c src/graphics_menu.c src/render/native_haze.c src/render/resident_world.c
    src/render/resident_world_draw.c src/ship_collisions.c src/attract_log.c src/main.c src/projection.c src/mouse_menu.c src/config_store.c src/world_options.c src/keyboard_config.c src/diagnostics.c src/config.c src/camera_tools.c src/crash.c src/snapshot.c src/compat.c src/music.c src/dinput.c src/bindings.c src/movie_kernel.c src/controls.c src/controller_weapons.c src/controls_strafe.c src/bench_input.c ${LIFT})
# Native i386 Linux can place a PIE at the fixed address of the OEM image.
# Give the host executable a separate range in the flat 32-bit address space.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SIZEOF_VOID_P EQUAL 4 AND
   CMAKE_SYSTEM_PROCESSOR MATCHES "^(i[3-6]86|x86|x86_64|amd64|AMD64)$")
  target_link_options(gpolice-native PRIVATE -no-pie "LINKER:-Ttext-segment=0x08048000")
endif()
add_library(native-render STATIC src/crash_context.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c src/render/engine_geometry.c
  src/render/engine_sprite.c src/render/engine_tinted_sprite.c src/render/engine_texture.c src/render/engine_bridge.c
  src/render/oem_resources.c src/render/oem_runtime.c src/render/native_session.c
  src/render/engine_lines.c src/render/engine_line_variants.c src/render/engine_polygon_variants.c
  src/render/engine_aux_primitives.c src/render/engine_quad_family.c src/render/engine_scaled_entry.c src/render/engine_aux_triangle.c
  src/render/engine_general_polygon.c src/render/engine_general_polygon_entry.c
  src/render/shadows/project.c src/render/shadows/mask.c src/render/shadows/receiver-mesh.c
  src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_project.c
  src/render/shadows/native_shadow_collision.c src/render/shadows/native_shadow_live.c src/render/shadows/native_shadow_casters.c
  src/render/shadows/vehicle_shadows.c src/render/shadows/vehicle_sources.c src/render/shadows/cockpit_shadows.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/engine_material_state.c src/render/engine_material_resolve.c
  src/render/engine_material_scene.c src/render/engine_material_initial.c
  src/render/engine_material_mode.c src/render/engine_live_material.c src/render/engine_registration_owner.c
  src/render/engine_texture_registration.c src/render/engine_texture_slot.c
  src/render/engine_ui_material.c src/render/engine_scaled_material.c
  src/render/engine_textured_material.c src/render/engine_textured_variants.c
  src/render/hud_text.c src/render/map_text.c src/render/frontend_art.c
  src/render/frontend_background.c src/render/movie_frame.c src/render/fps_overlay.c src/render/bitmap_text.c src/render/engine_rect.c)
target_include_directories(native-render PUBLIC src/render)
target_link_libraries(native-render PUBLIC hle)
target_link_libraries(gpolice-native PRIVATE native-render hle)
target_sources(gpolice-native PRIVATE src/cockpit_extension.c src/loadout_spin.c src/debug_tools.c src/debug_tools_draw.c src/demo_tools.c src/demo_bar.c)
target_sources(gpolice-native PRIVATE src/resource_overrides.c src/resource_overrides_runtime.c)
target_sources(gpolice-native PRIVATE src/audio_remaster.c src/sound_menu.c)
target_compile_definitions(gpolice-native PRIVATE _GNU_SOURCE)
target_compile_options(gpolice-native PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_funcs.h -Wno-overflow -Wno-unused-label)
add_executable(hle-host-test "${PCRECOMP}/runtime/win32hle/host_selftest.c")
target_link_libraries(hle-host-test PRIVATE hle)
enable_testing()
add_executable(crt-presentation-test tests/crt_presentation.c)
target_include_directories(crt-presentation-test PRIVATE src/render)
target_link_libraries(crt-presentation-test PRIVATE m)
target_compile_options(crt-presentation-test PRIVATE -UNDEBUG)
add_test(NAME crt-presentation-timing-geometry COMMAND crt-presentation-test)
add_executable(crt-pixels-test tests/crt_pixels.c)
target_link_libraries(crt-pixels-test PRIVATE native-render)
target_compile_options(crt-pixels-test PRIVATE -UNDEBUG)
add_test(NAME crt-shader-embed COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_crt_shaders.py" --check)
add_test(NAME crt-monitor-assets COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_monitor_pack.py" --check)
add_test(NAME optional-resource-overrides COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python" "${CMAKE_CURRENT_SOURCE_DIR}/tests/resource_overrides.py")
add_test(NAME hle-host COMMAND hle-host-test)
set_tests_properties(hle-host PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_executable(registry-test tests/registry.c)
target_link_libraries(registry-test PRIVATE hle)
target_compile_options(registry-test PRIVATE -UNDEBUG)
add_test(NAME registry-enumeration COMMAND registry-test)
add_executable(input-test tests/input.c src/dinput.c src/bindings.c src/config.c)
target_link_libraries(input-test PRIVATE hle)
target_compile_options(input-test PRIVATE -UNDEBUG)
add_test(NAME input-events COMMAND input-test)
set_tests_properties(input-events PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_executable(dialog-test tests/dialog.c)
target_link_libraries(dialog-test PRIVATE hle)
target_compile_options(dialog-test PRIVATE -UNDEBUG)
add_test(NAME dialog-paint-input COMMAND dialog-test)
set_tests_properties(dialog-paint-input PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_executable(path-test "${PCRECOMP}/runtime/win32hle/hle_path_selftest.c")
target_link_libraries(path-test PRIVATE hle)
add_test(NAME private-path-overlay COMMAND path-test)
add_executable(save-overlay-test tests/save_overlay.c)
target_link_libraries(save-overlay-test PRIVATE hle)
target_compile_options(save-overlay-test PRIVATE -UNDEBUG)
add_test(NAME original-file-preservation COMMAND save-overlay-test)
add_executable(strict-dispatch-test tests/strict_dispatch.c)
target_include_directories(strict-dispatch-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(strict-dispatch-test PRIVATE RECOMP_STRICT_DISPATCH=1)
target_compile_options(strict-dispatch-test PRIVATE -UNDEBUG)
add_test(NAME strict-missing-target COMMAND strict-dispatch-test)
add_executable(x87-environment-test tests/x87_host_environment.c)
target_include_directories(x87-environment-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(x87-environment-test PRIVATE RECOMP_X87_EXTENDED=1)
target_compile_options(x87-environment-test PRIVATE -UNDEBUG)
target_link_libraries(x87-environment-test PRIVATE m)
add_test(NAME x87-host-environment COMMAND x87-environment-test)
add_executable(music-test tests/music.c)
target_link_libraries(music-test PRIVATE hle)
target_compile_options(music-test PRIVATE -UNDEBUG)
add_test(NAME local-cd-audio COMMAND music-test)
set_tests_properties(local-cd-audio PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 10)
add_executable(host-events-test tests/host_events.c)
target_link_libraries(host-events-test PRIVATE hle)
target_compile_options(host-events-test PRIVATE -UNDEBUG)
add_test(NAME threaded-host-events COMMAND host-events-test)
add_executable(movie-kernel-test tests/movie_kernel.c src/movie_kernel.c)
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  target_compile_definitions(movie-kernel-test PRIVATE RECOMP_FLAT_MEMORY)
endif()
target_include_directories(movie-kernel-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_compile_options(movie-kernel-test PRIVATE -UNDEBUG)
add_test(NAME native-movie-transform COMMAND movie-kernel-test)
add_executable(dsound-notify-test tests/dsound_notify.c)
target_link_libraries(dsound-notify-test PRIVATE hle)
target_compile_options(dsound-notify-test PRIVATE -UNDEBUG)
add_test(NAME sound-playback-notifications COMMAND dsound-notify-test)
set_tests_properties(sound-playback-notifications PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")

add_executable(controls-test tests/controls.c tests/demo_controls_stubs.c src/camera_tools.c src/config.c src/controls.c src/controller_weapons.c src/controls_strafe.c)
target_link_libraries(controls-test PRIVATE hle)
target_compile_options(controls-test PRIVATE -UNDEBUG)
add_test(NAME imported-mod-controls COMMAND controls-test)
set_tests_properties(imported-mod-controls PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_executable(strafe-adapter-test tests/controls_strafe.c src/controls_strafe.c)
target_include_directories(strafe-adapter-test PRIVATE src "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(strafe-adapter-test PRIVATE RECOMP_X87_EXTENDED=1)
target_compile_options(strafe-adapter-test PRIVATE -UNDEBUG)
target_link_libraries(strafe-adapter-test PRIVATE m)
add_test(NAME native-strafe-adapter COMMAND strafe-adapter-test)
foreach(kind motion visual speed)
  add_executable(strafe-${kind}-test tests/controls_strafe_${kind}.c)
  target_include_directories(strafe-${kind}-test PRIVATE src)
  target_compile_options(strafe-${kind}-test PRIVATE -UNDEBUG)
  target_link_libraries(strafe-${kind}-test PRIVATE m)
  add_test(NAME strafe-${kind} COMMAND strafe-${kind}-test)
endforeach()
target_sources(strafe-visual-test PRIVATE tests/controls_strafe_visual_reference.c)

add_executable(crash-report-harness tests/crash_harness.c src/crash.c src/crash_context.c)
target_include_directories(crash-report-harness PRIVATE src "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(crash-report-harness PRIVATE RECOMP_STRICT_DISPATCH=1)
target_link_libraries(crash-report-harness PRIVATE pthread)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME crash-reporting COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_reporting.py" --harness $<TARGET_FILE:crash-report-harness> --temporary-output)

add_executable(config-test tests/config.c src/config.c)
target_include_directories(config-test PRIVATE src)
target_compile_options(config-test PRIVATE -UNDEBUG)
add_test(NAME native-configuration COMMAND config-test "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini")
add_test(NAME campaign-resource-boundaries COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/audit_campaign.py")

add_executable(camera-tools-state-test tests/camera_tools_state.c)
target_include_directories(camera-tools-state-test PRIVATE src)
target_compile_options(camera-tools-state-test PRIVATE -UNDEBUG)
target_link_libraries(camera-tools-state-test PRIVATE m)
add_test(NAME native-camera-state COMMAND camera-tools-state-test)
add_executable(camera-tools-adapter-test tests/camera_tools.c src/camera_tools.c)
target_include_directories(camera-tools-adapter-test PRIVATE src)
target_compile_options(camera-tools-adapter-test PRIVATE -UNDEBUG)
target_link_libraries(camera-tools-adapter-test PRIVATE hle)
add_test(NAME native-camera-adapter COMMAND camera-tools-adapter-test)
set_tests_properties(native-camera-adapter PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-camera-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_camera_tools_integration.py")

add_executable(keyboard-config-test tests/keyboard_config.c src/keyboard_config.c src/config.c)
target_include_directories(keyboard-config-test PRIVATE src)
target_compile_options(keyboard-config-test PRIVATE -UNDEBUG)
target_link_libraries(keyboard-config-test PRIVATE hle)
add_test(NAME native-keyboard-settings COMMAND keyboard-config-test)
set_tests_properties(native-keyboard-settings PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-keyboard-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/keyboard_config_integration.py")

add_executable(world-options-test tests/world_options.c src/world_options.c)
target_include_directories(world-options-test PRIVATE src "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(world-options-test PRIVATE RECOMP_X87_EXTENDED=1)
target_compile_options(world-options-test PRIVATE -UNDEBUG)
target_link_libraries(world-options-test PRIVATE m)
add_test(NAME native-world-options COMMAND world-options-test)
add_test(NAME native-settings-migration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/import_mod_settings.py")
add_executable(checked-memory-test tests/checked_memory.c)
target_compile_options(checked-memory-test PRIVATE -UNDEBUG)
target_link_libraries(checked-memory-test PRIVATE hle)
add_test(NAME checked-native-resource-reads COMMAND checked-memory-test)

add_executable(config-store-test tests/config_store.c src/config.c src/config_store.c)
target_include_directories(config-store-test PRIVATE src)
target_compile_options(config-store-test PRIVATE -UNDEBUG)
add_test(NAME native-settings-persistence COMMAND config-store-test)
add_executable(mouse-menu-test tests/mouse_menu.c src/mouse_menu.c src/config.c src/config_store.c)
target_include_directories(mouse-menu-test PRIVATE src)
target_compile_options(mouse-menu-test PRIVATE -UNDEBUG)
target_link_libraries(mouse-menu-test PRIVATE hle)
add_test(NAME native-mouse-menu COMMAND mouse-menu-test)
set_tests_properties(native-mouse-menu PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-mouse-menu-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_menu_integration.py")
add_test(NAME native-mouse-original-hit-testing COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_menu_hit_original.py")
add_test(NAME native-mouse-original-activity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_activity_original.py")

add_executable(projection-test tests/projection.c src/projection.c)
target_include_directories(projection-test PRIVATE src "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(projection-test PRIVATE RECOMP_X87_EXTENDED=1)
target_compile_options(projection-test PRIVATE -UNDEBUG)
target_link_libraries(projection-test PRIVATE m)
add_test(NAME native-projection COMMAND projection-test)

foreach(kind geometry texture oem)
  add_executable(native-render-${kind}-test tests/native_render_${kind}.c)
  target_link_libraries(native-render-${kind}-test PRIVATE native-render)
  target_compile_options(native-render-${kind}-test PRIVATE -UNDEBUG)
  add_test(NAME native-render-${kind} COMMAND native-render-${kind}-test)
endforeach()
add_executable(native-render-line-variants-test tests/native_render_line_variants.c src/render/engine_line_variants.c)
target_include_directories(native-render-line-variants-test PRIVATE src/render)
target_link_libraries(native-render-line-variants-test PRIVATE m)
target_compile_options(native-render-line-variants-test PRIVATE -UNDEBUG)
add_test(NAME native-render-line-variants COMMAND native-render-line-variants-test)
# These pixel fixtures need an owned display; tests/native_render_driver.py
# creates and cleans one explicitly, so ordinary CTest never uses the desktop.
add_executable(native-render-pixels-test tests/native_render.c tests/native_guest_stubs.c)
target_link_libraries(native-render-pixels-test PRIVATE native-render)
target_compile_options(native-render-pixels-test PRIVATE -UNDEBUG)
add_executable(native-render-line-pixels-test tests/native_render_line_pixels.c src/render/engine_line_variants.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-render-line-pixels-test PRIVATE src/render)
target_link_libraries(native-render-line-pixels-test PRIVATE hle)
target_compile_options(native-render-line-pixels-test PRIVATE -UNDEBUG)
add_executable(native-render-session-test tests/native_render_session.c tests/native_guest_stubs.c)
target_link_libraries(native-render-session-test PRIVATE native-render)
target_compile_options(native-render-session-test PRIVATE -UNDEBUG)

add_executable(frontend-art-test tests/frontend_art.c src/render/frontend_art.c)
target_include_directories(frontend-art-test PRIVATE src)
target_link_libraries(frontend-art-test PRIVATE m)
target_compile_options(frontend-art-test PRIVATE -UNDEBUG)
add_test(NAME native-frontend-master-art COMMAND frontend-art-test "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin")
add_test(NAME preserved-frontend-assets COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/frontend_assets.py")
add_executable(frontend-background-test tests/frontend_background.c src/render/frontend_background.c src/render/frontend_art.c src/render/engine_sprite.c)
target_include_directories(frontend-background-test PRIVATE src)
target_link_libraries(frontend-background-test PRIVATE m)
target_compile_options(frontend-background-test PRIVATE -UNDEBUG)
add_test(NAME native-frontend-image-resources COMMAND frontend-background-test "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin")
add_executable(hud-map-text-test tests/hud_map_text.c src/render/hud_text.c src/render/map_text.c)
target_include_directories(hud-map-text-test PRIVATE src)
target_compile_options(hud-map-text-test PRIVATE -UNDEBUG)
target_link_libraries(hud-map-text-test PRIVATE m)
add_test(NAME native-hud-map-text COMMAND hud-map-text-test)
add_executable(hud-coverage-test tests/hud_coverage.c)
target_include_directories(hud-coverage-test PRIVATE src)
target_compile_options(hud-coverage-test PRIVATE -UNDEBUG)
add_test(NAME native-hud-glyph-coverage COMMAND hud-coverage-test)
add_executable(hud-scan-test tests/hud_scan.c)
target_include_directories(hud-scan-test PRIVATE src)
target_compile_options(hud-scan-test PRIVATE -UNDEBUG)
target_link_libraries(hud-scan-test PRIVATE m)
add_test(NAME native-hud-scan-crop-contract COMMAND hud-scan-test)
add_test(NAME native-presentation-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/presentation_integration.py")

add_executable(fps-overlay-test tests/fps_overlay.c src/render/fps_overlay.c)
target_include_directories(fps-overlay-test PRIVATE src/render)
target_link_libraries(fps-overlay-test PRIVATE m)
target_compile_options(fps-overlay-test PRIVATE -UNDEBUG)
add_test(NAME native-fps-overlay COMMAND fps-overlay-test)
add_executable(fps-overlay-pixels-test tests/fps_overlay_pixels.c src/render/fps_overlay.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(fps-overlay-pixels-test PRIVATE src/render)
target_link_libraries(fps-overlay-pixels-test PRIVATE hle)
target_compile_options(fps-overlay-pixels-test PRIVATE -UNDEBUG)
add_executable(native-movie-pixels-test tests/native_movie_pixels.c src/render/movie_frame.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-movie-pixels-test PRIVATE src/render)
target_link_libraries(native-movie-pixels-test PRIVATE hle)
target_compile_options(native-movie-pixels-test PRIVATE -UNDEBUG)
add_executable(native-render-rect-test tests/native_render_rect.c src/render/engine_rect.c)
target_include_directories(native-render-rect-test PRIVATE src/render)
target_link_libraries(native-render-rect-test PRIVATE m)
target_compile_options(native-render-rect-test PRIVATE -UNDEBUG)
add_test(NAME native-render-rectangle COMMAND native-render-rect-test)
add_executable(native-render-rect-pixels-test tests/native_render_rect_pixels.c src/render/engine_rect.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-render-rect-pixels-test PRIVATE src/render)
target_link_libraries(native-render-rect-pixels-test PRIVATE hle)
target_compile_options(native-render-rect-pixels-test PRIVATE -UNDEBUG)
add_executable(native-sprite-storage-test tests/native_sprite_storage.c src/render/engine_sprite.c)
target_include_directories(native-sprite-storage-test PRIVATE src/render)
target_link_libraries(native-sprite-storage-test PRIVATE m)
target_compile_options(native-sprite-storage-test PRIVATE -UNDEBUG)
add_test(NAME native-sprite-storage COMMAND native-sprite-storage-test)
add_executable(native-sprite-storage-pixels-test tests/native_sprite_storage_pixels.c src/render/engine_sprite.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-sprite-storage-pixels-test PRIVATE src/render)
target_link_libraries(native-sprite-storage-pixels-test PRIVATE hle)
target_compile_options(native-sprite-storage-pixels-test PRIVATE -UNDEBUG)
add_executable(native-tinted-sprite-test tests/native_tinted_sprite.c src/render/engine_tinted_sprite.c src/render/engine_quad_family.c src/render/engine_bridge.c)
target_include_directories(native-tinted-sprite-test PRIVATE src/render)
target_link_libraries(native-tinted-sprite-test PRIVATE m)
target_compile_options(native-tinted-sprite-test PRIVATE -UNDEBUG)
add_test(NAME native-tinted-sprite COMMAND native-tinted-sprite-test)
add_executable(native-tinted-sprite-pixels-test tests/native_tinted_sprite_pixels.c src/render/engine_tinted_sprite.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-tinted-sprite-pixels-test PRIVATE src/render)
target_link_libraries(native-tinted-sprite-pixels-test PRIVATE hle)
target_compile_options(native-tinted-sprite-pixels-test PRIVATE -UNDEBUG)
add_executable(native-polygon-variants-test tests/native_polygon_variants.c src/render/engine_polygon_variants.c)
target_include_directories(native-polygon-variants-test PRIVATE src/render tests)
target_link_libraries(native-polygon-variants-test PRIVATE m)
target_compile_options(native-polygon-variants-test PRIVATE -UNDEBUG)
add_test(NAME native-polygon-variants COMMAND native-polygon-variants-test)
add_executable(native-engine-view-test tests/native_engine_view.c src/render/engine_bridge.c
  src/render/engine_geometry.c src/render/engine_sprite.c src/render/engine_tinted_sprite.c src/render/engine_quad_family.c)
target_include_directories(native-engine-view-test PRIVATE src/render)
target_link_libraries(native-engine-view-test PRIVATE m)
target_compile_options(native-engine-view-test PRIVATE -UNDEBUG)
add_test(NAME native-engine-view COMMAND native-engine-view-test)
add_executable(native-render-aux-test tests/native_render_aux.c src/render/engine_aux_primitives.c)
target_include_directories(native-render-aux-test PRIVATE src/render)
target_link_libraries(native-render-aux-test PRIVATE m)
target_compile_options(native-render-aux-test PRIVATE -UNDEBUG)
add_test(NAME native-render-aux COMMAND native-render-aux-test)
add_executable(native-quad-family-test tests/native_quad_family.c src/render/engine_quad_family.c)
target_include_directories(native-quad-family-test PRIVATE src/render)
target_link_libraries(native-quad-family-test PRIVATE m)
target_compile_options(native-quad-family-test PRIVATE -UNDEBUG)
add_test(NAME native-quad-family COMMAND native-quad-family-test)
add_executable(native-quad-family-adapter-test tests/native_quad_family_adapter.c src/render/engine_quad_family.c src/render/engine_bridge.c)
target_include_directories(native-quad-family-adapter-test PRIVATE src/render)
target_link_libraries(native-quad-family-adapter-test PRIVATE m)
target_compile_options(native-quad-family-adapter-test PRIVATE -UNDEBUG)
add_test(NAME native-quad-family-adapter COMMAND native-quad-family-adapter-test)
add_executable(native-textured-variants-test tests/native_textured_variants.c src/render/engine_textured_variants.c)
target_include_directories(native-textured-variants-test PRIVATE src/render)
target_link_libraries(native-textured-variants-test PRIVATE m)
target_compile_options(native-textured-variants-test PRIVATE -UNDEBUG)
add_test(NAME native-textured-variants COMMAND native-textured-variants-test)
add_executable(native-textured-clip-pixels-test tests/native_textured_clip_pixels.c
  src/render/engine_textured_variants.c src/render/engine_geometry.c src/render/engine_material_resolve.c src/render/engine_live_material.c src/render/native_render.c
  src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-textured-clip-pixels-test PRIVATE src/render)
target_link_libraries(native-textured-clip-pixels-test PRIVATE hle)
target_compile_options(native-textured-clip-pixels-test PRIVATE -UNDEBUG)
add_test(NAME native-textured-clip-pixels COMMAND native-textured-clip-pixels-test)
add_executable(native-material-state-test tests/native_material_state.c src/render/engine_material_state.c)
target_include_directories(native-material-state-test PRIVATE src/render)
target_compile_options(native-material-state-test PRIVATE -UNDEBUG)
add_test(NAME native-material-state COMMAND native-material-state-test)
add_executable(native-material-state-ui-test tests/native_material_state_ui.c
  src/render/engine_material_state.c src/render/engine_ui_material.c)
target_include_directories(native-material-state-ui-test PRIVATE src/render)
target_compile_options(native-material-state-ui-test PRIVATE -UNDEBUG)
add_test(NAME native-material-state-ui COMMAND native-material-state-ui-test)
add_executable(native-material-scene-test tests/native_material_scene.c src/render/engine_material_scene.c)
target_include_directories(native-material-scene-test PRIVATE src/render)
target_compile_options(native-material-scene-test PRIVATE -UNDEBUG)
add_test(NAME native-material-scene COMMAND native-material-scene-test)
add_executable(native-material-initial-test tests/native_material_initial.c src/render/engine_material_initial.c)
target_include_directories(native-material-initial-test PRIVATE src/render)
target_compile_options(native-material-initial-test PRIVATE -UNDEBUG)
add_test(NAME native-material-initial COMMAND native-material-initial-test)
add_executable(native-material-mode-test tests/native_material_mode.c src/render/engine_material_mode.c)
target_include_directories(native-material-mode-test PRIVATE src/render)
target_compile_options(native-material-mode-test PRIVATE -UNDEBUG)
add_test(NAME native-material-mode COMMAND native-material-mode-test)
add_executable(native-texture-registration-test tests/native_texture_registration.c src/render/engine_texture_registration.c)
target_include_directories(native-texture-registration-test PRIVATE src/render)
target_compile_options(native-texture-registration-test PRIVATE -UNDEBUG)
add_test(NAME native-texture-registration COMMAND native-texture-registration-test)
add_executable(native-texture-slot-test tests/native_texture_slot.c src/render/engine_texture_slot.c)
target_include_directories(native-texture-slot-test PRIVATE src/render)
target_compile_options(native-texture-slot-test PRIVATE -UNDEBUG)
add_test(NAME native-texture-slot COMMAND native-texture-slot-test)
add_executable(native-textured-material-test tests/native_textured_material.c src/render/engine_textured_material.c)
target_include_directories(native-textured-material-test PRIVATE src/render)
target_compile_options(native-textured-material-test PRIVATE -UNDEBUG)
add_test(NAME native-textured-material COMMAND native-textured-material-test)
add_executable(native-ui-material-test tests/native_ui_material.c src/render/engine_ui_material.c)
target_include_directories(native-ui-material-test PRIVATE src/render)
target_compile_options(native-ui-material-test PRIVATE -UNDEBUG)
add_test(NAME native-ui-material COMMAND native-ui-material-test)
add_executable(native-material-resolve-test tests/native_material_resolve.c src/render/engine_material_resolve.c)
target_include_directories(native-material-resolve-test PRIVATE src/render)
target_compile_options(native-material-resolve-test PRIVATE -UNDEBUG)
add_test(NAME native-material-resolve COMMAND native-material-resolve-test)
add_executable(native-scaled-material-test tests/native_scaled_material.c src/render/engine_scaled_material.c)
target_include_directories(native-scaled-material-test PRIVATE src/render)
target_compile_options(native-scaled-material-test PRIVATE -UNDEBUG)
add_test(NAME native-scaled-material COMMAND native-scaled-material-test)
add_executable(native-quad-family-pixels-test tests/native_quad_family_pixels.c src/render/engine_quad_family.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-quad-family-pixels-test PRIVATE src/render)
target_link_libraries(native-quad-family-pixels-test PRIVATE hle)
target_compile_options(native-quad-family-pixels-test PRIVATE -UNDEBUG)
add_executable(native-render-aux-pixels-test tests/native_render_aux_pixels.c src/render/engine_aux_primitives.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-render-aux-pixels-test PRIVATE src/render)
target_link_libraries(native-render-aux-pixels-test PRIVATE hle)
target_compile_options(native-render-aux-pixels-test PRIVATE -UNDEBUG)
add_executable(native-render-material-pixels-test tests/native_render_material_pixels.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-render-material-pixels-test PRIVATE src/render)
target_link_libraries(native-render-material-pixels-test PRIVATE hle)
target_compile_options(native-render-material-pixels-test PRIVATE -UNDEBUG)
add_executable(native-effect-key-pixels-test tests/native_effect_key_pixels.c src/render/engine_texture.c src/render/engine_material_resolve.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-effect-key-pixels-test PRIVATE src/render)
target_link_libraries(native-effect-key-pixels-test PRIVATE hle)
target_compile_options(native-effect-key-pixels-test PRIVATE -UNDEBUG)
add_test(NAME native-effect-key-pixels COMMAND native-effect-key-pixels-test)
add_executable(native-batch-pixels-test tests/native_batch_pixels.c
  src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-batch-pixels-test PRIVATE src/render)
target_link_libraries(native-batch-pixels-test PRIVATE hle)
target_compile_options(native-batch-pixels-test PRIVATE -UNDEBUG)
add_test(NAME native-batch-pixels COMMAND native-batch-pixels-test)
add_executable(native-polygon-pixels-test tests/native_polygon_pixels.c src/render/engine_polygon_variants.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(native-polygon-pixels-test PRIVATE src/render tests)
target_link_libraries(native-polygon-pixels-test PRIVATE hle)
target_compile_options(native-polygon-pixels-test PRIVATE -UNDEBUG)
add_test(NAME native-polygon-pixels COMMAND native-polygon-pixels-test)
# Geometry-only adapters explicitly leave session material ownership unbound.
foreach(t native-render-line-variants-test native-render-line-pixels-test
    native-render-rect-test native-render-rect-pixels-test native-polygon-variants-test
    native-render-aux-test native-render-aux-pixels-test native-polygon-pixels-test)
  target_sources(${t} PRIVATE tests/native_live_material_stubs.c src/render/engine_material_state.c)
endforeach()
foreach(t native-tinted-sprite-test native-engine-view-test native-quad-family-adapter-test)
  target_sources(${t} PRIVATE tests/native_live_material_stubs.c tests/native_session_stubs.c
    src/render/engine_material_state.c src/render/engine_ui_material.c
    src/render/engine_textured_material.c src/render/engine_textured_variants.c)
endforeach()
add_executable(native-material-owner-test tests/native_material_owner.c src/render/engine_material_state.c src/render/engine_material_initial.c src/render/engine_material_scene.c)
target_include_directories(native-material-owner-test PRIVATE src/render)
target_compile_options(native-material-owner-test PRIVATE -UNDEBUG)
add_test(NAME native-material-owner COMMAND native-material-owner-test)
add_executable(native-material-commit-test tests/native_material_commit.c src/render/engine_live_material.c)
target_include_directories(native-material-commit-test PRIVATE src/render)
target_compile_options(native-material-commit-test PRIVATE -UNDEBUG)
add_test(NAME native-material-commit COMMAND native-material-commit-test)
add_executable(native-registration-owner-test tests/native_registration_owner.c src/render/engine_registration_owner.c src/render/engine_texture_registration.c src/render/engine_texture_slot.c)
target_include_directories(native-registration-owner-test PRIVATE src/render)
target_compile_options(native-registration-owner-test PRIVATE -UNDEBUG)
add_test(NAME native-registration-owner COMMAND native-registration-owner-test)

add_executable(native-scaled-entry-test tests/native_scaled_entry.c src/render/engine_scaled_entry.c src/render/engine_quad_family.c src/render/engine_scaled_material.c)
target_include_directories(native-scaled-entry-test PRIVATE src/render)
target_link_libraries(native-scaled-entry-test PRIVATE m)
target_compile_options(native-scaled-entry-test PRIVATE -UNDEBUG)
add_test(NAME native-scaled-entry COMMAND native-scaled-entry-test)
add_executable(loadout-spin-test tests/loadout_spin.c src/loadout_spin.c)
target_include_directories(loadout-spin-test PRIVATE src)
target_compile_options(loadout-spin-test PRIVATE -UNDEBUG)
add_test(NAME loadout-spin COMMAND loadout-spin-test)
add_executable(native-smaa-test tests/native_smaa.c src/render/native_smaa.c)
target_link_libraries(native-smaa-test PRIVATE hle GL)
target_compile_options(native-smaa-test PRIVATE -UNDEBUG)
add_test(NAME native-smaa-pixels COMMAND native-smaa-test)
set_tests_properties(native-smaa-pixels PROPERTIES SKIP_RETURN_CODE 77)
add_executable(native-smaa-renderer-test tests/native_smaa_renderer.c)
target_link_libraries(native-smaa-renderer-test PRIVATE native-render)
target_compile_options(native-smaa-renderer-test PRIVATE -UNDEBUG)
add_test(NAME native-smaa-renderer COMMAND native-smaa-renderer-test)
set_tests_properties(native-smaa-renderer PROPERTIES SKIP_RETURN_CODE 77)
add_executable(native-aspect-test tests/native_aspect.c)
target_link_libraries(native-aspect-test PRIVATE native-render)
target_compile_options(native-aspect-test PRIVATE -UNDEBUG)
add_test(NAME native-aspect-viewport COMMAND native-aspect-test)
add_executable(native-aspect-pixels-test tests/native_aspect_pixels.c)
target_link_libraries(native-aspect-pixels-test PRIVATE native-render)
target_compile_options(native-aspect-pixels-test PRIVATE -UNDEBUG)
add_test(NAME native-aspect-pixels COMMAND native-aspect-pixels-test)
set_tests_properties(native-aspect-pixels PROPERTIES SKIP_RETURN_CODE 77)

add_executable(native-aux-triangle-test tests/native_aux_triangle.c src/render/engine_aux_triangle.c src/render/engine_material_state.c)
target_include_directories(native-aux-triangle-test PRIVATE src/render)
target_compile_options(native-aux-triangle-test PRIVATE -UNDEBUG)
add_test(NAME native-aux-triangle COMMAND native-aux-triangle-test)
add_executable(native-texture-stage-test tests/native_texture_stage.c src/render/engine_texture.c)
target_include_directories(native-texture-stage-test PRIVATE src/render)
target_compile_options(native-texture-stage-test PRIVATE -UNDEBUG)
add_test(NAME native-texture-stage COMMAND native-texture-stage-test)
add_executable(native-texture-capacity-test tests/native_texture_capacity.c src/render/engine_texture.c)
target_include_directories(native-texture-capacity-test PRIVATE src/render)
target_compile_options(native-texture-capacity-test PRIVATE -UNDEBUG)
add_test(NAME native-texture-capacity COMMAND native-texture-capacity-test)
add_executable(native-general-polygon-test tests/native_general_polygon.c
  src/render/engine_general_polygon.c src/render/engine_general_polygon_entry.c
  src/render/engine_material_state.c)
target_include_directories(native-general-polygon-test PRIVATE src/render)
target_compile_options(native-general-polygon-test PRIVATE -UNDEBUG)
target_link_libraries(native-general-polygon-test PRIVATE m)
add_test(NAME native-general-polygon COMMAND native-general-polygon-test)
add_executable(native-shadow-mesh-test tests/native_shadow_mesh.c
  src/render/shadows/project.c src/render/shadows/mask.c
  src/render/shadows/receiver-mesh.c src/render/shadows/native_shadow_mesh.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c)
target_include_directories(native-shadow-mesh-test PRIVATE src/render src/render/shadows)
target_link_libraries(native-shadow-mesh-test PRIVATE m pthread)
target_compile_options(native-shadow-mesh-test PRIVATE -UNDEBUG)
add_test(NAME native-shadow-mesh COMMAND native-shadow-mesh-test)
add_executable(native-shadow-project-test tests/native_shadow_project.c
  src/render/shadows/project.c src/render/shadows/mask.c
  src/render/shadows/receiver-mesh.c src/render/shadows/native_shadow_mesh.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c src/render/shadows/native_shadow_project.c)
target_include_directories(native-shadow-project-test PRIVATE src/render src/render/shadows)
target_link_libraries(native-shadow-project-test PRIVATE m pthread)
target_compile_options(native-shadow-project-test PRIVATE -UNDEBUG)
add_test(NAME native-shadow-project COMMAND native-shadow-project-test)
add_executable(native-shadow-pixels-test tests/native_shadow_pixels.c
  src/render/shadows/project.c src/render/shadows/mask.c
  src/render/shadows/receiver-mesh.c src/render/shadows/native_shadow_mesh.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c src/render/shadows/native_shadow_project.c src/render/native_render.c
  src/render/frontend_cache.c src/render/native_smaa.c
  src/render/engine_live_material.c src/render/engine_material_state.c src/render/engine_material_resolve.c)
target_include_directories(native-shadow-pixels-test PRIVATE src/render src/render/shadows)
target_link_libraries(native-shadow-pixels-test PRIVATE hle)
target_compile_options(native-shadow-pixels-test PRIVATE -UNDEBUG)
add_executable(native-shadow-collision-test tests/native_shadow_collision.c
  src/render/shadows/native_shadow_collision.c)
target_include_directories(native-shadow-collision-test PRIVATE src/render src/render/shadows)
target_link_libraries(native-shadow-collision-test PRIVATE hle)
target_compile_options(native-shadow-collision-test PRIVATE -UNDEBUG)
add_test(NAME native-shadow-collision COMMAND native-shadow-collision-test)
add_executable(native-shadow-live-test tests/native_shadow_live.c
  src/render/shadows/native_shadow_live.c src/render/shadows/native_shadow_casters.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/shadows/vehicle_shadows.c src/render/shadows/vehicle_sources.c src/render/shadows/cockpit_shadows.c)
target_include_directories(native-shadow-live-test PRIVATE src/render src/render/shadows)
target_link_libraries(native-shadow-live-test PRIVATE hle)
target_compile_options(native-shadow-live-test PRIVATE -UNDEBUG)
add_test(NAME native-shadow-live COMMAND native-shadow-live-test)
add_test(NAME native-shadow-source-integration COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_shadow_integration.py")
add_test(NAME lifted-native-register-handoffs COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/integrate_register_handoffs.py" --check)
add_test(NAME verified-oem-callback-integration COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/callback_integration.py")

add_executable(native-frontend-cache-test tests/native_frontend_cache.c src/render/frontend_cache.c)
target_include_directories(native-frontend-cache-test PRIVATE src/render)
target_compile_options(native-frontend-cache-test PRIVATE -UNDEBUG)
add_test(NAME native-frontend-cache COMMAND native-frontend-cache-test)
add_executable(native-frontend-cache-pixels-test tests/native_frontend_cache_pixels.c)
target_link_libraries(native-frontend-cache-pixels-test PRIVATE native-render)
target_compile_options(native-frontend-cache-pixels-test PRIVATE -UNDEBUG)

add_executable(native-depth-layers-test tests/native_depth_layers.c
  src/render/engine_polygon_variants.c
  src/render/engine_live_material.c src/render/engine_material_state.c
  src/render/engine_material_resolve.c)
target_include_directories(native-depth-layers-test PRIVATE src/render)
target_link_libraries(native-depth-layers-test PRIVATE hle)
target_compile_options(native-depth-layers-test PRIVATE -UNDEBUG)
add_test(NAME native-depth-layers COMMAND native-depth-layers-test)

add_executable(native-shadow-surfaces-test tests/native_shadow_surfaces.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c)
target_include_directories(native-shadow-surfaces-test PRIVATE src/render)
target_link_libraries(native-shadow-surfaces-test PRIVATE m pthread)
target_compile_options(native-shadow-surfaces-test PRIVATE -UNDEBUG)
add_test(NAME native-shadow-surfaces COMMAND native-shadow-surfaces-test)

add_executable(native-shadow-silhouette-test tests/native_shadow_silhouette.c src/render/shadows/silhouette.c)
target_include_directories(native-shadow-silhouette-test PRIVATE src/render)
target_link_libraries(native-shadow-silhouette-test PRIVATE m)
target_compile_options(native-shadow-silhouette-test PRIVATE -UNDEBUG)
add_test(NAME native-shadow-silhouette COMMAND native-shadow-silhouette-test)
add_executable(vehicle-shadows-test tests/vehicle_shadows.c
  src/render/shadows/vehicle_shadows.c src/render/shadows/native_shadow_mesh.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/shadows/mask.c src/render/shadows/project.c src/render/shadows/receiver-mesh.c)
target_include_directories(vehicle-shadows-test PRIVATE src/render)
target_link_libraries(vehicle-shadows-test PRIVATE m pthread)
target_compile_options(vehicle-shadows-test PRIVATE -UNDEBUG)
add_test(NAME vehicle-shadows COMMAND vehicle-shadows-test)
add_executable(shadow-optimization-test tests/shadow_optimization.c
  tests/shadow_frame_replay.c tests/reference/vehicle_before_opt.c src/render/shadows/vehicle_shadows.c
  tests/reference/shadow_surfaces_before_opt.c tests/reference/shadow_silhouette_before_opt.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c)
target_include_directories(shadow-optimization-test PRIVATE src/render src/render/shadows)
target_link_libraries(shadow-optimization-test PRIVATE m pthread)
target_compile_options(shadow-optimization-test PRIVATE -UNDEBUG)
add_test(NAME shadow-optimization COMMAND shadow-optimization-test)

add_executable(shadow-casters-test tests/shadow_casters.c
  src/render/shadows/native_shadow_casters.c src/render/shadows/vehicle_sources.c)
target_include_directories(shadow-casters-test PRIVATE src/render)
target_compile_options(shadow-casters-test PRIVATE -UNDEBUG)
add_test(NAME shadow-casters COMMAND shadow-casters-test)
# Traffic-density lookup indexes (9 December 2026): indexed against linear scans,
# then again with GP_CASTER_INDEX=0, where both sides scan.
add_executable(shadow-indexes-test tests/shadow_indexes.c
  src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_surfaces.c
  src/render/shadows/silhouette.c src/render/shadows/mask.c src/render/shadows/project.c
  src/render/shadows/receiver-mesh.c)
target_include_directories(shadow-indexes-test PRIVATE src/render)
target_link_libraries(shadow-indexes-test PRIVATE m pthread)
target_compile_options(shadow-indexes-test PRIVATE -UNDEBUG)
add_test(NAME shadow-indexes COMMAND shadow-indexes-test)
add_test(NAME shadow-indexes-linear COMMAND shadow-indexes-test)
set_tests_properties(shadow-indexes-linear PROPERTIES ENVIRONMENT "GP_CASTER_INDEX=0")

add_executable(shadow-receivers-test tests/shadow_receivers.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c)
target_include_directories(shadow-receivers-test PRIVATE src/render)
target_link_libraries(shadow-receivers-test PRIVATE m pthread)
target_compile_options(shadow-receivers-test PRIVATE -UNDEBUG)
add_test(NAME shadow-receivers COMMAND shadow-receivers-test)

add_executable(native-shadow-stencil-test tests/native_shadow_stencil.c)
target_include_directories(native-shadow-stencil-test PRIVATE src/render)
target_link_libraries(native-shadow-stencil-test PRIVATE native-render)
target_compile_options(native-shadow-stencil-test PRIVATE -UNDEBUG)
# GPU fixture (docs/SHADOWS.md#cockpit-shadows); run with a display, optionally
# GP_TEST_LEGACY=1 or GP_TEST_LEGACY=nostencil and an MSAA sample count.
add_executable(cockpit-shadows-test tests/cockpit_shadows.c)
target_include_directories(cockpit-shadows-test PRIVATE src/render)
target_link_libraries(cockpit-shadows-test PRIVATE native-render m)
target_compile_options(cockpit-shadows-test PRIVATE -UNDEBUG)
add_executable(shadow-gpu-benchmark tests/shadow_gpu_benchmark.c)
target_include_directories(shadow-gpu-benchmark PRIVATE src/render)
target_link_libraries(shadow-gpu-benchmark PRIVATE native-render)
target_compile_options(shadow-gpu-benchmark PRIVATE -UNDEBUG)
add_executable(shadow-batch-compare tests/shadow_batch_compare.c)
target_include_directories(shadow-batch-compare PRIVATE src/render)
target_link_libraries(shadow-batch-compare PRIVATE native-render m)
target_compile_options(shadow-batch-compare PRIVATE -UNDEBUG)
target_compile_definitions(shadow-batch-compare PRIVATE GP_SHADOW_BATCH_INFO=1)

# Owned-display smoke compositing and GPU timing fixture; no desktop launch.
add_executable(native-smoke-pixels-test tests/native_smoke_pixels.c)
target_include_directories(native-smoke-pixels-test PRIVATE src/render)
target_link_libraries(native-smoke-pixels-test PRIVATE native-render)
target_compile_options(native-smoke-pixels-test PRIVATE -UNDEBUG)

add_executable(debug-tools-test tests/debug_tools.c tests/demo_ui_stubs.c src/debug_tools.c)
target_include_directories(debug-tools-test PRIVATE src)
target_link_libraries(debug-tools-test PRIVATE hle)
target_compile_options(debug-tools-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
add_test(NAME native-debug-tools COMMAND debug-tools-test)
set_tests_properties(native-debug-tools PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-debug-tools-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/debug_tools_integration.py")

add_test(NAME native-campaign-selection-original COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/campaign_selection_original.py")

add_executable(demo-tools-test tests/demo_tools.c src/demo_tools.c)
target_include_directories(demo-tools-test PRIVATE src)
target_link_libraries(demo-tools-test PRIVATE hle)
target_compile_options(demo-tools-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
add_test(NAME native-demo-tools COMMAND demo-tools-test)
set_tests_properties(native-demo-tools PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-demo-tools-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/demo_tools_integration.py")

add_test(NAME native-timestop-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_timestop_integration.py")

add_executable(demo-bar-test tests/demo_bar.c src/demo_bar.c)
target_include_directories(demo-bar-test PRIVATE src)
target_link_libraries(demo-bar-test PRIVATE m)
target_compile_options(demo-bar-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
add_test(NAME native-demo-bar COMMAND demo-bar-test)

# Marked cockpit completions and ordinary/pause rendering consistency.
add_executable(cockpit-extension-test tests/cockpit_extension.c src/cockpit_extension.c)
target_include_directories(cockpit-extension-test PRIVATE src "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
target_compile_options(cockpit-extension-test PRIVATE -UNDEBUG)
target_link_libraries(cockpit-extension-test PRIVATE m)
add_test(NAME cockpit-extension-geometry COMMAND cockpit-extension-test)
add_test(NAME cockpit-extension-data COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_cockpit_data.py" --check)

add_executable(ship-collisions-test tests/ship_collisions.c src/ship_collisions.c)
target_include_directories(ship-collisions-test PRIVATE src "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
target_compile_definitions(ship-collisions-test PRIVATE RECOMP_X87_EXTENDED=1)
target_compile_options(ship-collisions-test PRIVATE -UNDEBUG)
add_test(NAME civilian-ship-collisions COMMAND ship-collisions-test "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn")
add_test(NAME civilian-ship-original-branches COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ship_collisions_original.py")

add_executable(billboard-texture-test tests/billboard_texture.c src/render/engine_texture.c)
target_link_libraries(billboard-texture-test PRIVATE m)
target_include_directories(billboard-texture-test PRIVATE src/render)
target_compile_options(billboard-texture-test PRIVATE -UNDEBUG)
add_test(NAME billboard-texture COMMAND billboard-texture-test)


add_executable(menu-fonts-test tests/menu_fonts.c)
target_include_directories(menu-fonts-test PRIVATE src/render)
target_compile_options(menu-fonts-test PRIVATE -UNDEBUG)
add_test(NAME menu-fonts-pack COMMAND menu-fonts-test ../assets/fonts/GPoliceMenuFonts.bin)

add_executable(hud-art-test tests/hud_art.c)
target_include_directories(hud-art-test PRIVATE src/render)
target_compile_options(hud-art-test PRIVATE -UNDEBUG)
target_link_libraries(hud-art-test PRIVATE m)
add_test(NAME hud-phosphor-art COMMAND hud-art-test ../assets/hud/GPoliceHUD.bin)
add_executable(hud-pixels-test tests/hud_pixels.c)
target_link_libraries(hud-pixels-test PRIVATE native-render)
target_include_directories(hud-pixels-test PRIVATE src/render)
target_compile_options(hud-pixels-test PRIVATE -UNDEBUG)

# Private GPU fixture; run through check_bloom_gpu.py on an owned display.
add_executable(flight-shutter-pixels-test tests/flight_shutter_pixels.c)
target_link_libraries(flight-shutter-pixels-test PRIVATE native-render)
target_compile_options(flight-shutter-pixels-test PRIVATE -UNDEBUG)
add_executable(bloom-pixels-test tests/bloom_pixels.c)
target_link_libraries(bloom-pixels-test PRIVATE native-render)
target_include_directories(bloom-pixels-test PRIVATE src/render)
target_compile_options(bloom-pixels-test PRIVATE -UNDEBUG)

add_executable(bloom-catalog-test tests/bloom_catalog.c)
target_link_libraries(bloom-catalog-test PRIVATE m)
target_include_directories(bloom-catalog-test PRIVATE src/render)
target_compile_options(bloom-catalog-test PRIVATE -UNDEBUG)
add_test(NAME selective-bloom-catalog COMMAND bloom-catalog-test)
add_test(NAME native-bloom-gamma-catalog-integrity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/bloom_gamma_integrity.py")

add_executable(native-haze-test tests/native_haze.c src/render/native_haze.c)
target_include_directories(native-haze-test PRIVATE src/render)
target_link_libraries(native-haze-test PRIVATE m)
target_compile_options(native-haze-test PRIVATE -UNDEBUG)
add_test(NAME native-haze-model-scene COMMAND native-haze-test)
add_executable(haze-pixels-test tests/haze_pixels.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(haze-pixels-test PRIVATE src/render)
target_link_libraries(haze-pixels-test PRIVATE hle)
target_compile_options(haze-pixels-test PRIVATE -UNDEBUG)
add_test(NAME native-haze-pixels COMMAND haze-pixels-test)

add_test(NAME native-haze-source-integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/native_haze_integration.py)
add_test(NAME native-graphics-capabilities-original COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python" "${CMAKE_CURRENT_SOURCE_DIR}/tests/graphics_capabilities_original.py")

add_executable(haze-benchmark tests/haze_benchmark.c src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
target_include_directories(haze-benchmark PRIVATE src/render)
target_link_libraries(haze-benchmark PRIVATE hle)
target_compile_options(haze-benchmark PRIVATE -UNDEBUG)

add_executable(graphics-settings-test tests/graphics_settings.c src/graphics_settings.c src/config.c src/config_store.c)
target_include_directories(graphics-settings-test PRIVATE src)
target_compile_options(graphics-settings-test PRIVATE -UNDEBUG)
add_test(NAME native-graphics-settings COMMAND graphics-settings-test)
add_executable(graphics-renderer-update-test tests/graphics_renderer_update.c)
target_link_libraries(graphics-renderer-update-test PRIVATE native-render)
target_compile_options(graphics-renderer-update-test PRIVATE -UNDEBUG)
add_test(NAME native-graphics-menu-integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/graphics_menu_integration.py)

add_executable(graphics-menu-input-test tests/graphics_menu_input.c src/graphics_settings.c src/config.c src/config_store.c)
target_include_directories(graphics-menu-input-test PRIVATE src third_party/pcrecomp/runtime/win32hle third_party/pcrecomp/runtime/recomp32 /usr/include/SDL2)
target_compile_options(graphics-menu-input-test PRIVATE -UNDEBUG -ffunction-sections -fdata-sections)
target_link_options(graphics-menu-input-test PRIVATE -Wl,--gc-sections)
target_link_libraries(graphics-menu-input-test PRIVATE -l:libSDL2-2.0.so.0 m)
add_test(NAME native-graphics-menu-input COMMAND graphics-menu-input-test)

add_executable(control-menu-input-test tests/control_menu_input.c src/bindings.c src/config.c src/config_store.c src/keyboard_config.c)
target_link_libraries(control-menu-input-test PRIVATE hle)
target_compile_options(control-menu-input-test PRIVATE -UNDEBUG -ffunction-sections -fdata-sections)
target_link_options(control-menu-input-test PRIVATE -Wl,--gc-sections)
add_test(NAME native-control-menu-input COMMAND control-menu-input-test)

add_executable(legacy-render-test tests/legacy_render.c)
target_link_libraries(legacy-render-test PRIVATE native-render)
target_compile_options(legacy-render-test PRIVATE -UNDEBUG)
add_test(NAME legacy-render-pixels COMMAND legacy-render-test)
set_tests_properties(legacy-render-pixels PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;MESA_GL_VERSION_OVERRIDE=1.4")
# Render thread (docs/RENDER-THREAD.md): the same fixtures with OpenGL called
# directly, recorded and run in place, and on the render thread, each on
# Mesa's software renderer so that they run without a display.
foreach(mode off inplace on)
    add_test(NAME legacy-render-pixels-thread-${mode} COMMAND legacy-render-test)
    set_tests_properties(legacy-render-pixels-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;MESA_GL_VERSION_OVERRIDE=1.4;GP_RENDER_THREAD=${mode}")
    add_test(NAME native-batch-pixels-thread-${mode} COMMAND native-batch-pixels-test)
    set_tests_properties(native-batch-pixels-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=${mode}")
endforeach()
# GPU frame limit (docs/RENDER-THREAD.md#gpu-frame-limit): every fixture runs
# with the default limit of two frames; these also run the tightest limit with
# its statistics, on the render thread, through core sync objects and through
# GL_ARB_sync on the OpenGL 1.4 legacy context.
add_test(NAME native-batch-pixels-gpu-frames COMMAND native-batch-pixels-test)
set_tests_properties(native-batch-pixels-gpu-frames PROPERTIES ENVIRONMENT
    "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=on;GP_GPU_FRAMES=1;GP_GPU_FRAMES_STATS=1")
add_test(NAME legacy-render-pixels-gpu-frames COMMAND legacy-render-test)
set_tests_properties(legacy-render-pixels-gpu-frames PROPERTIES ENVIRONMENT
    "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;MESA_GL_VERSION_OVERRIDE=1.4;GP_RENDER_THREAD=on;GP_GPU_FRAMES=1;GP_GPU_FRAMES_STATS=1")
add_test(NAME render-queue-generated COMMAND python3 -B ${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_render_queue.py --check)
# Private renderer A/B fixtures: explicit output directories; no player state.
add_executable(legacy-submission-test tests/legacy_submission.c)
target_link_libraries(legacy-submission-test PRIVATE native-render)
target_compile_options(legacy-submission-test PRIVATE -UNDEBUG)
add_executable(legacy-submission-benchmark tests/legacy_submission_benchmark.c)
target_link_libraries(legacy-submission-benchmark PRIVATE native-render)
target_compile_options(legacy-submission-benchmark PRIVATE -UNDEBUG)
add_executable(flat-memory-test tests/flat_memory.c)
target_link_libraries(flat-memory-test PRIVATE hle)
target_compile_options(flat-memory-test PRIVATE -UNDEBUG)
add_test(NAME flat-memory-bounds COMMAND flat-memory-test)
add_executable(guest-mem-pinned-reads-test tests/guest_mem_pinned_reads.c)
target_include_directories(guest-mem-pinned-reads-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_link_libraries(guest-mem-pinned-reads-test PRIVATE pthread)
add_test(NAME guest-mem-pinned-reads COMMAND guest-mem-pinned-reads-test)
add_executable(legacy-config-test tests/legacy_config.c src/config.c)
target_include_directories(legacy-config-test PRIVATE src)
target_compile_options(legacy-config-test PRIVATE -UNDEBUG)
add_test(NAME legacy-configuration COMMAND legacy-config-test "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceLegacy.ini")

# The public checkout uses original disc graphics. Enable these checks when
# their optional presentation pack or source masters are present at configure time.
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/menus/GPoliceMenus.bin")
  set_tests_properties(native-frontend-master-art native-frontend-image-resources PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/menus/replacements/loading-artwork-1536x1024.png")
  set_tests_properties(preserved-frontend-assets PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/monitor/g-police-hq-blind-artifacts-repaired-2773x1191.png")
  set_tests_properties(crt-monitor-assets PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/fonts/GPoliceMenuFonts.bin")
  set_tests_properties(menu-fonts-pack PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/hud/GPoliceHUD.bin")
  set_tests_properties(hud-phosphor-art PROPERTIES DISABLED TRUE)
endif()
endif() # GPOLICE_BUILD_GAME
endif() # non-Windows/native-game configuration

# Optional presentation payloads are not distributed with a source checkout.
# Preserve these checks, explicitly disabled unless their exact inputs exist.
if(GPOLICE_BUILD_WINDOWS_PRODUCTION)
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/monitor/GPoliceMonitor.motion")
    set_tests_properties(windows-beta2-hq-motion PROPERTIES DISABLED TRUE)
    message(STATUS "HQ motion test disabled: optional presentation payload absent")
  endif()
  if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/ui/GraphicsInterface.bin")
    set_tests_properties(windows-settings-font-contract PROPERTIES DISABLED TRUE)
    message(STATUS "Legacy atlas test disabled: optional presentation payload absent")
  endif()
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/ui/beta2-settings-manifest.json" official_faces)
  set(official_faces_match TRUE)
  foreach(face SettingsFont.bin SettingsTitles.bin)
    string(JSON expected GET "${official_faces}" files "${face}")
    file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/../gp2/native/common/${face}" actual)
    if(NOT actual STREQUAL expected)
      set(official_faces_match FALSE)
    endif()
  endforeach()
  if(NOT official_faces_match)
    set_tests_properties(windows-beta2-settings-fonts PROPERTIES DISABLED TRUE)
    message(STATUS "Official face identity test disabled: contributor-generated faces in use")
  endif()
endif()
