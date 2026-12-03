#ifndef _NSTL_REALIP_FWD
#define _NSTL_REALIP_FWD 1

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#define SOCKET int
#define INVALID_SOCKET -1
#endif

#endif
