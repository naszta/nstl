SET(realiplibHdrs
    client.hpp
    config.hpp
    id_store.hpp
    msg_tools.hpp
    rate_limit.hpp
    saver.hpp
    server.hpp
    stats.hpp
)

SET(realiplibSrcs
    client.cpp
    config.cpp
    id_store.cpp
    msg_tools.cpp
    rate_limit.cpp
    saver.cpp
    server.cpp
    stats.cpp
)

add_library(realiplib ${realiplibSrcs} ${realiplibHdrs})

target_compile_features(realiplib PUBLIC cxx_std_20)
target_include_directories(realiplib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(realiplib PUBLIC nstlddnslib TBB::tbb Boost::headers)
set_target_properties(realiplib PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
