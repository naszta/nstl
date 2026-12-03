SET(nstlroot_MAJOR_VERSION 0)
SET(nstlroot_MINOR_VERSION 6)
SET(nstlroot_BUILD_VERSION 0)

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
