SET(nstltestSrcs
  main.cpp
  ntfy_tests.cpp
  realip_tests.cpp
  log_rotate_tests.cpp
  ping_tests.cpp
  csv_dict_reader_tests.cpp
  ip_tools_tests.cpp
  version_tests.cpp
  args_editor_tests.cpp
  backtrace_tests.cpp
  parse_tests.cpp
  c_timezone_tests.cpp
  exception_tests.cpp
  logging_tests.cpp
  range_print_tests.cpp
  ro_buffer_tests.cpp
  scope_exit_tests.cpp
  unlock_guard_tests.cpp
  safe_basename_tests.cpp
  dns_tools_tests.cpp
  temp_dir_tests.cpp
  string_tests.cpp
  datahash_tests.cpp
  env_var_raii_tests.cpp
  dead_lock_detect_tests.cpp
  macros_tests.cpp
  signal_barrier_tests.cpp
  memory_tests.cpp
  base64_tests.cpp
  vector_tests.cpp
  http_client_tests.cpp
  file_trigger_tests.cpp
  math_tests.cpp
  handle_raii_tests.cpp
  global_init_tests.cpp
  json_escape_tests.cpp
  utf8_tests.cpp
)

ADD_EXECUTABLE(nstltest ${nstltestSrcs})

TARGET_LINK_LIBRARIES(nstltest realiplib ntfylib GTest::gtest Boost::headers Boost::uuid Boost::program_options nlohmann_json::nlohmann_json)

if(WIN32)
  target_compile_definitions(nstltest PRIVATE WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS=1)
endif()

include(GoogleTest)

SET(NSTL_ENVIRONMENT_LOCAL "Local unittest")
if(DEFINED ENV{NSTL_ENVIRONMENT})
  set(NSTL_ENVIRONMENT_LOCAL "$ENV{NSTL_ENVIRONMENT}")
endif()
SET(NSTL_ENVIRONMENT "${NSTL_ENVIRONMENT_LOCAL}" CACHE STRING "NSTL environment")

gtest_discover_tests(nstltest
  PROPERTIES ENVIRONMENT "NSTL_ENVIRONMENT=${NSTL_ENVIRONMENT}")
