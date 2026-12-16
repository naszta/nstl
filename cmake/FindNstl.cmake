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
  endif()
endfunction()
