SET(realipsrvHdrs
  config.hpp
)

SET(realipsrvSrcs
  config.cpp
  main.cpp
)

ADD_EXECUTABLE(realipsrv ${realipsrvSrcs} ${realipsrvHdrs})

TARGET_LINK_LIBRARIES(realipsrv realiplib Boost::headers Boost::program_options nlohmann_json::nlohmann_json)

install(TARGETS realipsrv DESTINATION bin)
