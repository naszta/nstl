SET(ntfylibHdrs
    nstl/ntfy.hpp
    nstl/ntfy_log.hpp
)

SET(ntfylibSrcs
    nstl/ntfy.cpp
    nstl/ntfy_log.cpp
)

add_library(ntfylib ${ntfylibSrcs} ${ntfylibHdrs})

target_compile_features(ntfylib PUBLIC cxx_std_20)
target_include_directories(ntfylib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ntfylib PUBLIC nstlddnslib nlohmann_json::nlohmann_json)
set_target_properties(ntfylib PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)

if(WIN32)
  target_compile_definitions(ntfylib PRIVATE WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS=1)
endif()
