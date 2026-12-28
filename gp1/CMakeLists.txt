cmake_minimum_required(VERSION 3.20)
project(gpolice_native DESCRIPTION "G-Police: Recommissioned native port" LANGUAGES C CXX)
# G-Police builds from gp1/ and the top-level shared/ folder alone; it needs
# nothing from Weapons of Justice's gp2/ (test standalone-gp1-tree).
include("${CMAKE_CURRENT_SOURCE_DIR}/../shared/shared.cmake")
# Also support CMake-only rebuilds of existing contributor workspaces.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  scripts/prepare_hd_packs.py assets/hud/GPoliceHUD.bin.gz assets/fonts/GPoliceMenuFonts.bin.gz)
execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/scripts/prepare_hd_packs.py"
  COMMAND_ERROR_IS_FATAL ANY)
embed_settings_face("${CMAKE_CURRENT_SOURCE_DIR}/src/SettingsTitles.bin"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/settings_title_data.h.in" settings_title_data.h)
set_property(SOURCE src/graphics_menu.c tests/graphics_menu_input.c APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/settings")
set(CMAKE_C_STANDARD 11)
# The surface marks (src/render/surface_marks.cpp) are C++. Their rules are
# shared with Weapons of Justice: src/render/surface_marks.hpp includes
# shared/mark_patterns.hpp. No exceptions are thrown across the C interface.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Retain a clear failure for old diagnostic commands rather than silently
# pretending the probe compiled against its retired projection helper.
option(GPOLICE_LIGHT_PROBE "Legacy pre-upstream1002 light probe (unsupported in this integration)" OFF)
if(GPOLICE_LIGHT_PROBE)
  message(FATAL_ERROR "The legacy light probe targets the previous projection API; use its retained baseline worktree. It is not part of this integration.")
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
  message(FATAL_ERROR "Windows uses GPOLICE_BUILD_GAME=OFF and GPOLICE_BUILD_WINDOWS_PRODUCTION=ON; do not combine the Linux and Windows build graphs")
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
    add_executable(windows-unicode-profile-test tests/windows-memory/unicode_profile_test.c
      src/config.c src/config_store.c src/windows_startup.c)
    target_include_directories(windows-unicode-profile-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_compile_options(windows-unicode-profile-test PRIVATE -Wall -Wextra -Werror)
    target_link_options(windows-unicode-profile-test PRIVATE -municode)
    target_link_libraries(windows-unicode-profile-test PRIVATE psapi advapi32 ntdll)
    add_test(NAME windows-unicode-profile-persistence COMMAND windows-unicode-profile-test)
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
    list(REMOVE_ITEM WINDOWS_HLE_PROBE_SOURCES "${PCRECOMP}/runtime/win32hle/dsound.c")
    list(APPEND WINDOWS_HLE_PROBE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/dsound_clock.c")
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
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_test(NAME windows-snapshot-prepare-contract
      COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/Scripts/python.exe" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/windows_snapshot_prepare.py"
        --exe "${CMAKE_CURRENT_SOURCE_DIR}/local/oem-disc/GPOLICE.EXE"
        --work "${CMAKE_CURRENT_BINARY_DIR}/snapshot-prepare-private")
    set_tests_properties(windows-snapshot-prepare-contract PROPERTIES TIMEOUT 30)
    add_custom_target(windows-check-projection-range
      COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/integrate_projection_range.py" --build
      VERBATIM COMMENT "Checking upstream object-projection guards")
    add_library(windows-production-generated-objects OBJECT ${WINDOWS_GENERATED_PROBE_SOURCES})
    add_dependencies(windows-production-generated-objects windows-check-projection-range)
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
      --common "${CMAKE_CURRENT_SOURCE_DIR}/../shared"
      --titles "${CMAKE_CURRENT_SOURCE_DIR}/src/SettingsTitles.bin"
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
        src/config.c src/presentation_packs.c src/camera_tools.c src/crash.c src/snapshot.c
        src/compat.c src/music.c src/dinput.c src/bindings.c
        src/movie_kernel.c src/controls.c src/controller_weapons.c
        src/controls_strafe.c src/cockpit_extension.c src/loadout_spin.c
        src/debug_tools.c src/debug_tools_draw.c src/demo_tools.c
        src/demo_bar.c src/resource_overrides.c
        src/resource_overrides_runtime.c src/subtitle_pc.c src/demo_film.c)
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
        src/render/weapon_fx.c src/render/surface_marks.cpp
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
        src/render/engine_rect.c src/render/surface_lamps.c)
      list(TRANSFORM WINDOWS_GAME_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
      list(TRANSFORM WINDOWS_RENDERER_SOURCES PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
      list(APPEND WINDOWS_RENDERER_SOURCES "${GP_SHARED_DIR}/subtitle_s1.cpp")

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
      target_include_directories(windows-production-renderer PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/settings")
      set(WINDOWS_PRESENTATION_WRAPS
        "LINKER:--wrap=sub_004BEE54" "LINKER:--wrap=sub_004C0ED8"
        "LINKER:--wrap=sub_00491EF0" "LINKER:--wrap=sub_0048C264"
        "LINKER:--wrap=sub_004C2EA4" "LINKER:--wrap=hle_com_vtable"
        "LINKER:--wrap=sub_004D8780" "LINKER:--wrap=sub_004EA298")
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
          src/demo_tools.c src/demo_film.c src/windows_demo_storage.c)
        target_include_directories(windows-demo-journal-test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
        target_compile_definitions(windows-demo-journal-test PRIVATE
          SDL_MAIN_HANDLED RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1
          GP_DEMO_TOOLS_TEST_CLOCK=1)
        target_compile_options(windows-demo-journal-test PRIVATE -Wall -Wextra -Werror)
        target_link_libraries(windows-demo-journal-test PRIVATE windows-production-hle
          ws2_32 winmm gdi32 user32 advapi32 ntdll ole32 bcrypt psapi Threads::Threads)
        add_test(NAME windows-demo-journal-lifecycle COMMAND windows-demo-journal-test)
      endif()

      # Source-build data for the upstream executable-relative lookup.
      configure_file("${CMAKE_CURRENT_SOURCE_DIR}/.local/subtitles/gp1.en.gps"
        "${CMAKE_CURRENT_BINARY_DIR}/../.local/subtitles/gp1.en.gps" COPYONLY)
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
      target_link_options(gpolice-native-windows PRIVATE ${WINDOWS_PRESENTATION_WRAPS} -municode)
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
      add_test(NAME windows-render-queue-generated COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_render_queue.py" --check)
      add_test(NAME windows-bench-pace-runner COMMAND "${Python3_EXECUTABLE}" -B
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/bench_pace_runner.py")
      set_tests_properties(windows-bench-pace-runner PROPERTIES TIMEOUT 10)
      foreach(texture_test stage capacity)
        add_executable(windows-native-texture-${texture_test}
          tests/native_texture_${texture_test}.c src/render/engine_texture.c)
        target_include_directories(windows-native-texture-${texture_test} PRIVATE src/render)
        target_compile_options(windows-native-texture-${texture_test} PRIVATE -UNDEBUG)
        add_test(NAME windows-native-texture-${texture_test} COMMAND windows-native-texture-${texture_test})
      endforeach()
      add_executable(windows-texture-name-pool tests/texture_name_pool.c)
      target_include_directories(windows-texture-name-pool PRIVATE src/render)
      target_compile_options(windows-texture-name-pool PRIVATE -UNDEBUG)
      add_test(NAME windows-texture-name-pool COMMAND windows-texture-name-pool)
      add_executable(windows-weapon-fx tests/weapon_fx.c tests/surface_marks_stub.c src/render/weapon_fx.c)
      target_include_directories(windows-weapon-fx PRIVATE src src/render)
      target_compile_options(windows-weapon-fx PRIVATE -UNDEBUG)
      target_link_libraries(windows-weapon-fx PRIVATE windows-production-hle SDL2::SDL2 SDL2_ttf::SDL2_ttf ZLIB::ZLIB winpthread)
      add_test(NAME windows-weapon-fx COMMAND windows-weapon-fx)
      add_executable(windows-surface-marks tests/surface_marks.cpp src/render/surface_marks.cpp)
      target_include_directories(windows-surface-marks PRIVATE src/render)
      target_compile_options(windows-surface-marks PRIVATE -UNDEBUG)
      add_test(NAME windows-surface-marks COMMAND windows-surface-marks --golden "${CMAKE_CURRENT_SOURCE_DIR}/../shared/marks-golden.txt")
      add_executable(windows-hd-presentation tests/hd_presentation.c src/presentation_packs.c src/graphics_settings.c src/config.c src/config_store.c src/windows_startup.c)
      target_include_directories(windows-hd-presentation PRIVATE src)
      target_compile_options(windows-hd-presentation PRIVATE -UNDEBUG)
      target_link_libraries(windows-hd-presentation PRIVATE user32 advapi32 ntdll psapi)
      file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/private-tests")
      set_tests_properties(windows-texture-name-pool PROPERTIES TIMEOUT 10)
      add_test(NAME windows-hd-presentation COMMAND windows-hd-presentation "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini" "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceLegacy.ini")
      set_tests_properties(windows-hd-presentation PROPERTIES ENVIRONMENT "TMPDIR=${CMAKE_CURRENT_BINARY_DIR}/private-tests")
      add_executable(windows-bench-pace tests/bench_pace.c)
      add_test(NAME windows-bench-pace COMMAND windows-bench-pace)
      add_executable(windows-light-projection-range tests/projection_range.c)
      target_compile_options(windows-light-projection-range PRIVATE -UNDEBUG)
      target_include_directories(windows-light-projection-range PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
      add_test(NAME windows-light-projection-range COMMAND windows-light-projection-range)
      add_test(NAME windows-light-projection-integration COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/projection_range_integration.py")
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

      add_executable(windows-flight-shutter-pixels tests/flight_shutter_pixels.c)
      target_include_directories(windows-flight-shutter-pixels PRIVATE src/render)
      target_compile_definitions(windows-flight-shutter-pixels PRIVATE SDL_MAIN_HANDLED)
      target_compile_options(windows-flight-shutter-pixels PRIVATE -UNDEBUG)
      target_link_libraries(windows-flight-shutter-pixels PRIVATE
        windows-production-renderer SDL2::SDL2 SDL2_ttf::SDL2_ttf psapi)
      foreach(queue_mode 0 1 inplace)
        add_test(NAME windows-flight-shutter-${queue_mode} COMMAND windows-flight-shutter-pixels 0 0)
        set_tests_properties(windows-flight-shutter-${queue_mode} PROPERTIES
          ENVIRONMENT "GP_RENDER_THREAD=${queue_mode};SDL_AUDIODRIVER=dummy" TIMEOUT 60)
      endforeach()
      add_test(NAME windows-flight-shutter-msaa COMMAND windows-flight-shutter-pixels 4 0)
      add_test(NAME windows-flight-shutter-smaa COMMAND windows-flight-shutter-pixels 0 1)
      set_tests_properties(windows-flight-shutter-msaa windows-flight-shutter-smaa PROPERTIES
        ENVIRONMENT "GP_RENDER_THREAD=1;SDL_AUDIODRIVER=dummy" TIMEOUT 60)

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
      # Surface marks are C++17: ship the pinned C++ runtime as well as pthreads.
      add_custom_target(windows-cxx-runtime)
      foreach(runtime "libc++.dll;952b41b1370ddb5e7299cc9fcefce2ad8c2021409948b057ec4d903c03760b6c"
                      "libunwind.dll;8d9f60801f50c0a6cb7beb7fd2e121f98bf39ebe40e6c7e07a8a39fccb817c03")
        list(GET runtime 0 runtime_name)
        list(GET runtime 1 runtime_hash)
        set(runtime_source "${GPOLICE_TOOLCHAIN_ROOT}/x86_64-w64-mingw32/bin/${runtime_name}")
        add_custom_command(TARGET windows-cxx-runtime POST_BUILD
          COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${runtime_source}"
            "-DDESTINATION=${CMAKE_CURRENT_BINARY_DIR}/${runtime_name}"
            "-DEXPECTED_SHA256=${runtime_hash}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/StageWindowsRuntime.cmake"
          VERBATIM COMMENT "Staging verified x64 ${runtime_name}")
      endforeach()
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
      target_compile_definitions(windows-observer-main PRIVATE wmain=gp_observer_game_main)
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
      target_link_options(gpolice-windows-observe PRIVATE ${WINDOWS_PRESENTATION_WRAPS} -municode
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
        target_link_options(windows-oem-import-preflight PRIVATE ${WINDOWS_PRESENTATION_WRAPS} -Wl,--wrap=hle_call_guest)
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
      string(APPEND WINDOWS_PRODUCTION_MANIFEST_CONTENT "Renderer C/C++:\n")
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
# Read-only play cursor access, keeping the pinned mixer unchanged.
list(REMOVE_ITEM HLE "${PCRECOMP}/runtime/win32hle/dsound.c")
list(APPEND HLE src/dsound_clock.c)
file(GLOB LIFT CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_*.c")
# Native callbacks and dispatch own the global register ABI. Only the
# numbered lifted translation units have entry locals and exit write-backs.
file(GLOB LIFTED_BODIES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_0*.c")
set_property(SOURCE ${LIFTED_BODIES} APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_LOCAL_REGS)
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  set_property(SOURCE ${LIFTED_BODIES} APPEND PROPERTY COMPILE_DEFINITIONS RECOMP_FLAT_MEMORY)
endif()
find_package(ZLIB REQUIRED)
add_library(hle STATIC ${HLE} src/demo_film.c)
target_compile_definitions(hle PUBLIC RECOMP_X87_EXTENDED=1 RECOMP_STRICT_DISPATCH=1)
target_include_directories(hle PUBLIC "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32"
  "/usr/include/SDL2")
target_compile_options(hle PRIVATE -Wno-incompatible-pointer-types)
target_link_libraries(hle PUBLIC ZLIB::ZLIB -l:libSDL2-2.0.so.0 -l:libSDL2_ttf-2.0.so.0 pthread m)
add_executable(gpolice-native src/app_icon.c src/model_oracle.c src/native_transform.c src/native_faces.c src/gameplay_menu.c src/control_menu.c src/graphics_settings.c src/graphics_menu.c src/render/native_haze.c src/render/resident_world.c
    src/render/resident_world_draw.c src/render/surface_lamps.c src/ship_collisions.c src/attract_log.c src/main.c src/projection.c src/mouse_menu.c src/config_store.c src/world_options.c src/keyboard_config.c src/diagnostics.c src/config.c src/presentation_packs.c src/camera_tools.c src/crash.c src/snapshot.c src/compat.c src/music.c src/dinput.c src/bindings.c src/movie_kernel.c src/controls.c src/controller_weapons.c src/controls_strafe.c src/bench_input.c ${LIFT})
# Observe light selection and clip interpolation at the lifted call
# boundaries. Leave the generated OEM sources and register ABI untouched.
target_link_options(gpolice-native PRIVATE
  "LINKER:--wrap=sub_004BEE54" "LINKER:--wrap=sub_004C0ED8" "LINKER:--wrap=sub_00491EF0"
  "LINKER:--wrap=sub_0048C264" "LINKER:--wrap=sub_004C2EA4")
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
  src/render/shadows/native_shadow_collision.c src/render/shadows/native_shadow_live.c src/render/shadows/native_shadow_casters.c src/render/weapon_fx.c
  src/render/surface_marks.cpp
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
target_sources(gpolice-native PRIVATE "${GP_SHARED_DIR}/subtitle_s1.cpp")
set_property(SOURCE "${GP_SHARED_DIR}/subtitle_s1.cpp" APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/settings")
target_sources(gpolice-native PRIVATE src/subtitle_pc.c)
target_link_options(gpolice-native PRIVATE "LINKER:--wrap=hle_com_vtable"
  "LINKER:--wrap=sub_004D8780" "LINKER:--wrap=sub_004EA298")
target_link_libraries(gpolice-native PRIVATE -l:libGL.so.1)
target_compile_definitions(gpolice-native PRIVATE _GNU_SOURCE)
target_compile_options(gpolice-native PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/generated/recomp_funcs.h -Wno-overflow -Wno-unused-label)
add_executable(hle-host-test "${PCRECOMP}/runtime/win32hle/host_selftest.c")
target_link_libraries(hle-host-test PRIVATE hle)
enable_testing()
# Source groups that several test programs compile (sources stay in this order).
set(GP_RENDERER_SOURCES src/render/native_render.c src/render/frontend_cache.c src/render/native_smaa.c)
set(GP_SHADOW_CORE_SOURCES src/render/shadows/project.c src/render/shadows/mask.c src/render/shadows/receiver-mesh.c
  src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c)
set(GP_PCRECOMP_INCLUDES "${PCRECOMP}/runtime/win32hle" "${PCRECOMP}/runtime/recomp32")
# A test program compiled with assertions on (-UNDEBUG), with its CTest case:
#   gp_test_program(TARGET [TEST NAME [ARGS ...]] [SDL_DUMMY] [MANUAL] SOURCES ...
#                   [INCLUDE ...] [DEFINITIONS ...] [LINK ...])
# Every keyword adds PRIVATE usage; without TEST no case is registered (a
# fixture run by hand or by a script). SDL_DUMMY runs the case with SDL's dummy
# video and audio drivers. MANUAL leaves a fixture that no test or script runs
# out of the default build: build it with --target (docs/TESTING.md lists them).
# Programs that need anything else are written out.
function(gp_test_program target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "SDL_DUMMY;MANUAL" "TEST" "ARGS;SOURCES;INCLUDE;DEFINITIONS;LINK")
  if(arg_MANUAL)
    add_executable(${target} EXCLUDE_FROM_ALL ${arg_SOURCES})
  else()
    add_executable(${target} ${arg_SOURCES})
  endif()
  if(arg_INCLUDE)
    target_include_directories(${target} PRIVATE ${arg_INCLUDE})
  endif()
  if(arg_DEFINITIONS)
    target_compile_definitions(${target} PRIVATE ${arg_DEFINITIONS})
  endif()
  target_compile_options(${target} PRIVATE -UNDEBUG)
  if(arg_LINK)
    target_link_libraries(${target} PRIVATE ${arg_LINK})
  endif()
  if(arg_TEST)
    add_test(NAME ${arg_TEST} COMMAND ${target} ${arg_ARGS})
    if(arg_SDL_DUMMY)
      set_tests_properties(${arg_TEST} PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    endif()
  endif()
endfunction()
add_executable(bench-pace tests/bench_pace.c)
target_compile_options(bench-pace PRIVATE -Wall -Wextra -Werror)
add_test(NAME bench-pace COMMAND bench-pace)
set_tests_properties(bench-pace PROPERTIES TIMEOUT 5)
# Manual real-clock probe. Wall time depends on the host scheduler.
add_executable(bench-pace-sdl EXCLUDE_FROM_ALL tests/bench_pace_sdl.c)
target_link_libraries(bench-pace-sdl PRIVATE hle)
gp_test_program(crt-presentation-test TEST crt-presentation-timing-geometry SOURCES tests/crt_presentation.c INCLUDE src/render LINK m)
gp_test_program(crt-pixels-test SOURCES tests/crt_pixels.c LINK native-render)
add_test(NAME crt-shader-embed COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_crt_shaders.py" --check)
add_test(NAME crt-monitor-assets COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_monitor_pack.py" --check)
add_test(NAME optional-resource-overrides COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python" "${CMAKE_CURRENT_SOURCE_DIR}/tests/resource_overrides.py")
add_test(NAME hle-host COMMAND hle-host-test)
set_tests_properties(hle-host PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
gp_test_program(registry-test TEST registry-enumeration SOURCES tests/registry.c LINK hle)
gp_test_program(input-test TEST input-events SDL_DUMMY SOURCES tests/input.c src/dinput.c src/bindings.c src/config.c LINK hle)
gp_test_program(dialog-test TEST dialog-paint-input SDL_DUMMY SOURCES tests/dialog.c LINK hle)
add_executable(path-test "${PCRECOMP}/runtime/win32hle/hle_path_selftest.c")
target_link_libraries(path-test PRIVATE hle)
add_test(NAME private-path-overlay COMMAND path-test)
gp_test_program(save-overlay-test TEST original-file-preservation SOURCES tests/save_overlay.c LINK hle)
gp_test_program(strict-dispatch-test TEST strict-missing-target SOURCES tests/strict_dispatch.c INCLUDE "${PCRECOMP}/runtime/recomp32"
  DEFINITIONS RECOMP_STRICT_DISPATCH=1)
gp_test_program(x87-environment-test TEST x87-host-environment SOURCES tests/x87_host_environment.c INCLUDE "${PCRECOMP}/runtime/recomp32"
  DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)
gp_test_program(music-test TEST local-cd-audio SOURCES tests/music.c LINK hle)
set_tests_properties(local-cd-audio PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy" TIMEOUT 10)
gp_test_program(host-events-test TEST threaded-host-events SOURCES tests/host_events.c LINK hle)
add_executable(movie-kernel-test tests/movie_kernel.c src/movie_kernel.c)
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  target_compile_definitions(movie-kernel-test PRIVATE RECOMP_FLAT_MEMORY)
endif()
target_include_directories(movie-kernel-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_compile_options(movie-kernel-test PRIVATE -UNDEBUG)
add_test(NAME native-movie-transform COMMAND movie-kernel-test)
gp_test_program(dsound-notify-test TEST sound-playback-notifications SDL_DUMMY SOURCES tests/dsound_notify.c LINK hle)

gp_test_program(controls-test TEST imported-mod-controls SDL_DUMMY SOURCES tests/controls.c tests/demo_controls_stubs.c src/camera_tools.c
  src/config.c src/controls.c src/controller_weapons.c src/controls_strafe.c LINK hle)
gp_test_program(strafe-adapter-test TEST native-strafe-adapter SOURCES tests/controls_strafe.c src/controls_strafe.c INCLUDE src
  ${GP_PCRECOMP_INCLUDES} DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)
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
add_test(NAME bench-pace-runner COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/bench_pace_runner.py")
set_tests_properties(bench-pace-runner PROPERTIES TIMEOUT 10)
add_test(NAME crash-reporting COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/crash_reporting.py" --harness $<TARGET_FILE:crash-report-harness> --temporary-output)
# G-Police must build without Weapons of Justice (ROADMAP.md#shared-code-20261216):
# configure a copy of gp1/ and shared/ with no gp2/, and fail if the build
# names gp2/ (docs/TESTING.md#standalone-tree).
add_test(NAME standalone-gp1-tree COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/standalone_tree.py"
  --cmake "${CMAKE_COMMAND}" --generator "${CMAKE_GENERATOR}" --pcrecomp "${PCRECOMP}"
  --c-compiler "${CMAKE_C_COMPILER}" --cxx-compiler "${CMAKE_CXX_COMPILER}" --toolchain-file "${CMAKE_TOOLCHAIN_FILE}")
set_tests_properties(standalone-gp1-tree PROPERTIES TIMEOUT 300 SKIP_RETURN_CODE 77)
# Both games embed SMAA.hlsl from shared/ (docs/NATIVE-SMAA.md).
add_test(NAME smaa-shader-embed COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/../shared/embed-smaa.py" --check)
# The Linux installer's source, destination and save-protection rules
# (packaging/linux_install.py, install-linux.sh.in); temporary folders only.
add_test(NAME packaging-installer COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/packaging/test_installer.py")
set_tests_properties(packaging-installer PROPERTIES TIMEOUT 60)

gp_test_program(config-test TEST native-configuration ARGS "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini" SOURCES tests/config.c
  src/config.c INCLUDE src)
add_test(NAME campaign-resource-boundaries COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/audit_campaign.py")

gp_test_program(camera-tools-state-test TEST native-camera-state SOURCES tests/camera_tools_state.c INCLUDE src LINK m)
gp_test_program(camera-tools-adapter-test TEST native-camera-adapter SDL_DUMMY SOURCES tests/camera_tools.c src/camera_tools.c INCLUDE src LINK hle)
add_test(NAME native-camera-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_camera_tools_integration.py")

gp_test_program(keyboard-config-test TEST native-keyboard-settings SDL_DUMMY SOURCES tests/keyboard_config.c src/keyboard_config.c
  src/config.c INCLUDE src LINK hle)
add_test(NAME native-keyboard-source-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/keyboard_config_integration.py")

gp_test_program(world-options-test TEST native-world-options SOURCES tests/world_options.c src/world_options.c INCLUDE src
  ${GP_PCRECOMP_INCLUDES} DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)
add_test(NAME native-settings-migration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/import_mod_settings.py")
gp_test_program(checked-memory-test TEST checked-native-resource-reads SOURCES tests/checked_memory.c LINK hle)

gp_test_program(config-store-test TEST native-settings-persistence SOURCES tests/config_store.c src/config.c src/config_store.c INCLUDE src)
gp_test_program(mouse-menu-test TEST native-mouse-menu SDL_DUMMY SOURCES tests/mouse_menu.c src/mouse_menu.c src/config.c src/config_store.c
  INCLUDE src LINK hle)
add_test(NAME native-mouse-menu-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_menu_integration.py")
# The Python interpreter may be 64-bit even for the i686 build.
math(EXPR MOUSE_TEST_BITS "8 * ${CMAKE_SIZEOF_VOID_P}")
add_test(NAME native-mouse-original-hit-testing COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_menu_hit_original.py" --bits ${MOUSE_TEST_BITS})
add_test(NAME native-mouse-original-activity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mouse_activity_original.py")

gp_test_program(projection-test TEST native-projection SOURCES tests/projection.c src/projection.c INCLUDE src ${GP_PCRECOMP_INCLUDES}
  DEFINITIONS RECOMP_X87_EXTENDED=1 LINK m)

# Reject stale or incomplete generated units even on a player-only build.
add_custom_target(check-projection-range
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/scripts/integrate_projection_range.py" --build
  VERBATIM)
add_dependencies(gpolice-native check-projection-range)
add_executable(projection-range-test tests/projection_range.c)
target_include_directories(projection-range-test PRIVATE src)
target_compile_options(projection-range-test PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME native-projection-range COMMAND projection-range-test)
add_test(NAME native-projection-range-integration
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/tests/projection_range_integration.py")
set_tests_properties(native-projection-range native-projection-range-integration PROPERTIES TIMEOUT 30)

foreach(kind geometry texture oem)
  add_executable(native-render-${kind}-test tests/native_render_${kind}.c)
  target_link_libraries(native-render-${kind}-test PRIVATE native-render)
  target_compile_options(native-render-${kind}-test PRIVATE -UNDEBUG)
  add_test(NAME native-render-${kind} COMMAND native-render-${kind}-test)
endforeach()
gp_test_program(native-render-line-variants-test TEST native-render-line-variants SOURCES tests/native_render_line_variants.c
  src/render/engine_line_variants.c INCLUDE src/render LINK m)
# These pixel fixtures need an owned display; tests/native_render_driver.py
# creates and cleans one explicitly, so ordinary CTest never uses the desktop.
gp_test_program(native-render-pixels-test MANUAL SOURCES tests/native_render.c tests/native_guest_stubs.c LINK native-render)
gp_test_program(native-render-line-pixels-test MANUAL SOURCES tests/native_render_line_pixels.c src/render/engine_line_variants.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-render-session-test MANUAL SOURCES tests/native_render_session.c tests/native_guest_stubs.c LINK native-render)

gp_test_program(frontend-art-test TEST native-frontend-master-art ARGS "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin" SOURCES
  tests/frontend_art.c src/render/frontend_art.c INCLUDE src LINK m)
add_test(NAME preserved-frontend-assets COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/frontend_assets.py")
gp_test_program(frontend-background-test TEST native-frontend-image-resources ARGS
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin" SOURCES tests/frontend_background.c src/render/frontend_background.c
  src/render/frontend_art.c src/render/engine_sprite.c INCLUDE src LINK m)
gp_test_program(hud-map-text-test TEST native-hud-map-text SOURCES tests/hud_map_text.c src/render/hud_text.c src/render/map_text.c INCLUDE
  src LINK m)
gp_test_program(hud-coverage-test TEST native-hud-glyph-coverage SOURCES tests/hud_coverage.c INCLUDE src)
add_test(NAME native-presentation-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/presentation_integration.py")

gp_test_program(fps-overlay-test TEST native-fps-overlay SOURCES tests/fps_overlay.c src/render/fps_overlay.c INCLUDE src/render LINK m)
gp_test_program(fps-overlay-pixels-test MANUAL SOURCES tests/fps_overlay_pixels.c src/render/fps_overlay.c ${GP_RENDERER_SOURCES} INCLUDE
  src/render LINK hle)
gp_test_program(native-movie-pixels-test MANUAL SOURCES tests/native_movie_pixels.c src/render/movie_frame.c ${GP_RENDERER_SOURCES} INCLUDE
  src/render LINK hle)
gp_test_program(native-render-rect-test TEST native-render-rectangle SOURCES tests/native_render_rect.c src/render/engine_rect.c INCLUDE
  src/render LINK m)
gp_test_program(native-render-rect-pixels-test MANUAL SOURCES tests/native_render_rect_pixels.c src/render/engine_rect.c ${GP_RENDERER_SOURCES}
  INCLUDE src/render LINK hle)
gp_test_program(native-sprite-storage-test TEST native-sprite-storage SOURCES tests/native_sprite_storage.c src/render/engine_sprite.c
  INCLUDE src/render LINK m)
gp_test_program(native-sprite-storage-pixels-test MANUAL SOURCES tests/native_sprite_storage_pixels.c src/render/engine_sprite.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-tinted-sprite-test TEST native-tinted-sprite SOURCES tests/native_tinted_sprite.c src/render/engine_tinted_sprite.c
  src/render/engine_quad_family.c src/render/engine_bridge.c INCLUDE src/render LINK m)
gp_test_program(native-tinted-sprite-pixels-test MANUAL SOURCES tests/native_tinted_sprite_pixels.c src/render/engine_tinted_sprite.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-polygon-variants-test TEST native-polygon-variants SOURCES tests/native_polygon_variants.c
  src/render/engine_polygon_variants.c INCLUDE src/render tests LINK m)
gp_test_program(native-engine-view-test TEST native-engine-view SOURCES tests/native_engine_view.c src/render/engine_bridge.c
  src/render/engine_geometry.c src/render/engine_sprite.c src/render/engine_tinted_sprite.c src/render/engine_quad_family.c INCLUDE
  src/render LINK m)
gp_test_program(native-render-aux-test TEST native-render-aux SOURCES tests/native_render_aux.c src/render/engine_aux_primitives.c INCLUDE
  src/render LINK m)
gp_test_program(native-quad-family-test TEST native-quad-family SOURCES tests/native_quad_family.c src/render/engine_quad_family.c INCLUDE
  src/render LINK m)
gp_test_program(native-quad-family-adapter-test TEST native-quad-family-adapter SOURCES tests/native_quad_family_adapter.c
  src/render/engine_quad_family.c src/render/engine_bridge.c INCLUDE src/render LINK m)
gp_test_program(native-textured-variants-test TEST native-textured-variants SOURCES tests/native_textured_variants.c
  src/render/engine_textured_variants.c INCLUDE src/render LINK m)
gp_test_program(native-textured-clip-pixels-test TEST native-textured-clip-pixels SOURCES tests/native_textured_clip_pixels.c
  src/render/engine_textured_variants.c src/render/engine_geometry.c src/render/engine_material_resolve.c src/render/engine_live_material.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-material-state-test TEST native-material-state SOURCES tests/native_material_state.c
  src/render/engine_material_state.c INCLUDE src/render)
gp_test_program(native-material-state-ui-test TEST native-material-state-ui SOURCES tests/native_material_state_ui.c
  src/render/engine_material_state.c src/render/engine_ui_material.c INCLUDE src/render)
gp_test_program(native-material-scene-test TEST native-material-scene SOURCES tests/native_material_scene.c
  src/render/engine_material_scene.c INCLUDE src/render)
gp_test_program(native-material-initial-test TEST native-material-initial SOURCES tests/native_material_initial.c
  src/render/engine_material_initial.c INCLUDE src/render)
gp_test_program(native-material-mode-test TEST native-material-mode SOURCES tests/native_material_mode.c src/render/engine_material_mode.c
  INCLUDE src/render)
gp_test_program(native-texture-registration-test TEST native-texture-registration SOURCES tests/native_texture_registration.c
  src/render/engine_texture_registration.c INCLUDE src/render)
gp_test_program(native-texture-slot-test TEST native-texture-slot SOURCES tests/native_texture_slot.c src/render/engine_texture_slot.c
  INCLUDE src/render)
gp_test_program(native-textured-material-test TEST native-textured-material SOURCES tests/native_textured_material.c
  src/render/engine_textured_material.c INCLUDE src/render)
gp_test_program(native-ui-material-test TEST native-ui-material SOURCES tests/native_ui_material.c src/render/engine_ui_material.c INCLUDE src/render)
gp_test_program(native-material-resolve-test TEST native-material-resolve SOURCES tests/native_material_resolve.c
  src/render/engine_material_resolve.c INCLUDE src/render)
gp_test_program(native-scaled-material-test TEST native-scaled-material SOURCES tests/native_scaled_material.c
  src/render/engine_scaled_material.c INCLUDE src/render)
gp_test_program(native-quad-family-pixels-test MANUAL SOURCES tests/native_quad_family_pixels.c src/render/engine_quad_family.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-render-aux-pixels-test MANUAL SOURCES tests/native_render_aux_pixels.c src/render/engine_aux_primitives.c
  ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-render-material-pixels-test MANUAL SOURCES tests/native_render_material_pixels.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-effect-key-pixels-test TEST native-effect-key-pixels SOURCES tests/native_effect_key_pixels.c
  src/render/engine_texture.c src/render/engine_material_resolve.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
gp_test_program(native-batch-pixels-test TEST native-batch-pixels SOURCES tests/native_batch_pixels.c ${GP_RENDERER_SOURCES} INCLUDE
  src/render LINK hle)
gp_test_program(native-polygon-pixels-test TEST native-polygon-pixels SOURCES tests/native_polygon_pixels.c
  src/render/engine_polygon_variants.c ${GP_RENDERER_SOURCES} INCLUDE src/render tests LINK hle)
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
gp_test_program(native-material-owner-test TEST native-material-owner SOURCES tests/native_material_owner.c
  src/render/engine_material_state.c src/render/engine_material_initial.c src/render/engine_material_scene.c INCLUDE src/render)
gp_test_program(native-material-commit-test TEST native-material-commit SOURCES tests/native_material_commit.c
  src/render/engine_live_material.c INCLUDE src/render)
gp_test_program(native-registration-owner-test TEST native-registration-owner SOURCES tests/native_registration_owner.c
  src/render/engine_registration_owner.c src/render/engine_texture_registration.c src/render/engine_texture_slot.c INCLUDE src/render)

gp_test_program(native-scaled-entry-test TEST native-scaled-entry SOURCES tests/native_scaled_entry.c src/render/engine_scaled_entry.c
  src/render/engine_quad_family.c src/render/engine_scaled_material.c INCLUDE src/render LINK m)
gp_test_program(loadout-spin-test TEST loadout-spin SOURCES tests/loadout_spin.c src/loadout_spin.c INCLUDE src)
gp_test_program(native-smaa-test TEST native-smaa-pixels SOURCES tests/native_smaa.c src/render/native_smaa.c LINK hle GL)
set_tests_properties(native-smaa-pixels PROPERTIES SKIP_RETURN_CODE 77)
gp_test_program(native-smaa-renderer-test TEST native-smaa-renderer SOURCES tests/native_smaa_renderer.c LINK native-render)
set_tests_properties(native-smaa-renderer PROPERTIES SKIP_RETURN_CODE 77)
gp_test_program(native-aspect-test TEST native-aspect-viewport SOURCES tests/native_aspect.c LINK native-render)
gp_test_program(native-aspect-pixels-test TEST native-aspect-pixels SOURCES tests/native_aspect_pixels.c LINK native-render)
set_tests_properties(native-aspect-pixels PROPERTIES SKIP_RETURN_CODE 77)

gp_test_program(native-aux-triangle-test TEST native-aux-triangle SOURCES tests/native_aux_triangle.c src/render/engine_aux_triangle.c
  src/render/engine_material_state.c INCLUDE src/render)
gp_test_program(native-texture-stage-test TEST native-texture-stage SOURCES tests/native_texture_stage.c src/render/engine_texture.c INCLUDE
  src/render)
gp_test_program(texture-name-pool-test TEST texture-name-pool SOURCES tests/texture_name_pool.c INCLUDE src/render)
gp_test_program(native-texture-capacity-test TEST native-texture-capacity SOURCES tests/native_texture_capacity.c
  src/render/engine_texture.c INCLUDE src/render)
gp_test_program(native-general-polygon-test TEST native-general-polygon SOURCES tests/native_general_polygon.c
  src/render/engine_general_polygon.c src/render/engine_general_polygon_entry.c src/render/engine_material_state.c INCLUDE src/render LINK m)
gp_test_program(native-shadow-mesh-test TEST native-shadow-mesh SOURCES tests/native_shadow_mesh.c ${GP_SHADOW_CORE_SOURCES} INCLUDE
  src/render src/render/shadows LINK m pthread)
gp_test_program(native-shadow-project-test TEST native-shadow-project SOURCES tests/native_shadow_project.c ${GP_SHADOW_CORE_SOURCES}
  src/render/shadows/native_shadow_project.c INCLUDE src/render src/render/shadows LINK m pthread)
gp_test_program(native-shadow-pixels-test MANUAL SOURCES tests/native_shadow_pixels.c ${GP_SHADOW_CORE_SOURCES}
  src/render/shadows/native_shadow_project.c ${GP_RENDERER_SOURCES} src/render/engine_live_material.c src/render/engine_material_state.c
  src/render/engine_material_resolve.c INCLUDE src/render src/render/shadows LINK hle)
gp_test_program(native-shadow-collision-test TEST native-shadow-collision SOURCES tests/native_shadow_collision.c
  src/render/shadows/native_shadow_collision.c INCLUDE src/render src/render/shadows LINK hle)
gp_test_program(native-shadow-live-test TEST native-shadow-live SOURCES tests/native_shadow_live.c src/render/shadows/native_shadow_live.c
  src/render/shadows/native_shadow_casters.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/shadows/vehicle_shadows.c src/render/shadows/vehicle_sources.c src/render/shadows/cockpit_shadows.c INCLUDE src/render
  src/render/shadows LINK hle)
# Remastered weapon fire (docs/WEAPON-EFFECTS.md): generated tables and replacement rules.
gp_test_program(weapon-fx-test TEST weapon-fx SOURCES tests/weapon_fx.c tests/surface_marks_stub.c src/render/weapon_fx.c INCLUDE src/render
  LINK hle m)
# Bullet holes and burn marks (docs/WEAPON-EFFECTS.md#marks): laying and
# grouping on synthetic faces, the draws through a stand-in renderer, and the
# shared rules against the sequel's reference masks when they are present.
add_executable(surface-marks-test tests/surface_marks.cpp src/render/surface_marks.cpp)
target_include_directories(surface-marks-test PRIVATE src/render)
target_compile_options(surface-marks-test PRIVATE -UNDEBUG -Wall -Wextra)
add_test(NAME surface-marks COMMAND surface-marks-test
  --golden "${CMAKE_CURRENT_SOURCE_DIR}/../shared/marks-golden.txt")
add_test(NAME native-shadow-source-integration COMMAND "${Python3_EXECUTABLE}"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/native_shadow_integration.py")
add_test(NAME lifted-native-register-handoffs COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/integrate_register_handoffs.py" --check)
add_test(NAME verified-oem-callback-integration COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/callback_integration.py")

gp_test_program(native-frontend-cache-test TEST native-frontend-cache SOURCES tests/native_frontend_cache.c src/render/frontend_cache.c
  INCLUDE src/render)
gp_test_program(native-frontend-cache-pixels-test MANUAL SOURCES tests/native_frontend_cache_pixels.c LINK native-render)

gp_test_program(native-depth-layers-test TEST native-depth-layers SOURCES tests/native_depth_layers.c src/render/engine_polygon_variants.c
  src/render/engine_live_material.c src/render/engine_material_state.c src/render/engine_material_resolve.c INCLUDE src/render LINK hle)

gp_test_program(native-shadow-surfaces-test TEST native-shadow-surfaces SOURCES tests/native_shadow_surfaces.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c INCLUDE src/render LINK m pthread)

gp_test_program(native-shadow-silhouette-test TEST native-shadow-silhouette SOURCES tests/native_shadow_silhouette.c
  src/render/shadows/silhouette.c INCLUDE src/render LINK m)
gp_test_program(vehicle-shadows-test TEST vehicle-shadows SOURCES tests/vehicle_shadows.c src/render/shadows/vehicle_shadows.c
  src/render/shadows/native_shadow_mesh.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c
  src/render/shadows/mask.c src/render/shadows/project.c src/render/shadows/receiver-mesh.c INCLUDE src/render LINK m pthread)
gp_test_program(shadow-optimization-test TEST shadow-optimization SOURCES tests/shadow_optimization.c tests/shadow_frame_replay.c
  tests/reference/vehicle_before_opt.c src/render/shadows/vehicle_shadows.c tests/reference/shadow_surfaces_before_opt.c
  tests/reference/shadow_silhouette_before_opt.c src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c INCLUDE
  src/render src/render/shadows LINK m pthread)

gp_test_program(shadow-casters-test TEST shadow-casters SOURCES tests/shadow_casters.c src/render/shadows/native_shadow_casters.c
  src/render/shadows/vehicle_sources.c INCLUDE src/render)
# Traffic-density lookup indexes (9 December 2026): indexed against linear scans,
# then again with GP_CASTER_INDEX=0, where both sides scan.
gp_test_program(shadow-indexes-test TEST shadow-indexes SOURCES tests/shadow_indexes.c src/render/shadows/native_shadow_mesh.c
  src/render/shadows/native_shadow_surfaces.c src/render/shadows/silhouette.c src/render/shadows/mask.c src/render/shadows/project.c
  src/render/shadows/receiver-mesh.c INCLUDE src/render LINK m pthread)
add_test(NAME shadow-indexes-linear COMMAND shadow-indexes-test)
set_tests_properties(shadow-indexes-linear PROPERTIES ENVIRONMENT "GP_CASTER_INDEX=0")

gp_test_program(shadow-receivers-test TEST shadow-receivers SOURCES tests/shadow_receivers.c src/render/shadows/native_shadow_surfaces.c
  src/render/shadows/silhouette.c INCLUDE src/render LINK m pthread)

gp_test_program(native-shadow-stencil-test SOURCES tests/native_shadow_stencil.c INCLUDE src/render LINK native-render)
# GPU fixture (docs/SHADOWS.md#cockpit-shadows); run with a display, optionally
# GP_TEST_LEGACY=1 or GP_TEST_LEGACY=nostencil and an MSAA sample count.
gp_test_program(cockpit-shadows-test SOURCES tests/cockpit_shadows.c INCLUDE src/render LINK native-render m)
gp_test_program(shadow-gpu-benchmark SOURCES tests/shadow_gpu_benchmark.c INCLUDE src/render LINK native-render)
gp_test_program(shadow-batch-compare SOURCES tests/shadow_batch_compare.c INCLUDE src/render DEFINITIONS GP_SHADOW_BATCH_INFO=1 LINK native-render m)

# Owned-display smoke compositing and GPU timing fixture; no desktop launch.
gp_test_program(native-smoke-pixels-test SOURCES tests/native_smoke_pixels.c INCLUDE src/render LINK native-render)

add_executable(debug-tools-test tests/debug_tools.c tests/demo_ui_stubs.c src/debug_tools.c)
target_include_directories(debug-tools-test PRIVATE src)
target_link_libraries(debug-tools-test PRIVATE hle)
target_compile_options(debug-tools-test PRIVATE -UNDEBUG -Wall -Wextra -Werror)
add_test(NAME native-debug-tools COMMAND debug-tools-test)
set_tests_properties(native-debug-tools PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
add_test(NAME native-debug-tools-integration COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/debug_tools_integration.py")

add_test(NAME native-campaign-selection-original COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/campaign_selection_original.py")

gp_test_program(demo-film-test TEST native-demo-film SOURCES tests/demo_film.c INCLUDE src LINK hle)
set_tests_properties(native-demo-film PROPERTIES TIMEOUT 10)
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
gp_test_program(cockpit-extension-test TEST cockpit-extension-geometry SOURCES tests/cockpit_extension.c src/cockpit_extension.c INCLUDE src
  ${GP_PCRECOMP_INCLUDES} LINK m)
add_test(NAME cockpit-extension-data COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/scripts/build_cockpit_data.py" --check)

gp_test_program(ship-collisions-test TEST civilian-ship-collisions ARGS "${CMAKE_CURRENT_SOURCE_DIR}/local/original-v2.gpn" SOURCES
  tests/ship_collisions.c src/ship_collisions.c INCLUDE src ${GP_PCRECOMP_INCLUDES} DEFINITIONS RECOMP_X87_EXTENDED=1)
add_test(NAME civilian-ship-original-branches COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/ship_collisions_original.py")

gp_test_program(billboard-texture-test TEST billboard-texture SOURCES tests/billboard_texture.c src/render/engine_texture.c INCLUDE src/render LINK m)


gp_test_program(menu-fonts-test SOURCES tests/menu_fonts.c INCLUDE src/render)
# The packs are optional here (the tests are disabled below when a pack is absent); name them
# from the source folder so any build folder works (17 December 2026).
add_test(NAME menu-fonts-pack COMMAND menu-fonts-test "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/GPoliceMenuFonts.bin")

gp_test_program(hud-art-test TEST hud-phosphor-art ARGS "${CMAKE_CURRENT_SOURCE_DIR}/assets/hud/GPoliceHUD.bin" SOURCES tests/hud_art.c
  INCLUDE src/render LINK m)
gp_test_program(hud-pixels-test SOURCES tests/hud_pixels.c INCLUDE src/render LINK native-render)

# Private GPU fixture; run through check_bloom_gpu.py on an owned display.
gp_test_program(flight-shutter-pixels-test SOURCES tests/flight_shutter_pixels.c LINK native-render)
gp_test_program(bloom-pixels-test SOURCES tests/bloom_pixels.c INCLUDE src/render LINK native-render)

gp_test_program(bloom-catalog-test TEST selective-bloom-catalog SOURCES tests/bloom_catalog.c INCLUDE src/render LINK m)
add_test(NAME native-bloom-gamma-catalog-integrity COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/bloom_gamma_integrity.py")
# Surface shading, stage 0 (docs/SURFACE-SHADING.md#tests): the shared header in C and C++, the
# generated class table, and the catalogue against the disc (skipped without it).
gp_test_program(surface-classes-test TEST native-surface-classes SOURCES tests/surface_classes.c tests/surface_shading_cxx.cpp
  INCLUDE src/render)
add_test(NAME native-surface-catalog COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/scripts/catalog_surfaces.py" --check)
set_tests_properties(native-surface-catalog PROPERTIES SKIP_RETURN_CODE 77)
# Surface shading, stage 1 (docs/SURFACE-SHADING.md#tests): the map light's rules (the centre and
# origin tests, shared corners, the soft top three, clip interpolation).
gp_test_program(surface-lamps-test TEST native-surface-lamps SOURCES tests/surface_lamps.c INCLUDE src/render LINK m)

gp_test_program(native-haze-test TEST native-haze-model-scene SOURCES tests/native_haze.c src/render/native_haze.c INCLUDE src/render LINK m)
gp_test_program(haze-pixels-test TEST native-haze-pixels SOURCES tests/haze_pixels.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)
# The dome lattice's reveal and pulse, over packets and fans alike.
gp_test_program(dome-lattice-pixels-test TEST native-dome-lattice-pixels SOURCES tests/dome_lattice_pixels.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)

add_test(NAME native-haze-source-integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/native_haze_integration.py)
add_test(NAME native-graphics-capabilities-original COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/.venv/bin/python" "${CMAKE_CURRENT_SOURCE_DIR}/tests/graphics_capabilities_original.py")

gp_test_program(haze-benchmark SOURCES tests/haze_benchmark.c ${GP_RENDERER_SOURCES} INCLUDE src/render LINK hle)

gp_test_program(graphics-settings-test TEST native-graphics-settings SOURCES tests/graphics_settings.c src/graphics_settings.c src/config.c
  src/config_store.c INCLUDE src)
# HD presentation defaults, pack check, grey-out and fallback (docs/GRAPHICS-MENU.md#hd-presentation).
gp_test_program(hd-presentation-test TEST native-hd-presentation
  ARGS "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceNative.ini" "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceLegacy.ini"
  SOURCES tests/hd_presentation.c src/presentation_packs.c src/graphics_settings.c src/config.c src/config_store.c INCLUDE src)
gp_test_program(graphics-renderer-update-test MANUAL SOURCES tests/graphics_renderer_update.c LINK native-render)
add_test(NAME native-graphics-menu-integration COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/graphics_menu_integration.py)

add_executable(graphics-menu-input-test tests/graphics_menu_input.c src/graphics_settings.c src/config.c src/config_store.c)
target_include_directories(graphics-menu-input-test PRIVATE src ${GP_PCRECOMP_INCLUDES} /usr/include/SDL2)
target_compile_options(graphics-menu-input-test PRIVATE -UNDEBUG -ffunction-sections -fdata-sections)
target_link_options(graphics-menu-input-test PRIVATE -Wl,--gc-sections)
target_link_libraries(graphics-menu-input-test PRIVATE -l:libSDL2-2.0.so.0 m)
add_test(NAME native-graphics-menu-input COMMAND graphics-menu-input-test)

add_executable(control-menu-input-test tests/control_menu_input.c src/bindings.c src/config.c src/config_store.c src/keyboard_config.c)
target_link_libraries(control-menu-input-test PRIVATE hle)
target_compile_options(control-menu-input-test PRIVATE -UNDEBUG -ffunction-sections -fdata-sections)
target_link_options(control-menu-input-test PRIVATE -Wl,--gc-sections)
add_test(NAME native-control-menu-input COMMAND control-menu-input-test)

gp_test_program(legacy-render-test TEST legacy-render-pixels SOURCES tests/legacy_render.c LINK native-render)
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
# The surface program (GP_SURFACE=none) must leave the batch fixture's pixels as they are, with
# the GPU timers on, called directly and through the render thread; the log must show both built.
foreach(mode off on)
    add_test(NAME native-batch-pixels-hold-thread-${mode} COMMAND native-batch-pixels-test)
    set_tests_properties(native-batch-pixels-hold-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=${mode};GP_SURFACE=hold")
    add_test(NAME native-batch-pixels-surface-thread-${mode} COMMAND sh -c
        "out=$(\"$0\" 2>&1); s=$?; printf '%s\\n' \"$out\"; [ $s -eq 0 ] && printf '%s' \"$out\" | grep -q 'Surface program on' && printf '%s' \"$out\" | grep -q 'surface-timers. on'"
        $<TARGET_FILE:native-batch-pixels-test>)
    set_tests_properties(native-batch-pixels-surface-thread-${mode} PROPERTIES ENVIRONMENT
        "SDL_VIDEODRIVER=offscreen;SDL_AUDIODRIVER=dummy;LIBGL_ALWAYS_SOFTWARE=1;GP_RENDER_THREAD=${mode};GP_SURFACE=none;GP_SURFACE_TIMERS=1")
endforeach()
add_test(NAME render-queue-generated COMMAND python3 -B ${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_render_queue.py --check)
# Private renderer A/B fixtures: explicit output directories; no player state.
gp_test_program(legacy-submission-test SOURCES tests/legacy_submission.c LINK native-render)
gp_test_program(legacy-submission-benchmark MANUAL SOURCES tests/legacy_submission_benchmark.c LINK native-render)
gp_test_program(flat-memory-test TEST flat-memory-bounds SOURCES tests/flat_memory.c LINK hle)
add_executable(guest-mem-pinned-reads-test tests/guest_mem_pinned_reads.c)
target_include_directories(guest-mem-pinned-reads-test PRIVATE "${PCRECOMP}/runtime/recomp32")
target_link_libraries(guest-mem-pinned-reads-test PRIVATE pthread)
add_test(NAME guest-mem-pinned-reads COMMAND guest-mem-pinned-reads-test)
gp_test_program(legacy-config-test TEST legacy-configuration ARGS "${CMAKE_CURRENT_SOURCE_DIR}/config/GPoliceLegacy.ini" SOURCES
  tests/legacy_config.c src/config.c INCLUDE src)

# Check the prepared menu and monitor artwork and any optional packs present
# when this build directory is configured.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/GPoliceMenus.bin")
  set_tests_properties(native-frontend-master-art native-frontend-image-resources PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/menus/replacements/loading-artwork-1536x1024.png")
  set_tests_properties(preserved-frontend-assets PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/monitor/g-police-hq-blind-artifacts-repaired-2773x1191.png")
  set_tests_properties(crt-monitor-assets PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts/GPoliceMenuFonts.bin")
  set_tests_properties(menu-fonts-pack PROPERTIES DISABLED TRUE)
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/hud/GPoliceHUD.bin")
  set_tests_properties(hud-phosphor-art PROPERTIES DISABLED TRUE)
endif()

endif()

endif() # Windows component selection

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
    if(face STREQUAL "SettingsFont.bin")
      set(face_path "${CMAKE_CURRENT_SOURCE_DIR}/../shared/${face}")
    else()
      set(face_path "${CMAKE_CURRENT_SOURCE_DIR}/src/${face}")
    endif()
    file(SHA256 "${face_path}" actual)
    if(NOT actual STREQUAL expected)
      set(official_faces_match FALSE)
    endif()
  endforeach()
  if(NOT official_faces_match)
    set_tests_properties(windows-beta2-settings-fonts PROPERTIES DISABLED TRUE)
    message(STATUS "Official face identity test disabled: contributor-generated faces in use")
  endif()
endif()

# One staging node owns shared output files, including direct test-target builds.
if(TARGET windows-cxx-runtime)
  foreach(consumer gpolice-native-windows windows-surface-marks windows-beta3-batch-pixels
                   windows-oem-import-preflight gpolice-windows-observe windows-flight-shutter-pixels)
    if(TARGET ${consumer})
      add_dependencies(${consumer} windows-cxx-runtime)
    endif()
  endforeach()
endif()
