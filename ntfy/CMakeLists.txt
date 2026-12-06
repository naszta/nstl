INCLUDE_DIRECTORIES(
  ${CMAKE_CURRENT_BINARY_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${nstllib_SOURCE_DIR}
)

SET(ntfylibHdrs
    nstl/ntfy.hpp
)

SET(ntfylibSrcs
    nstl/ntfy.cpp
)

add_library(ntfylib ${ntfylibSrcs} ${ntfylibHdrs})

target_compile_features(ntfylib PUBLIC cxx_std_20)
target_include_directories(ntfylib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ntfylib PUBLIC nstlddnslib nlohmann_json::nlohmann_json)
