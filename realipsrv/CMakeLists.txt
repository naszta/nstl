SET(realipsrvSrcs
  main.cpp
)

ADD_EXECUTABLE(realipsrv ${realipsrvSrcs})

TARGET_LINK_LIBRARIES(realipsrv realiplib Boost::headers Boost::program_options)

install(TARGETS realipsrv DESTINATION bin)
