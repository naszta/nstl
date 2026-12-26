PROJECT(nstllib LANGUAGES CXX)

find_package(CURL COMPONENTS HTTPS SSL)

if (NOT WIN32)
  find_package(Iconv REQUIRED)
endif()

if (NSTL_USING_OPENSSL)
  include_directories(${OPENSSL_INCLUDE_DIR})
endif()

set(NSTL_USE_TELEMETRY ON CACHE BOOL "Turn on/off telemetry engine")

SET(nstllibHdrs
  nstl/args_editor.hpp
  nstl/backtrace.hpp
  nstl/base64.hpp
  nstl/c_timezone.hpp
  nstl/csv_common.hpp
  nstl/csv_dict_reader.hpp
  nstl/csv_escape.hpp
  nstl/compiler.hpp
  nstl/datahash_fwd.hpp
  nstl/datahash.hpp
  nstl/dead_lock_detect.hpp
  nstl/dns_tools.hpp
  nstl/env_var_raii.hpp
  nstl/exception.hpp
  nstl/file_trigger.hpp
  nstl/global_init.hpp
  nstl/handle_raii.hpp
  nstl/http_client.hpp
  nstl/ip_class.hpp
  nstl/ip_tools.hpp
  nstl/json_escape.hpp
  nstl/logger.hpp
  nstl/logging.hpp
  nstl/log_rotate.hpp
  nstl/macros.hpp
  nstl/math.hpp
  nstl/memory.hpp
  nstl/notifier.hpp
  nstl/parse.hpp
  nstl/ping.hpp
  nstl/range_print.hpp
  nstl/ro_buffer.hpp
  nstl/safe_basename.hpp
  nstl/scope_exit.hpp
  nstl/secure_string.hpp
  nstl/signal_barrier.hpp
  nstl/socket.hpp
  nstl/string.hpp
  nstl/temp_dir.hpp
  nstl/unlock_guard.hpp
  nstl/utf8.hpp
  nstl/vector.hpp
  nstl/version.hpp
)

SET(nstllibSrcs
  nstl/args_editor.cpp
  nstl/c_timezone.cpp
  nstl/csv_dict_reader.cpp
  nstl/csv_escape.cpp
  nstl/math.cpp
  nstl/datahash.cpp
  nstl/dead_lock_detect.cpp
  nstl/dns_tools.cpp
  nstl/env_var_raii.cpp
  nstl/exception.cpp
  nstl/global_init.cpp
  nstl/handle_raii.cpp
  nstl/http_client.cpp
  nstl/ip_tools.cpp
  nstl/logger.cpp
  nstl/logging.cpp
  nstl/log_rotate.cpp
  nstl/notifier.cpp
  nstl/ping.cpp
  nstl/signal_barrier_common.cpp
  nstl/socket.cpp
  nstl/temp_dir.cpp
  nstl/utf8.cpp
)

if (NSTL_USE_TELEMETRY)
  list(APPEND nstllibHdrs nstl/telemetry.hpp)
  list(APPEND nstllibSrcs nstl/telemetry.cpp)
endif()

CONFIGURE_FILE(${nstllib_SOURCE_DIR}/version.cpp.in ${nstllib_BINARY_DIR}/version.cpp @ONLY)
list(APPEND nstllibSrcs ${nstllib_BINARY_DIR}/version.cpp)

if(LINUX)
  list(APPEND nstllibSrcs nstl/signal_barrier_linux.cpp nstl/dns_tools_posix.cpp nstl/file_trigger_linux.cpp nstl/ping_posix.cpp)
  if (NSTL_HAVE_BACKTRACE)
    list(APPEND nstllibSrcs nstl/backtrace_linux.cpp)
  else ()
    list(APPEND nstllibSrcs nstl/backtrace_common.cpp)
  endif()
elseif(WIN32)
  list(APPEND nstllibSrcs nstl/signal_barrier.cpp nstl/backtrace_win32.cpp nstl/dns_tools_w32.cpp nstl/file_trigger_win32.cpp nstl/ping_w32.cpp)
else()
  list(APPEND nstllibSrcs nstl/signal_barrier.cpp nstl/backtrace_common.cpp nstl/dns_tools_posix.cpp nstl/file_trigger_apple.cpp nstl/ping_posix.cpp)
endif()

set(nstllib_private_dependencies
  CURL::libcurl
)

set(nstllib_public_dependencies
  TBB::tbb
  Boost::headers Boost::serialization
)

if(LINUX)
  if (NSTL_HAVE_BACKTRACE)
    list(APPEND nstllib_public_dependencies backtrace)
  endif()
endif()

if (NOT NSTL_USING_STD_CHRONO)
  list(APPEND nstllib_public_dependencies date::date date::date-tz)
endif()

if (NSTL_USING_OPENSSL)
  list(APPEND nstllibSrcs nstl/datahashopenssl.cpp)
  list(APPEND nstllib_private_dependencies OpenSSL::Crypto)
elseif(WIN32)
  list(APPEND nstllibSrcs nstl/datahashwin32.cpp)
  list(APPEND nstllib_private_dependencies Advapi32.lib)
elseif(APPLE)
  list(APPEND nstllibSrcs nstl/datahashmacos.cpp)
else()
  message(FATAL_ERROR "Win32 API, MacOS API or OpenSSL required")
endif()

ADD_LIBRARY(nstllib ${nstllibHdrs} ${nstllibSrcs})

target_compile_features(nstllib PUBLIC cxx_std_20)
target_include_directories(nstllib PUBLIC ${nstllib_SOURCE_DIR} ${Boost_INCLUDE_DIRS})

if(WIN32)
  set(nstllibWin32Macros WIN32_LEAN_AND_MEAN _CRT_NONSTDC_NO_DEPRECATE=1 _CRT_SECURE_NO_WARNINGS=1)
endif()

if (NSTL_USE_TELEMETRY)
  if(WIN32)
    target_compile_definitions(nstllib PUBLIC NSTL_USE_TELEMETRY PRIVATE ${nstllibWin32Macros})
  else()
    target_compile_definitions(nstllib PUBLIC NSTL_USE_TELEMETRY)
  endif()
elseif(WIN32)
  target_compile_definitions(nstllib PRIVATE ${nstllibWin32Macros})
endif()

if (NOT MSVC)
  target_compile_options(nstllib PRIVATE -frounding-math)
endif()

if (WIN32)
  list(APPEND nstllib_private_dependencies Ws2_32.lib Dnsapi.lib Iphlpapi.lib dbghelp.lib)
else()
  list(APPEND nstllib_private_dependencies resolv Iconv::Iconv)
endif()

target_link_libraries(nstllib PRIVATE ${nstllib_private_dependencies} PUBLIC ${nstllib_public_dependencies})

set_target_properties(nstllib PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
