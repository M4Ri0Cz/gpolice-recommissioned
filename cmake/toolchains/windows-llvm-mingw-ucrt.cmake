# Chainloaded by vcpkg's x64-mingw-ucrt triplet. Resolve binaries from PATH so
# the versioned toolchain can live in a user-selected, isolated directory.
find_program(GPOLICE_CLANG NAMES cc cc.exe clang clang.exe REQUIRED)
find_program(GPOLICE_WINDRES NAMES windres windres.exe REQUIRED)

# CMake 4.4 no longer provides a Platform/MinGW module. The MinGW vcpkg
# triplet selects the GNU ABI; CMake's canonical Windows system name lets
# upstream projects (including SDL 2.32) select their Windows implementation.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

execute_process(
  COMMAND "${GPOLICE_CLANG}" -dumpmachine
  RESULT_VARIABLE _gpolice_clang_status
  OUTPUT_VARIABLE _gpolice_clang_target
  ERROR_VARIABLE _gpolice_clang_error
  OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT _gpolice_clang_status EQUAL 0 OR
   NOT _gpolice_clang_target STREQUAL "x86_64-w64-windows-gnu")
  message(FATAL_ERROR
    "Expected LLVM/Clang targeting x86_64-w64-windows-gnu; found '${_gpolice_clang_target}'. ${_gpolice_clang_error}")
endif()

execute_process(
  COMMAND "${GPOLICE_CLANG}" --version
  RESULT_VARIABLE _gpolice_version_status
  OUTPUT_VARIABLE _gpolice_clang_version
  ERROR_VARIABLE _gpolice_version_error)
if(NOT _gpolice_version_status EQUAL 0 OR
   NOT _gpolice_clang_version MATCHES "clang version 22\\.1\\.8")
  message(FATAL_ERROR
    "Expected the validated Clang 22.1.8 toolchain. ${_gpolice_version_error}\n${_gpolice_clang_version}")
endif()

get_filename_component(_gpolice_bin_dir "${GPOLICE_CLANG}" DIRECTORY)
get_filename_component(_gpolice_toolchain_root "${_gpolice_bin_dir}" DIRECTORY)
set(_gpolice_sysroot "${_gpolice_toolchain_root}/x86_64-w64-mingw32")
if(NOT EXISTS "${_gpolice_toolchain_root}/include/windows.h" OR
   NOT EXISTS "${_gpolice_sysroot}/lib/libucrt.a")
  message(FATAL_ERROR
    "The selected compiler installation does not contain the validated x64 MinGW UCRT sysroot: '${_gpolice_sysroot}'")
endif()

set(CMAKE_C_COMPILER "${GPOLICE_CLANG}" CACHE FILEPATH "LLVM/Clang compiler" FORCE)
set(CMAKE_C_COMPILER_TARGET "x86_64-w64-windows-gnu" CACHE STRING "GNU Windows x64 target" FORCE)
set(CMAKE_RC_COMPILER "${GPOLICE_WINDRES}" CACHE FILEPATH "LLVM MinGW resource compiler" FORCE)

# C++17 surface marks share the same validated GNU/UCRT compiler and sysroot.
find_program(GPOLICE_CLANGXX NAMES c++ c++.exe clang++ clang++.exe
  PATHS "${_gpolice_bin_dir}" NO_DEFAULT_PATH REQUIRED)
execute_process(COMMAND "${GPOLICE_CLANGXX}" -dumpmachine
  RESULT_VARIABLE _gpolice_cxx_status OUTPUT_VARIABLE _gpolice_cxx_target
  OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT _gpolice_cxx_status EQUAL 0 OR NOT _gpolice_cxx_target STREQUAL "x86_64-w64-windows-gnu")
  message(FATAL_ERROR "C++ compiler must use the validated Windows GNU target")
endif()
set(CMAKE_CXX_COMPILER "${GPOLICE_CLANGXX}" CACHE FILEPATH "LLVM/Clang C++ compiler" FORCE)
set(CMAKE_CXX_COMPILER_TARGET "x86_64-w64-windows-gnu" CACHE STRING "GNU Windows x64 target" FORCE)
