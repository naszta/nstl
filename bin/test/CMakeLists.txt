add_executable(multi_test main_test.cpp)

target_compile_features(multi_test PUBLIC cxx_std_20)
TARGET_LINK_LIBRARIES(multi_test nstllib)
