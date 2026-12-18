cmake_minimum_required(VERSION 3.28)
if (POLICY CMP0148)
  cmake_policy(SET CMP0148 NEW)
endif()

PROJECT(nstlroot)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

include(CheckPIESupported)
include(FetchContent)
include(cmake/FindNstl.cmake)
include(cmake/IncludeBoost.cmake)
include(cmake/IncludeTbb.cmake)
include(cmake/IncludeCurl.cmake)
include(cmake/IncludeGTest.cmake)
include(cmake/IncludeJson.cmake)

check_pie_supported()
nstl_strict_compiler_flags_directory()

add_compile_definitions($<$<CONFIG:RELEASE>:NDEBUG>)

enable_testing()
nstl_coverage_target()

ADD_SUBDIRECTORY(nstl)
ADD_SUBDIRECTORY(ntfy)
ADD_SUBDIRECTORY(realip)

ADD_SUBDIRECTORY(bin)
ADD_SUBDIRECTORY(ddns)
ADD_SUBDIRECTORY(spf_resolver)
ADD_SUBDIRECTORY(realipsrv)

ADD_SUBDIRECTORY(tests)
ADD_SUBDIRECTORY(bin/test)
