INCLUDE_DIRECTORIES(
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${nstllib_SOURCE_DIR}
)

SET(realiplibHdrs
    client.hpp
    id_store.hpp
    msg_tools.hpp
    server.hpp
    socket.hpp
    stats.hpp
)

SET(realiplibSrcs
    client.cpp
    id_store.cpp
    msg_tools.cpp
    server.cpp
    socket.cpp
    stats.cpp
)

add_library(realiplib ${realiplibSrcs} ${realiplibHdrs})

target_compile_features(realiplib PUBLIC cxx_std_20)
target_include_directories(realiplib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(realiplib PUBLIC nstlddnslib)
