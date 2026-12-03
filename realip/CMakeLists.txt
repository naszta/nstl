INCLUDE_DIRECTORIES(
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${nstllib_SOURCE_DIR}
)

SET(realiplibHdrs
    client.hpp
    fwd.hpp
    server.hpp
    socket_tools.hpp
)

SET(realiplibSrcs
    client.cpp
    server.cpp
    socket_tools.cpp
)

add_library(realiplib ${realiplibSrcs} ${realiplibHdrs})

target_compile_features(realiplib PUBLIC cxx_std_20)
target_include_directories(realiplib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(realiplib PUBLIC nstlddnslib)
