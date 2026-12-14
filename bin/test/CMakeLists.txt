add_executable(multi_test main_test.cpp)

target_compile_features(multi_test PUBLIC cxx_std_20)
TARGET_LINK_LIBRARIES(multi_test nstllib)
if(WIN32)
  target_compile_definitions(multi_test PRIVATE WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS=1)
endif()
