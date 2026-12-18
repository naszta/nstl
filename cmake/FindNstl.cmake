SET(nstlroot_MAJOR_VERSION 0)
SET(nstlroot_MINOR_VERSION 6)
SET(nstlroot_BUILD_VERSION 0)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(Git)
if(GIT_FOUND)
  EXECUTE_PROCESS(
    COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}"
    OUTPUT_VARIABLE "nstlroot_BUILD_VERSION"
    RESULT_VARIABLE "nstl_git_cmd_result"
    ERROR_QUIET
    OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  if (nstl_git_cmd_result EQUAL 0)
    MESSAGE(STATUS "NSTL version: ${nstlroot_BUILD_VERSION}")
  else()
    MESSAGE(STATUS "NSTL version: no git")
    SET(nstlroot_BUILD_VERSION 0)
  endif()
endif()
SET(nstlroot_VERSION "${nstlroot_MAJOR_VERSION}.${nstlroot_MINOR_VERSION}.${nstlroot_BUILD_VERSION}")

# openssl for hashing
if (WIN32)
  set(NSTL_USING_OPENSSL OFF CACHE BOOL "NSTL using OpenSSL")
elseif(APPLE)
  set(NSTL_USING_OPENSSL OFF CACHE BOOL "NSTL using OpenSSL")
else()
  set(NSTL_USING_OPENSSL ON CACHE BOOL "NSTL using OpenSSL")
endif()
if (NSTL_USING_OPENSSL)
  find_package(OpenSSL REQUIRED)
endif()

try_compile(NSTL_USING_STD_CHRONO_IMPL
  ${CMAKE_CURRENT_BINARY_DIR}/temp
  ${CMAKE_CURRENT_LIST_DIR}/chrono_has_tzone.cpp
  OUTPUT_VARIABLE NSTL_USING_STD_CHRONO_OUT)

set(NSTL_USING_STD_CHRONO ${NSTL_USING_STD_CHRONO_IMPL} CACHE BOOL "Using standard chrono (or falling back to HH date)")
MESSAGE(STATUS "Using C++20 std::chrono: ${NSTL_USING_STD_CHRONO}")
if (NOT NSTL_USING_STD_CHRONO)
  add_compile_definitions(NSTL_USING_HH_DATE)
  if (WIN32)
    set(USE_SYSTEM_TZ_DB OFF CACHE BOOL "")
  else()
    set(USE_SYSTEM_TZ_DB ON CACHE BOOL "")
  endif()
  set(BUILD_TZ_LIB ON CACHE BOOL "")
  set(COMPILE_WITH_C_LOCALE ON CACHE BOOL "")

  set(NSTL_HH_DATE_VERSION v3.0.6 CACHE STRING "Howard Hinnant date version")
  message(STATUS "Downloading Howard Hinnant date version: ${NSTL_HH_DATE_VERSION}")

  FetchContent_Declare(
    date
    GIT_REPOSITORY https://github.com/HowardHinnant/date.git
    GIT_TAG        ${NSTL_HH_DATE_VERSION}
    GIT_SHALLOW    TRUE
    SYSTEM
    EXCLUDE_FROM_ALL
  )
  FetchContent_MakeAvailable(date)
endif()

if(LINUX)
  try_compile(NSTL_HAVE_BACKTRACE ${CMAKE_CURRENT_BINARY_DIR}/temp ${CMAKE_CURRENT_LIST_DIR}/backtrace_is_around.cpp LINK_LIBRARIES backtrace OUTPUT_VARIABLE HAVE_BACKTRACE_OUT)
else()
  set(NSTL_HAVE_BACKTRACE OFF CACHE INTERNAL BOOL "")
  set(NSTL_HAVE_BACKTRACE_OUT "Feature is Linux only" CACHE INTERNAL STRING "")
endif()
if (NSTL_HAVE_BACKTRACE)
  message(STATUS "NSTL_HAVE_BACKTRACE: ${NSTL_HAVE_BACKTRACE}")
else(NSTL_HAVE_BACKTRACE)
  message(STATUS "NSTL_HAVE_BACKTRACE: ${NSTL_HAVE_BACKTRACE} - ${NSTL_HAVE_BACKTRACE_OUT}")
endif(NSTL_HAVE_BACKTRACE)

option(NSTL_ENABLE_COVERAGE "Code coverage for Debug builds (see nstl_coverage_target)" ON)

function(nstl_strict_compiler_flags_directory)
  if (MSVC)
    add_compile_options(/W4 /WX /Zc:__cplusplus /arch:AVX2)
    add_compile_definitions(NOMINMAX _WIN32_WINNT=0x0603 NTDDI_VERSION=NTDDI_WINBLUE)
  else()
    add_compile_options(-Wall -Wextra -Wpedantic -Werror -Wmisleading-indentation -Wswitch-default -Wswitch-enum -Wold-style-cast -fstack-protector-strong -ftrivial-auto-var-init=zero)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64")
      add_compile_options(-fcf-protection=full -march=x86-64-v3)
    elseif(APPLE)
      add_compile_options(-mcpu=apple-m1)
    else()
      add_compile_options(-mcpu=native)
    endif()
    if(NOT APPLE)
      add_compile_options(-fstack-clash-protection)
      add_link_options(LINKER:-z,now LINKER:-z,relro)
    endif()
    add_compile_definitions(_GLIBCXX_ASSERTIONS)
    add_compile_options($<$<NOT:$<CONFIG:Debug>>:-U_FORTIFY_SOURCE> $<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=3>)
    # Coverage (gcov instrumentation, Debug only; generator expressions so multi-config generators work too)
    if(NSTL_ENABLE_COVERAGE)
      add_compile_options($<$<CONFIG:Debug>:--coverage>)
      add_link_options($<$<CONFIG:Debug>:--coverage>)
    endif()
  endif()
endfunction()

# Adds a `coverage` target: runs ctest on the Debug build and writes a Cobertura report
# (${CMAKE_BINARY_DIR}/coverage.xml) plus a text summary (${CMAKE_BINARY_DIR}/coverage.txt).
#   MSVC:      Microsoft.CodeCoverage.Console (ships with Visual Studio) instruments the test run dynamically.
#   GCC/Clang: the Debug build is compiled with --coverage, gcovr collects the results.
function(nstl_coverage_target)
  if(NOT NSTL_ENABLE_COVERAGE OR TARGET coverage)
    return()
  endif()
  set(_out_xml "${CMAKE_BINARY_DIR}/coverage.xml")
  set(_out_txt "${CMAKE_BINARY_DIR}/coverage.txt")
  if(MSVC)
    # cl.exe lives in <VS>/VC/Tools/MSVC/<ver>/bin/Host<arch>/<arch>/
    set(_vs_root "${CMAKE_CXX_COMPILER}")
    foreach(_i RANGE 7)
      cmake_path(GET _vs_root PARENT_PATH _vs_root)
    endforeach()
    find_program(NSTL_MS_CODE_COVERAGE Microsoft.CodeCoverage.Console
      HINTS "${CMAKE_GENERATOR_INSTANCE}/Common7/IDE/Extensions/Microsoft/CodeCoverage.Console"
            "${_vs_root}/Common7/IDE/Extensions/Microsoft/CodeCoverage.Console")
    if(NOT NSTL_MS_CODE_COVERAGE)
      message(STATUS "Coverage: Microsoft.CodeCoverage.Console not found, no coverage target")
      return()
    endif()
    set(_settings "${CMAKE_BINARY_DIR}/coverage.runsettings.xml")
    cmake_path(NATIVE_PATH CMAKE_SOURCE_DIR _src_native)
    string(REPLACE "\\" "\\\\" _src_regex "${_src_native}")
    string(REPLACE "." "\\." _src_regex "${_src_regex}")
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/coverage.runsettings.xml.in" "${_settings}" @ONLY)
    add_custom_target(coverage
      COMMAND "${NSTL_MS_CODE_COVERAGE}" collect --nologo
              --settings "${_settings}" --output-format cobertura --output "${_out_xml}"
              "${CMAKE_CTEST_COMMAND}" --build-config Debug --output-on-failure
      COMMAND "${CMAKE_COMMAND}" -DINPUT=${_out_xml} -DOUTPUT=${_out_txt}
              -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CoverageSummary.cmake"
      WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
      USES_TERMINAL
      COMMENT "Collecting code coverage (Debug)")
  else()
    find_program(NSTL_GCOVR gcovr)
    if(NOT NSTL_GCOVR)
      message(STATUS "Coverage: gcovr not found, no coverage target")
      return()
    endif()
    set(_gcov_exe gcov)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
      string(REGEX MATCH "^[0-9]+" _clang_major "${CMAKE_CXX_COMPILER_VERSION}")
      find_program(NSTL_LLVM_COV NAMES llvm-cov-${_clang_major} llvm-cov
        HINTS "/usr/lib/llvm-${_clang_major}/bin")
      if(NOT NSTL_LLVM_COV)
        message(STATUS "Coverage: llvm-cov not found, no coverage target")
        return()
      endif()
      set(_gcov_exe "${NSTL_LLVM_COV} gcov")
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
      string(REGEX MATCH "^[0-9]+" _gcc_major "${CMAKE_CXX_COMPILER_VERSION}")
      find_program(NSTL_GCOV NAMES gcov-${_gcc_major} gcov)
      if(NSTL_GCOV)
        set(_gcov_exe "${NSTL_GCOV}")
      endif()
    endif()
    add_custom_target(coverage
      COMMAND "${CMAKE_CTEST_COMMAND}" --build-config Debug --output-on-failure
      COMMAND "${NSTL_GCOVR}" --root "${CMAKE_SOURCE_DIR}" --object-directory "${CMAKE_BINARY_DIR}"
              --gcov-executable "${_gcov_exe}"
              --exclude ".*/_deps/.*" --exclude "${CMAKE_SOURCE_DIR}/(.*/)?tests?/.*"
              --exclude-throw-branches --exclude-unreachable-branches
              --cobertura "${_out_xml}"
              "${CMAKE_BINARY_DIR}"
      COMMAND "${CMAKE_COMMAND}" -DINPUT=${_out_xml} -DOUTPUT=${_out_txt}
              -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CoverageSummary.cmake"
      WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
      USES_TERMINAL
      VERBATIM
      COMMENT "Collecting code coverage (Debug)")
  endif()
endfunction()
