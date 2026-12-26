SET(nstlddnstestSrcs
  ${CMAKE_SOURCE_DIR}/tests/main.cpp
  config_tests.cpp
  nft_tests.cpp
  worker_tests.cpp
)

ADD_EXECUTABLE(nstlddnstest ${nstlddnstestSrcs})

target_compile_features(nstlddnstest PUBLIC cxx_std_20)

TARGET_LINK_LIBRARIES(nstlddnstest nstlddnslib GTest::gtest Boost::headers Boost::program_options)

include(GoogleTest)
gtest_discover_tests(nstlddnstest)

add_test(NAME nstlddnstest COMMAND nstlddnstest)

# Own executable: it replaces the system's res_nquery, which would break the tests doing real lookups
if(NOT WIN32)
  ADD_EXECUTABLE(nstlddnsresolvertest ${CMAKE_SOURCE_DIR}/tests/main.cpp resolver_failure_tests.cpp)
  target_compile_features(nstlddnsresolvertest PUBLIC cxx_std_20)
  TARGET_LINK_LIBRARIES(nstlddnsresolvertest nstlddnslib GTest::gtest Boost::headers Boost::program_options)
  gtest_discover_tests(nstlddnsresolvertest)
endif()
