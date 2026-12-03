set(BOOST_ENABLE_CMAKE ON)
if(POLICY CMP0167)
  cmake_policy(SET CMP0167 NEW)
endif()

find_package(Boost 1.70.0 COMPONENTS headers serialization program_options tokenizer QUIET)
if (Boost_FOUND)
  message(STATUS "Boost found locally")
else()
  set(NSTL_BOOST_VERSION boost-1.92.0 CACHE STRING "boost version")
  set(BOOST_INCLUDE_LIBRARIES serialization;program_options;tokenizer;headers)
  message(STATUS "Downloading Boost version: ${NSTL_BOOST_VERSION}; included: ${BOOST_INCLUDE_LIBRARIES}")
  FetchContent_Declare(
    Boost
    GIT_REPOSITORY https://github.com/boostorg/boost.git
    GIT_TAG ${NSTL_BOOST_VERSION}
    GIT_SHALLOW TRUE
    SYSTEM
    EXCLUDE_FROM_ALL
  )
  FetchContent_MakeAvailable(Boost)
endif()
