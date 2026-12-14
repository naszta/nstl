if (APPLE)
  add_executable(multi_runner main_macos.cpp)
elseif (WIN32)
  add_executable(multi_runner main_win32.cpp)
else()
  add_executable(multi_runner main_linux.cpp)
endif()

target_compile_features(multi_runner PUBLIC cxx_std_20)

set_target_properties(multi_runner PROPERTIES
  VERSION ${nstlroot_VERSION}
  POSITION_INDEPENDENT_CODE ON
)

if(WIN32)
  target_compile_definitions(multi_runner PRIVATE WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS=1)
endif()

TARGET_LINK_LIBRARIES(multi_runner nstllib)

install(TARGETS multi_runner DESTINATION bin)
