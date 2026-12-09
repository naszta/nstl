#include "global_init.hpp"
#include "exception.hpp"
#include "backtrace.hpp"
#ifdef NSTL_USE_TELEMETRY
#include "telemetry.hpp"
#endif

#include <atomic>

#include <curl/curl.h>
#ifdef _WIN32
#include <ws2tcpip.h>
#endif

#ifdef __linux__
#include <unistd.h>
#include <sys/signalfd.h>
#include <signal.h>
#endif

namespace nstl
{
namespace
{
constexpr int invalid_file_handle = -1;
std::atomic_bool init_done{false};
std::atomic_int sfd_global{ invalid_file_handle };

#ifdef __linux__
int openSignalFile(const bool signal_init_)
{
    if (!signal_init_)
    {
        return invalid_file_handle;
    }
    sigset_t mask, orig;
    ::sigemptyset(&mask);
    ::sigaddset(&mask, SIGINT);
    ::sigaddset(&mask, SIGTERM);
    ::sigaddset(&mask, SIGQUIT);
    NSTL2_THROW_EXCEPTION_IF(::sigprocmask(SIG_BLOCK, &mask, &orig) < 0, "sigprocmask failed");
    const int sfd = ::signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK);
    NSTL2_THROW_EXCEPTION_IF(sfd < 0, "signalfd failed");
    return sfd;
}
#else
int openSignalFile(const bool) { return invalid_file_handle; }
#endif
} // namespace

int global_init::getSignalFile() { return sfd_global; }

global_init::global_init(bool signal_init_, const bool curl_init_) : _curl_init{ curl_init_ }
{
    NSTL2_THROW_EXCEPTION_IF(init_done.exchange(true), "global_init did run once");

    sfd_global.store(openSignalFile(signal_init_));

    bt::backtrace_init();

    if (this->_curl_init)
    {
        const auto result = ::curl_global_init(CURL_GLOBAL_DEFAULT);
        NSTL2_THROW_EXCEPTION_IF(result != CURLE_OK, "curl_global_init failed: " << ::curl_easy_strerror(result));
#ifdef _WIN32
    } else {
        WSADATA wsaData;
        NSTL2_THROW_EXCEPTION_IF(::WSAStartup(MAKEWORD(2, 2), &wsaData) != 0, "TCP/IP init failed");
#endif
    }

#ifdef NSTL_USE_TELEMETRY
    send_telemetry();
#endif
}

global_init::~global_init()
{
    if (this->_curl_init)
    {
        ::curl_global_cleanup();
#ifdef _WIN32
    } else {
        ::WSACleanup();
#endif
    }

#ifdef __linux__
    if (const int sfd = sfd_global.exchange(invalid_file_handle); 0 <= sfd)
    {
        ::close(sfd);
    }
#endif
}
} // namespace nstl
