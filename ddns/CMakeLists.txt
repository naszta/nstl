SET(ddnsHdrs
  config.hpp
  firewall.hpp
  worker.hpp
)

SET(ddnsSrcs
  config.cpp
  firewall.cpp
  worker.cpp
)

add_library(nstlddnslib STATIC ${ddnsSrcs} ${ddnsHdrs})
target_compile_features(nstlddnslib PUBLIC cxx_std_20)
target_include_directories(nstlddnslib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(nstlddnslib PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)


add_executable(nstlddns main.cpp)

target_compile_features(nstlddns PUBLIC cxx_std_20)

if(WIN32)
  target_compile_definitions(nstlddns PRIVATE WIN32_LEAN_AND_MEAN)
endif()

set_target_properties(nstlddns PROPERTIES
  VERSION ${nstlroot_VERSION}
  POSITION_INDEPENDENT_CODE ON
)

set(nstlddns_dependencies
  nstllib
  ntfylib
  TBB::tbb
  nlohmann_json::nlohmann_json
  Boost::headers
  Boost::program_options
)

if(LINUX)
  list(APPEND nstlddns_dependencies nftables)
endif()

TARGET_LINK_LIBRARIES(nstlddnslib PUBLIC ${nstlddns_dependencies})
TARGET_LINK_LIBRARIES(nstlddns PRIVATE nstlddnslib)

ADD_SUBDIRECTORY(test)

install(TARGETS nstlddns DESTINATION bin)
