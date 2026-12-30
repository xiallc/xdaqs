/*
 * Copyright (C) 2024-2026 Contemporary Software Pty Ltd
 * All rights reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <atomic>
#include <cstring>
#include <fstream>
#include <sstream>

#include <cs/net-ip.hpp>

#if CS_NET_WINDOWS

#if defined(HAVE_KQUEUE) || defined(HAVE_POLL)
#error Windows does not support KQUEUE or POLL
#endif

#define HAVE_WSA_EVENT 1

#include <ws2tcpip.h>
#include <iphlpapi.h>

#if defined(_MSC_VER)
#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#endif

#else /* CS_NET_WINDOWS */

#include <fcntl.h>
#include <ifaddrs.h>
#include <net/route.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string.h>
#include <unistd.h>

#if __FreeBSD__ || __rtems__
#include <net/if_dl.h>
#include <sys/sysctl.h>
#endif /* __FreeBSD__ || __rtems__ */

#if __linux__
#include <net/if.h>
#include <sys/ioctl.h>
#include <filesystem>
#endif /* __linux__ */

/*
 * Prefer order is kqueue, poll and then blocking
 */
#if HAVE_KQUEUE
#include <sys/event.h>
#endif /* HAVE_KQUEUE */

#if HAVE_POLL
#include <poll.h>
#if !defined(INFTIM)
#define INFTIM (-1)
#endif /* INFTIM */
#endif /* HAVE_POLL */

#endif /* CS_NET_WINDOWS */

#include <openssl/err.h>

#include <iostream>

static void os_set_errno(int err) {
#if CS_NET_WINDOWS
    switch (err) {
        case WSAEWOULDBLOCK:
            errno = EWOULDBLOCK;
            break;
        case WSAEINPROGRESS:
            errno = EINPROGRESS;
            break;
        case WSAEALREADY:
            errno = EALREADY;
            break;
        case WSAENOTSOCK:
            errno = ENOTSOCK;
            break;
        case WSAEDESTADDRREQ:
            errno = EDESTADDRREQ;
            break;
        case WSAEMSGSIZE:
            errno = EMSGSIZE;
            break;
        case WSAEPROTOTYPE:
            errno = EPROTOTYPE;
            break;
        case WSAENOPROTOOPT:
            errno = ENOPROTOOPT;
            break;
        case WSAEPROTONOSUPPORT:
            errno = EPROTONOSUPPORT;
            break;
        case WSAEOPNOTSUPP:
            errno = EOPNOTSUPP;
            break;
        case WSAEAFNOSUPPORT:
            errno = EAFNOSUPPORT;
            break;
        case WSAEADDRINUSE:
            errno = EADDRINUSE;
            break;
        case WSAEADDRNOTAVAIL:
            errno = EADDRNOTAVAIL;
            break;
        case WSAENETDOWN:
            errno = ENETDOWN;
            break;
        case WSAENETUNREACH:
            errno = ENETUNREACH;
            break;
        case WSAENETRESET:
            errno = ENETRESET;
            break;
        case WSAECONNABORTED:
            errno = ECONNABORTED;
            break;
        case WSAECONNRESET:
            errno = ECONNRESET;
            break;
        case WSAENOBUFS:
            errno = ENOBUFS;
            break;
        case WSAEISCONN:
            errno = EISCONN;
            break;
        case WSAENOTCONN:
            errno = ENOTCONN;
            break;
        case WSAESHUTDOWN:
            errno = EPIPE;
            break;
        case WSAETIMEDOUT:
            errno = ETIMEDOUT;
            break;
        case WSAECONNREFUSED:
            errno = ECONNREFUSED;
            break;
        case WSAELOOP:
            errno = ELOOP;
            break;
        case WSAENAMETOOLONG:
            errno = ENAMETOOLONG;
            break;
        case WSAEHOSTDOWN:
#ifdef EHOSTDOWN
            errno = EHOSTDOWN;
#else
            errno = EHOSTUNREACH;
#endif
            break;
        case WSAEHOSTUNREACH:
            errno = EHOSTUNREACH;
            break;
        case WSAEINVAL:
            errno = EINVAL;
            break;
        case WSAEACCES:
            errno = EACCES;
            break;
        case WSAEFAULT:
            errno = EFAULT;
            break;
        default:
            errno = err;
            break;
    }
#else
    (void) err;
#endif
}

#if CS_NET_WINDOWS

static SOCKET os_fd(int fd) {
    return static_cast<SOCKET>(fd);
}
static int os_size_t_int(size_t s) {
    return s > INT_MAX ? INT_MAX : static_cast<int>(s);
}
/* The template read and write calls can have any type so make a void* first */
#define os_in(p) static_cast<char*>(static_cast<void*>(p))
#define os_out(p) static_cast<const char*>(static_cast<const void*>(p))

#else /* CS_NET_WINDOWS */

static int os_fd(int fd) {
    return fd;
}
#define os_size_t_int(s) static_cast<size_t>(s)
#define os_in(p) static_cast<void*>(p)
#define os_out(p) static_cast<const void*>(p)

#endif /* CS_NET_WINDOWS */

static ssize_t os_read(int fd, void *buf, size_t nbytes) {
#if CS_NET_WINDOWS
    return ::recv(
        os_fd(fd), static_cast<char*>(buf),
        os_size_t_int(nbytes), 0);
#else
    return ::read(fd, buf, nbytes);
#endif
}

static ssize_t os_write(int fd, const void *buf, size_t nbytes) {
#if CS_NET_WINDOWS
    return ::send(
        static_cast<SOCKET>(fd), static_cast<const char*>(buf),
        os_size_t_int(nbytes), 0);
#else
    return ::write(fd, buf, nbytes);
#endif
}

static int os_errno() {
    int err;
#if CS_NET_WINDOWS
    err = ::WSAGetLastError();
#else
    err = errno;
#endif
    os_set_errno(err);
    return err;
}

static std::string os_strerror(int err) {
#if CS_NET_WINDOWS
    char* s = nullptr;
    DWORD len =
        ::FormatMessageA(
            FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
            nullptr, static_cast<DWORD>(err),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
            reinterpret_cast<LPSTR>(&s), 0, nullptr);
    if (len == 0 || s == nullptr) {
        return "winsock error " + std::to_string(err);
    }
    std::string message(s, len);
    ::LocalFree(s);
    while (!message.empty() &&
           (message.back() == '\r' || message.back() == '\n')) {
        message.pop_back();
    }
    return message;
#else /* CS_NET_WINDOWS */
    return std::string(::strerror(err));
#endif /* CS_NET_WINDOWS */
}

static bool os_is_eintr(int err) {
#if CS_NET_WINDOWS
    return err == WSAEINTR;
#else
    return err == EINTR;
#endif
}

static bool os_is_eagain(int err) {
#if CS_NET_WINDOWS
    return err == WSAEWOULDBLOCK;
#else
    return err == EAGAIN || err == EWOULDBLOCK;
#endif
}

static bool os_is_ealready(int err) {
#if defined(_WIN64) || defined(_WIN32)
    return err == WSAEWOULDBLOCK || err == WSAEINPROGRESS || err == WSAEALREADY;
#else
    return err == EINPROGRESS || err == EALREADY || err == EWOULDBLOCK;
#endif
}

static bool os_is_eisconn(int err) {
#if defined(_WIN64) || defined(_WIN32)
    return err == WSAEISCONN;
#else
    return err == EISCONN;
#endif
}

static bool os_is_ewouldblock(int err) {
#if CS_NET_WINDOWS
    return err == WSAEWOULDBLOCK;
#else
    return err == EWOULDBLOCK;
#endif
}

static bool os_is_epipe(int err) {
#if CS_NET_WINDOWS
    return err == WSAECONNRESET || err == WSAESHUTDOWN;
#else
    return err == EPIPE;
#endif
}

#if !CS_NET_WINDOWS

static void posix_nonblocking(int fd, bool nonblocking) {
    int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags < 0) {
        throw std::runtime_error(
            std::string("cs: net: waiter: fcntl get: ") +
            ::strerror(errno));
    }
    if (nonblocking) {
        if ((flags & O_NONBLOCK) == 0) {
            flags |= O_NONBLOCK;
        } else {
            fd = -1;
        }
    } else {
        if ((flags & O_NONBLOCK) != 0) {
            flags &= ~O_NONBLOCK;
        } else {
            fd = -1;
        }
    }
    if (fd >= 0) {
        auto r = ::fcntl(fd, F_SETFL, flags);
        if (r < 0) {
            throw std::runtime_error(
                std::string("cs: net: waiter: fcntl set: ") +
                ::strerror(errno));
        }
    }
}

#endif /* CS_NET_WINDOWS */

namespace cs {
namespace net {
namespace ip {
/*
 * Debug trace support
 */
static constexpr bool secure_trace = false;
static constexpr bool socket_trace = false;
static constexpr bool waiter_trace = false;
#if HAVE_KQUEUE
static constexpr bool kqueue_trace = false;
#endif /* HAVE_KQUEUE */
#if HAVE_POLL
static constexpr bool poll_trace = false;
#endif /* HAVE_POLL */
#if CS_NET_WINDOWS
static constexpr bool wsa_trace = false;
#endif /* CS_NET_WINDOWS */

#if CS_NET_WINDOWS
static wsa_starter_ptr wsa_starts;

wsa_starter::wsa_starter() {
    WORD wVersionRequested = MAKEWORD(2, 2);
    WSADATA wsaData;
    int err = ::WSAStartup(wVersionRequested, &wsaData);
    if (err != 0) {
        std::cout << "cs:net: WSAStartup failed with error: " << err
                  << std::endl;
    }
}

wsa_starter::~wsa_starter() {
    ::WSACleanup();
}

__declspec(dllexport) wsa_starter_ptr _stdcall make_wsa_starter() {
    if (!wsa_starts) {
        wsa_starts = std::make_shared<wsa_starter>();
    }
    return wsa_starts;
}
#endif /* CS_NET_WINDOWS */

/*
 * Initialise only once.
 */
static std::atomic_bool secure_initialised;
#if USE_OPENSSL_FIPS
static OSSL_PROVIDER* secure_fips;
static OSSL_PROVIDER* secure_base;
#endif

waiter::waiter() : nonblocking(false), fd(-1) {
}

waiter::waiter(bool nonblocking_) : nonblocking(nonblocking_), fd(-1) {
}

waiter::waiter(bool nonblocking_, int fd_) : nonblocking(nonblocking_), fd(-1) {
    open(fd_);
}

waiter::~waiter() {
    close();
}

void waiter::open(int fd_) {
    if (fd_ == -1) {
        throw std::runtime_error(
            std::string("cs: net: waiter: fd not open"));
    }
    if (fd != -1) {
        throw std::runtime_error(
            std::string("cs: net: waiter: fd already set"));
    }
    fd = fd_;
    if (waiter_trace) {
        std::cout << "waiter: open: fd=" << fd_ << std::endl << std::flush;
    }
    set_nonblocking();
}

void waiter::close() {
    if (waiter_trace) {
        std::cout << "waiter: close: fd=" << fd << std::endl << std::flush;
    }
    fd = -1;
}

bool waiter::wait(mode , timestamp& ) {
    return true;
}

void waiter::wake() {
}

void waiter::check() {
    if (!is_open()) {
        throw std::runtime_error(
            std::string("cs: net: waiter: not open"));
    }
}

void waiter::set_nonblocking() {
}

timestamp waiter::get_now() const {
    auto now = clock::now();
    auto now_ms =
        std::chrono::time_point_cast<std::chrono::milliseconds>(now);
    return static_cast<timestamp>(now_ms.time_since_epoch().count());
}

timestamp waiter::update_timeout(timestamp& timeout, timestamp& from) const {
    auto to = get_now();
    auto period_ms = to - from;
    from = to;
    if (period_ms > timeout) {
        timeout = 0;
    } else {
        timeout -= period_ms;
    }
    return period_ms;
}

waiter& waiter::operator=(waiter&& from) noexcept {
    std::cout << "waiter move" << std::endl;
    nonblocking = from.nonblocking;
    from.nonblocking = false;
    fd = from.fd.exchange(-1);
    return *this;
}

#if HAVE_KQUEUE
struct kqueue_waiter : public waiter {
    std::atomic_int kq;
    kqueue_waiter();
    kqueue_waiter(int fd);
    void open(int fd) override;
    void close() override;
    bool wait(mode what, timestamp& timeout) override;
    void wake() override;
    void wake(int kfd);
    void set_nonblocking() override;
    kqueue_waiter& operator=(kqueue_waiter&& from) noexcept;
};

kqueue_waiter::kqueue_waiter() : waiter(true), kq(-1) {
}

kqueue_waiter::kqueue_waiter(int fd) : waiter(true, fd), kq(-1) {
}

void kqueue_waiter::open(int fd_) {
    kq = kqueue();
    if (kq < 0) {
        throw std::runtime_error(
            std::string("cs: net: kqueue: failed to create: ") +
            ::strerror(errno));
    }
    if (kqueue_trace) {
        std::cout << "kqueue: open: kq=" << kq << " fd=" << fd_
                  << std::endl << std::flush;
    }
    struct kevent cevent;
    EV_SET(
        &cevent, kq, EVFILT_USER, EV_ADD | EV_ENABLE | EV_CLEAR,
        0, 0, nullptr);
    kevent(kq, &cevent, 1, nullptr, 0, nullptr);
    waiter::open(fd_);
}

void kqueue_waiter::close() {
    if (kqueue_trace) {
        std::cout << "kqueue: close: kq=" << kq << " fd=" << fd
                  << std::endl << std::flush;
    }
    waiter::close();
    if (kq >= 0) {
        int kq_ = kq;
        kq = -1;
        wake(kq_);
        ::close(kq_);
    }
}

bool kqueue_waiter::wait(mode what, timestamp& timeout) {
    if (is_closed()) {
        errno = EPIPE;
        return false;
    }
    struct kevent cevents[3];
    int events = 0;
    EV_SET(
        &cevents[events++], kq, EVFILT_USER, EV_ADD | EV_ENABLE | EV_CLEAR,
        0, 0, nullptr);
    switch (what) {
        case mode::rd:
            EV_SET(
                &cevents[events++], fd, EVFILT_READ, EV_ADD | EV_ENABLE | EV_EOF,
                0, 0, nullptr);
            EV_SET(
                &cevents[events++], fd, EVFILT_WRITE, EV_ADD | EV_DISABLE,
                0, 0, nullptr);
            break;
        case mode::wr:
            EV_SET(
                &cevents[events++], fd, EVFILT_READ, EV_ADD | EV_DISABLE,
                0, 0, nullptr);
            EV_SET(
                &cevents[events++], fd, EVFILT_WRITE, EV_ADD | EV_ENABLE | EV_EOF,
                0, 0, nullptr);
            break;
        case mode::rdwr:
        default:
            EV_SET(
                &cevents[events++], fd, EVFILT_READ, EV_ADD | EV_ENABLE | EV_EOF,
                0, 0, nullptr);
            EV_SET(
                &cevents[events++], fd, EVFILT_WRITE, EV_ADD | EV_ENABLE | EV_EOF,
                0, 0, nullptr);
            break;
    }
    if (kqueue_trace) {
        std::cout << "kqueue: event: set: kq=" << kq << " fd=" << fd
                  << std::endl << std::flush;
    }
    auto re = kevent(kq, &cevents[0], events, nullptr, 0, nullptr);
    if (kqueue_trace) {
        std::cout << "kqueue: event: set: kq=" << kq
                  << " re=" << re
                  << std::endl << std::flush;
    }
    if (re < 0) {
        throw std::runtime_error(
            std::string("cs: net: kqueue: kevent set error: mode=") +
            std::to_string(int(what)) + ": " + ::strerror(errno));
    }
    struct timespec to = {};
    struct timespec* top;
    if (timeout == 0) {
        top = nullptr;
    } else {
        top = &to;
    }
    auto from = get_now();
    while (true) {
        if (top != nullptr) {
            top->tv_sec = timeout / 1000;
            top->tv_nsec = (timeout % 1000) * 1000000;
        }
        if (kqueue_trace) {
            std::cout << "kqueue: event: kq=" << kq
                      << " timeout=" << timeout
                      << " tv_sec=" << to.tv_sec
                      << " tv_nsec=" << to.tv_nsec
                      << std::endl << std::flush;
        }
        struct kevent event;
        re = kevent(kq, nullptr, 0, &event, 1, top);
        if (top != nullptr) {
            update_timeout(timeout, from);
        }
        if (kqueue_trace) {
            std::cout << "kqueue: event: kq=" << kq << " re=" << re
                      << " event.filter=" << event.filter
                      << " timeout=" << timeout << std::endl << std::flush;
        }
        if (re == 0) {
            if (event.filter == EVFILT_USER) {
                errno = EINTR;
                if (kqueue_trace) {
                    std::cout << "kqueue: wake-up: fd=" << fd << std::endl;
                }
                return false;
            }
            if (is_open()) {
                if (kqueue_trace) {
                    std::cout << "kqueue: timeout: fd=" << fd
                              << std::endl << std::flush;
                }
                errno = ETIMEDOUT;
            } else {
                if (kqueue_trace) {
                    std::cout << "kqueue: epipe: fd=" << fd
                              << std::endl << std::flush;
                }
                errno = EPIPE;
            }
            return false;
        } else if (re < 0) {
            throw std::runtime_error(
                std::string("cs: net: kqueue: kevent get error: ") +
                ::strerror(errno));
        }
        if (kqueue_trace) {
            std::cout << "kqueue: event: fd=" << fd
                      << " flags=" << std::hex << event.flags << std::dec
                      << std::endl << std::flush;
        }
        if ((event.flags & EV_ERROR) != 0) {
            int eno = static_cast<int>(event.data);
            if (eno != EINTR) {
                errno = eno;
                return false;
            }
        } else if ((event.flags & EV_EOF) != 0) {
            errno = EPIPE;
            return false;
        }
        return true;
    }
}

void kqueue_waiter::wake() {
    if (kqueue_trace) {
        std::cout << "kqueue: wake: kq=" << kq << " fd=" << fd << std::endl;
    }
    wake(kq);
}

void kqueue_waiter::wake(int kq_) {
    if (kq_ >= 0) {
        struct kevent event;
        EV_SET(
            &event, kq_, EVFILT_USER, 0, NOTE_TRIGGER, 0, nullptr);
        auto re = kevent(kq_, &event, 1, nullptr, 0, nullptr);
        if (re < 0) {
            throw std::runtime_error(
                std::string("cs: net: kqueue: kevent wake set error: ") +
                ": " + ::strerror(errno));
        }
    }
}

void kqueue_waiter::set_nonblocking() {
    posix_nonblocking(fd, nonblocking);
}

kqueue_waiter& kqueue_waiter::operator=(kqueue_waiter&& from) noexcept {
    waiter::operator=(std::move(from));
    kq = from.kq.exchange(-1);
    return *this;
}
#endif /* HAVE_KQUEUE */

#if HAVE_POLL
struct poll_waiter : public waiter {
    int wake_pipe[2];
    poll_waiter();
    poll_waiter(int fd);
    ~poll_waiter() override;
    void close() override;
    bool wait(mode what, timestamp& timeout) override;
    void wake() override;
    void set_nonblocking() override;
};

poll_waiter::poll_waiter() : waiter(true), wake_pipe{-1, -1} {
    if (::pipe(wake_pipe) == 0) {
        posix_nonblocking(wake_pipe[0], true);
        posix_nonblocking(wake_pipe[1], true);
    }
}

poll_waiter::poll_waiter(int fd) : waiter(true, fd), wake_pipe{-1, -1} {
    if (::pipe(wake_pipe) == 0) {
        posix_nonblocking(wake_pipe[0], true);
        posix_nonblocking(wake_pipe[1], true);
    }
}

poll_waiter::~poll_waiter() {
    poll_waiter::close();
    if (wake_pipe[0] >= 0) {
        ::close(wake_pipe[0]);
        wake_pipe[0] = -1;
    }
    if (wake_pipe[1] >= 0) {
        ::close(wake_pipe[1]);
        wake_pipe[1] = -1;
    }
}

void poll_waiter::close() {
    waiter::close();
    wake();
}

void poll_waiter::wake() {
    if (wake_pipe[1] >= 0) {
        char c = 1;
        auto r = ::write(wake_pipe[1], &c, 1);
        (void) r;
    }
}

bool poll_waiter::wait(mode what, timestamp& timeout) {
    if (poll_trace) {
        std::cout << "poll: wait: fd=" << fd << " - mode=" << int(what)
                  << " timeout=" << timeout
                  << std::endl << std::flush;
    }
    const bool has_timeout = timeout != 0;
    auto from = get_now();
    while (true) {
        struct pollfd pfds[2];
        pfds[0].fd = fd.load();
        pfds[0].revents = 0;
        pfds[1].fd = wake_pipe[0];
        pfds[1].events = POLLIN;
        pfds[1].revents = 0;
        nfds_t nfds = (wake_pipe[0] >= 0) ? 2 : 1;
        switch (what) {
            case mode::rd:
                pfds[0].events = POLLIN | POLLRDNORM;
                break;
            case mode::wr:
                pfds[0].events = POLLOUT | POLLWRNORM;
                break;
            case mode::rdwr:
            default:
                pfds[0].events = POLLIN | POLLRDNORM | POLLOUT | POLLWRNORM;
                break;
        }
        const int to = has_timeout ? static_cast<int>(timeout) :
#if __linux__
            100;
#else /* __linux __ */
            INFTIM;
#endif /* __linux */
        if (pfds[0].fd < 0 ||!is_open()) {
            errno = EPIPE;
            if (poll_trace) {
                std::cout << "poll: wait: fd=" << fd << " - EBADF"
                          << std::endl << std::flush;
            }
            return false;
        }
        auto r = ::poll(pfds, nfds, to);
        if (has_timeout) {
            update_timeout(timeout, from);
        }
        if (r < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        } else if (r == 0) {
            if (has_timeout) {
                errno = ETIMEDOUT;
                if (poll_trace) {
                    std::cout << "poll: wait: fd=" << fd << " - ETIMEDOUT"
                              << std::endl << std::flush;
                }
                return false;
            }
        }
        if (nfds == 2 && (pfds[1].revents & POLLIN) != 0) {
            char drain[16];
            while (::read(wake_pipe[0], drain, sizeof(drain)) > 0) {
            }
            errno = is_open() ? EINTR : EPIPE;
            return false;
        }
        if ((pfds[0].revents & POLLNVAL) != 0) {
            if (poll_trace) {
                std::cout << "poll: wait: fd=" << fd << " - EBADF"
                          << std::endl << std::flush;
            }
            errno = EBADF;
            return false;
        }
        if ((pfds[0].revents & POLLERR) != 0) {
            if (poll_trace) {
                std::cout << "poll: wait: fd=" << fd << " - EIO"
                          << std::endl << std::flush;
            }
            errno = EIO;
            return false;
        }
        if ((pfds[0].revents & POLLHUP) != 0) {
            if (poll_trace) {
                std::cout << "poll: wait: fd=" << fd << " - ENOTCONN"
                          << std::endl << std::flush;
            }
            errno = ENOTCONN;
            return false;
        }
        if (poll_trace) {
            std::cout << "poll: wait: fd=" << fd << " - OK"
                      << std::endl << std::flush;
        }
        return true;
    }
}

void poll_waiter::set_nonblocking() {
    posix_nonblocking(fd, nonblocking);
}
#endif /* HAVE_POLL */

#if HAVE_WSA_EVENT
struct wsa_event_waiter : public waiter {
    WSAEVENT event;

    wsa_event_waiter();
    wsa_event_waiter(int fd);
    ~wsa_event_waiter() override;

    void open(int fd) override;
    void close() override;
    bool wait(mode what, timestamp& timeout) override;
    void wake() override;
    void set_nonblocking() override;
    wsa_event_waiter& operator=(wsa_event_waiter&& from) noexcept;

    SOCKET get_socket() {
        return static_cast<SOCKET>(fd.load());
    }
};

wsa_event_waiter::wsa_event_waiter()
    : waiter(true), event(WSA_INVALID_EVENT) {
}

wsa_event_waiter::wsa_event_waiter(int fd)
    : waiter(true, fd), event(WSA_INVALID_EVENT) {
}

wsa_event_waiter::~wsa_event_waiter() {
    wsa_event_waiter::close();
    if (event != WSA_INVALID_EVENT) {
        ::WSACloseEvent(event);
        event = WSA_INVALID_EVENT;
    }
}

void wsa_event_waiter::open(int fd_) {
    if (event == WSA_INVALID_EVENT) {
        event = ::WSACreateEvent();
        if (event == WSA_INVALID_EVENT) {
            throw std::runtime_error(
                std::string("cs: net: wsa: create event failed: ") +
                std::to_string(::WSAGetLastError()));
        }
    }
    if (wsa_trace) {
        std::cout << "cs: wsa: open: event=" << event << " fd=" << fd_
                  << std::endl << std::flush;
    }
    waiter::open(fd_);
}

void wsa_event_waiter::close() {
    if (wsa_trace) {
        std::cout << "cs: wsa: close: event=" << event << " fd=" << fd
                  << std::endl << std::flush;
    }
    if (fd != -1 && event != WSA_INVALID_EVENT) {
        ::WSAEventSelect(get_socket(), nullptr, 0);
    }
    waiter::close();
    if (event != WSA_INVALID_EVENT) {
        ::WSASetEvent(event);
    }
}

bool wsa_event_waiter::wait(mode what, timestamp& timeout) {
    if (is_closed()) {
        ::SetLastError(WSAECONNRESET);
        os_set_errno(WSAECONNRESET);
        return false;
    }

    long network_events = FD_CLOSE;
    switch (what) {
        case mode::rd:
            network_events |= FD_READ | FD_ACCEPT;
            break;
        case mode::wr:
            network_events |= FD_WRITE | FD_CONNECT;
            break;
        case mode::rdwr:
        default:
            network_events |= FD_READ | FD_WRITE | FD_ACCEPT | FD_CONNECT;
            break;
    }

    auto sock = get_socket();
    auto r = ::WSAEventSelect(sock, event, network_events);
    if (r != 0) {
        os_set_errno(::WSAGetLastError());
        if (wsa_trace) {
            std::cout << "cs: wsa: event select failed: " << ::WSAGetLastError()
                      << std::endl << std::flush;
        }
        return false;
    }

    DWORD wait_timeout =
        (timeout == 0) ? WSA_INFINITE : static_cast<DWORD>(timeout);
    auto from = get_now();

    while (true) {
        if (!is_open()) {
            os_set_errno(WSAECONNRESET);
            return false;
        }

        if (wsa_trace) {
            std::cout << "cs: wsa: wait: sleep: fd=" << fd
                      << std::endl << std::flush;
        }

        DWORD res =
            ::WSAWaitForMultipleEvents(1, &event, FALSE, wait_timeout, FALSE);

        if (wsa_trace) {
            std::cout << "cs: wsa: wait: woken: fd=" << fd
                      << " res=" << res
                      << std::endl << std::flush;
        }

        if (timeout != 0) {
            auto period = update_timeout(timeout, from);
            if (wsa_trace) {
                std::cout << "cs: wsa: wait: timeout period: fd=" << fd
                          << " period=" << period
                          << std::endl << std::flush;
            }
        }

        if (res == WSA_WAIT_TIMEOUT) {
            ::SetLastError(WSAETIMEDOUT);
            os_set_errno(WSAETIMEDOUT);
            if (wsa_trace) {
                std::cout << "cs: wsa: wait: timeout: fd=" << fd
                          << std::endl << std::flush;
            }
            return false;
        } else if (res == WSA_WAIT_FAILED) {
            os_set_errno(::WSAGetLastError());
            if (wsa_trace) {
                std::cout << "cs: wsa: wait: failed: fd=" << fd << " err="
                          << ::WSAGetLastError()
                          << std::endl << std::flush;
            }
            return false;
        }

        WSANETWORKEVENTS ne;
        r = ::WSAEnumNetworkEvents(sock, event, &ne);
        if (r == 0) {
            if (wsa_trace) {
                std::cout << "cs: wsa: wait: event triggered: fd=" << fd
                          << " events=" << ne.lNetworkEvents
                          << std::endl << std::flush;
            }
            if ((ne.lNetworkEvents & FD_CLOSE) != 0) {
                int err = ne.iErrorCode[FD_CLOSE_BIT];
                if (err == 0) {
                    err = WSAESHUTDOWN;
                }
                ::SetLastError(err);
                os_set_errno(err);
                return false;
            }
        } else {
            ::WSAResetEvent(event);
        }

        return true;
    }
}

void wsa_event_waiter::wake() {
    if (event != WSA_INVALID_EVENT) {
        if (wsa_trace) {
            std::cout << "wsa: wake: event=" << event << " fd=" << fd
                      << std::endl;
        }
        ::WSASetEvent(event);
    }
}

void wsa_event_waiter::set_nonblocking() {
    u_long nb_mode = nonblocking ? 1 : 0;
    int r = ::ioctlsocket(get_socket(), FIONBIO, &nb_mode);
    if (r != 0) {
        os_set_errno(::WSAGetLastError());
        throw std::runtime_error(
            std::string("cs: net: waiter: ioctlsocket: ") +
            std::to_string(os_errno()));
    }
}

wsa_event_waiter& wsa_event_waiter::operator=(wsa_event_waiter&& from) noexcept {
    waiter::operator=(std::move(from));
    if (event != WSA_INVALID_EVENT) {
        ::WSACloseEvent(event);
    }
    event = from.event;
    from.event = WSA_INVALID_EVENT;
    return *this;
}
#endif /* HAVE_WSA_EVENT */

/*
 * The code is organsized so kqueue and poll both build
 * if present.
 */
#if HAVE_KQUEUE
using net_waiter = kqueue_waiter;
#elif HAVE_POLL
using net_waiter = poll_waiter;
#elif HAVE_WSA_EVENT
using net_waiter = wsa_event_waiter;
#else
using net_waiter = waiter;
#endif

mac::mac(const mac& right) {
    *this = right;
}

mac::mac(const std::string& mac_str) {
    set(mac_str);
}

mac::mac(const char* mac_str) {
    set(mac_str);
}

mac::mac() {
    std::memset(octets, 0, size);
}

void mac::reset() {
}

void mac::set(const std::string& mac_str) {
    set(mac_str.c_str());
}

void mac::set(const char* mac_str) {
    std::istringstream iss(mac_str);
    iss >> std::hex;
    for (size_t o = 0; o < size; ++o) {
        if (iss.eof()) {
            throw std::invalid_argument(
                "cs: net: mac: invalid length: position: " + std::to_string(o));
        }
        unsigned int octet;
        iss >> octet;
        if (octet > std::numeric_limits<octet_type>::max()) {
            throw std::invalid_argument(
                "cs: net: mac: invalid value: position: " + std::to_string(o));
        }
        octets[o] = static_cast<octet_type>(octet);
        if (o < size - 1) {
            char delimiter;
            iss >> delimiter;
            if (delimiter != ':') {
                throw std::invalid_argument(
                    "cs: net: mac: invalid delimiter: position: " +
                    std::to_string(o));
            }
        }
    }
}

std::string mac::get() const {
    std::ostringstream oss;
    oss << std::setfill('0') << std::hex;
    for (size_t o = 0; o < size; ++o) {
        oss << std::setw(2) << static_cast<unsigned int>(octets[o]);
        if (o < size - 1) {
            oss << ':';
        }
    }
    return oss.str();
}

mac& mac::operator=(const mac& right) {
    std::memcpy(octets, right.octets, size);
    return *this;
}

mac& mac::operator=(const std::string& mac_str) {
    set(mac_str);
    return *this;
}

mac& mac::operator=(const char* mac_str) {
    set(mac_str);
    return *this;
}

bool mac::operator==(const mac& right) const {
    return std::memcmp(octets, right.octets, size) == 0;
}

bool mac::operator==(const std::string& right) const {
    mac mr(right);
    return *this == mr;
}

bool mac::operator==(const char* right) const {
    mac mr(right);
    return *this == mr;
}

bool mac::operator!=(const mac& right) const {
    return !(*this == right);
}

bool mac::operator!=(const std::string& right) const {
    return !(*this == right);
}

bool mac::operator!=(const char* right) const {
    return !(*this == right);
}

address::address(
    const address::addr_type addr_host, address::port_type port_host)
    : valid(false), addr(0), port(0) {
    set_addr(addr_host);
    set_port(port_host);
}

address::address(const address& rhs)
    : valid(rhs.valid.load()), addr(rhs.addr), port(rhs.port) {
}

address::address(const std::string& host_colon_service) {
    set(host_colon_service);
}

address::address(const char* host_colon_service) {
    set(host_colon_service);
}

address::address() {
    reset();
}

void address::reset() {
    valid = false;
    addr = 0;
    port = 0;
}

void address::set(const std::string& host_colon_service) {
    std::string addr_str;
    std::string port_str;
    const char* addr_c_str = nullptr;
    const char* port_c_str = nullptr;
    reset();
    auto colon = host_colon_service.find(':');
    if (colon != std::string::npos) {
        addr_str = host_colon_service.substr(0, colon);
        port_str = host_colon_service.substr(colon + 1);
        if (!addr_str.empty()) {
            addr_c_str = addr_str.c_str();
        }
        if (!port_str.empty()) {
            port_c_str = port_str.c_str();
        }
    } else {
        addr_c_str = host_colon_service.c_str();
    }
    if (addr_c_str != nullptr || port_c_str != nullptr) {
#if CS_NET_WINDOWS
        ADDRINFOA hints = {};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_flags = AI_ADDRCONFIG;
        PADDRINFOA res0 = nullptr;
        auto r = ::getaddrinfo(addr_c_str, port_c_str, &hints, &res0);
        if (r != 0) {
            throw std::invalid_argument(
                std::string("cs: net: address: ") + host_colon_service +
                ": " + ::gai_strerror(r));
        }
        if (res0 == nullptr || res0->ai_addr == nullptr) {
            if (res0 != nullptr) {
                ::freeaddrinfo(res0);
            }
            throw std::invalid_argument(
                std::string("cs: net: address: ") + host_colon_service +
                ": failed to resolve");
        }
        if (res0 != nullptr) {
            auto* saddr = reinterpret_cast<struct sockaddr_in*>(res0->ai_addr);
            if (addr_c_str != nullptr) {
                addr = saddr->sin_addr.s_addr;
            }
            if (port_c_str != nullptr) {
                port = saddr->sin_port;
            }
            valid = true;
        }
        ::freeaddrinfo(res0);
#else /* CS_NET_WINDOWS */
        struct addrinfo* res0;
        auto r = ::getaddrinfo(addr_c_str, port_c_str, 0, &res0);
        if (r != 0) {
            throw std::invalid_argument(
                std::string("cs: net: address: ") + host_colon_service +
                ": " + ::gai_strerror(r));
        }
        struct addrinfo* res = res0;
        while (res != NULL && (res->ai_family != AF_INET)) {
            res = res->ai_next;
        }
        if (res) {
            if (addr_c_str != nullptr) {
                addr = ((struct sockaddr_in*) res->ai_addr)->sin_addr.s_addr;
            }
            if (port_c_str != nullptr) {
                port = ((struct sockaddr_in*) res->ai_addr)->sin_port;
            }
        }
        ::freeaddrinfo(res0);
        valid = true;
#endif /* CS_NET_WINDOWS */
    }
}

void address::set(const char* host_colon_service) {
    set(std::string(host_colon_service));
}

std::string address::get(fmt_type fmt) const {
    std::string s;
    if (valid) {
        if (fmt == fmt_addr_port || fmt == fmt_addr) {
            s = get_addr_str();
        }
        if (port != 0 && (fmt == fmt_addr_port || fmt == fmt_port)) {
            if (fmt == fmt_addr_port) {
                s += ':';
            }
            s += std::to_string(get_port());
        }
    } else {
        s = "not-valid";
    }
    return s;
}

void address::set_addr(const std::string& host) {
    set_addr(host.c_str());
}

void address::set_addr(const char* hostname) {
    struct addrinfo* res0;
    auto r = ::getaddrinfo(hostname, 0, 0, &res0);
    if (r != 0) {
        throw std::invalid_argument(
            std::string("cs: net: address: ") + hostname +
            ": " + ::gai_strerror(r));
    }
    struct addrinfo* res = res0;
    while (res != NULL && (res->ai_family != AF_INET)) {
        res = res->ai_next;
    }
    if (res) {
        addr = ((struct sockaddr_in*) res->ai_addr)->sin_addr.s_addr;
    }
    ::freeaddrinfo(res0);
    valid = true;
}

void address::set_addr(const addr_type addr_host) {
    addr = htonl(addr_host);
    valid = true;
}

address::addr_type address::get_addr() const {
    valid_check();
    address_check();
    return ntohl(addr);
}

std::string address::get_addr_str() const {
    valid_check();
    char buf[INET_ADDRSTRLEN] = { 0 };
    struct in_addr in;
    in.s_addr = addr;
    ::inet_ntop(AF_INET, &in, buf, static_cast<socklen_t>(sizeof(buf)));
    return std::string(buf);
}

void address::set_port(const std::string& port_host) {
    set_port(port_host.c_str());
}

void address::set_port(const char* port_host) {
    struct addrinfo* res0;
    auto r = ::getaddrinfo(0, port_host, 0, &res0);
    if (r != 0) {
        throw std::invalid_argument(
            std::string("cs: net: address: ") + port_host +
            ": " + ::gai_strerror(r));
    }
    struct addrinfo* res = res0;
    while (res != NULL && (res->ai_family != AF_INET)) {
        res = res->ai_next;
    }
    if (res) {
        port = ((struct sockaddr_in*) res->ai_addr)->sin_port;
    }
    ::freeaddrinfo(res0);
    valid = true;
}

void address::set_port(const port_type port_host) {
    port = htons(port_host);
    valid = true;
}

address::port_type address::get_port() const {
    valid_check();
    port_check();
    return ntohs(port);
}

void address::set_net_addr(const addr_type addr_net) {
    addr = addr_net;
    valid = true;
}

address::addr_type address::get_net_addr() const {
    valid_check();
    address_check();
    return addr;
}

void address::set_net_port(const port_type port_net) {
    port = port_net;
    valid = true;
}

address::port_type address::get_net_port() const {
    valid_check();
    port_check();
    return port;
}

address::operator struct sockaddr_in() const {
    valid_check();
    address_check();
    port_check();
    struct sockaddr_in saddr = {};
#if __FreeBSD__ || __rtems__
    saddr.sin_len = sizeof(struct sockaddr_in);
#endif
    saddr.sin_family = AF_INET;
    saddr.sin_addr.s_addr = addr;
    saddr.sin_port = port;
    return saddr;
}

address::operator struct in_addr() const {
    valid_check();
    address_check();
    struct in_addr saddr = { 0 };
    saddr.s_addr = addr;
    return saddr;
}

bool address::operator==(const address& right) const {
    return
        valid == right.valid && addr == right.addr && port == right.port;
}

bool address::operator!=(const address& right) const {
    return !(*this == right);
}

bool address::operator==(const addr_type right_host) const {
    return valid && addr == htonl(right_host);
}

bool address::operator!=(const addr_type right_host) const {
    return !(*this == right_host);
}

bool address::operator==(const port_type right_host) const {
    return valid && port == htons(right_host);
}

bool address::operator!=(const port_type right_host) const {
    return !(*this == right_host);
}

bool address::operator==(const struct sockaddr_in& saddr) const {
    bool r = valid && (saddr.sin_family == AF_INET && saddr.sin_addr.s_addr == addr);
    if (port != 0) {
        r = r && saddr.sin_port == port;
    }
    return r;
}

unsigned char address::operator[](const int octet) {
    if (octet < 0 || octet > 3) {
        throw std::range_error("cs: net: octet out of range for address");
    }
    return static_cast<unsigned char>(addr >> (24 - 8 * octet));
}

secure_context::secure_context() : ctx(nullptr) {
}

secure_context::~secure_context() {
    lock_guard guard(lock);
    if (ctx != nullptr) {
        SSL_CTX_free(ctx);
        ctx = nullptr;
    }
}

bool secure_context::is_open() {
    lock_guard guard(lock);
    return ctx != nullptr;
}

bool secure_context::is_closed() {
    lock_guard guard(lock);
    return ctx == nullptr;
}

void secure_context::check() {
    lock_guard guard(lock);
    check_unprotected();
}

void secure_context::open(const protocol_type protocol_) {
    lock_guard guard(lock);
    if (secure_trace) {
        std::cout << "secure: open: protocol=" << protocol_
                  << std::endl << std::flush;
    }
    if (ctx != nullptr) {
        throw std::runtime_error("cs: net: secure: already open");
    }
    const SSL_METHOD* method = nullptr;
    if (protocol_ == "TLS") {
        method = TLS_method();
    } else if (protocol_ == "SSL") {
        method = SSLv23_method();
    } else if (protocol_ == "DTLS") {
        method = DTLS_method();
    } else {
        throw std::invalid_argument(
            "cs: net: secure: invalid protocol: " + protocol_);
    }
    ctx = SSL_CTX_new(method);
    if (ctx == nullptr) {
        get_error_string();
        throw std::runtime_error(
            std::string("cs: net: secure: failed to create context: ") +
            error_str);
    }
    protocol = protocol_;
    if (secure_trace) {
        std::cout << "secure: open: ctx=" << ctx
                  << std::endl << std::flush;
    }
}

void secure_context::close() {
    lock_guard guard(lock);
    if (secure_trace) {
        std::cout << "secure: close: ctx=" << ctx
                  << std::endl << std::flush;
    }
    check_unprotected();
    SSL_CTX_free(ctx);
    ctx = nullptr;
}

void secure_context::use_cert(
    const std::filesystem::path& cert, const file_type& type) {
    lock_guard guard(lock);
    if (secure_trace) {
        std::cout << "secure: cert: cart=" << cert << " type=" << type
                  << std::endl << std::flush;
    }
    check_unprotected();
    auto cert_str = cert.string();
    auto cert_type = get_file_type(type);
    auto r =
        SSL_CTX_use_certificate_file(ctx, cert_str.c_str(), cert_type);
    if (r != 1) {
        get_error_string();
        throw std::runtime_error(
            std::string("cs: net: secure: error loading cert: ") + error_str);
    }
}

void secure_context::use_private_key(
    const std::filesystem::path& key, const file_type& type) {
    lock_guard guard(lock);
    if (secure_trace) {
        std::cout << "secure: key: key=" << key << " type=" << type
                  << std::endl << std::flush;
    }
    auto key_str = key.string();
    auto key_type = get_file_type(type);
    auto r = SSL_CTX_use_PrivateKey_file(ctx, key_str.c_str(), key_type);
    if (r != 1) {
        get_error_string();
        throw std::runtime_error(
            std::string("cs: net: secure: error loading private key: ") +
            error_str);
    }
}

ssl_ptr secure_context::ssl_new(int fd) {
    lock_guard guard(lock);
    check_unprotected();
    ssl_ptr ssl = ::SSL_new(ctx);
    if (ssl == nullptr) {
        get_error_string();
        throw std::runtime_error(
            std::string("cs: net: secure: new ssl: ") + error_str);
    }
    auto r = ::SSL_set_fd(ssl, fd);
    if (r == 0) {
        get_error_string();
        SSL_free(ssl);
        throw std::runtime_error(
            std::string("cs: net: secure: ssl set fd: ") + error_str);
    }
    return ssl;
}

void secure_context::ssl_delete(ssl_ptr ssl) {
    lock_guard guard(lock);
    check_unprotected();
    SSL_free(ssl);
}

void secure_context::ssl_accept(ssl_ptr ssl) {
    lock_guard guard(lock);
    check_unprotected();
    if (secure_trace) {
        std::cout << "secure: accept: ctx=" << ctx
                  << std::endl << std::flush;
    }
    mode unused_mode;
    error_handler(ssl, ::SSL_accept(ssl), "accept", unused_mode);
}

void secure_context::ssl_connect(ssl_ptr ssl) {
    lock_guard guard(lock);
    check_unprotected();
    if (secure_trace) {
        std::cout << "secure: connect: ctx=" << ctx
                  << std::endl << std::flush;
    }
    mode unused_mode;
    error_handler(ssl, ::SSL_connect(ssl), "connect", unused_mode);
}

ssize_t secure_context::read(
    ssl_ptr ssl, void* buf, const size_t len, mode& out_mode) {
    lock_guard guard(lock);
    check_unprotected();
    if (secure_trace) {
        std::cout << "secure: read: ctx=" << ctx << " length=" << len
                  << std::endl << std::flush;
    }
    int int_len = len > INT_MAX ? INT_MAX : static_cast<int>(len);
    auto r = error_handler(
        ssl, ::SSL_read(ssl, buf, int_len), "read", out_mode);
    return static_cast<ssize_t>(r);
}

ssize_t secure_context::write(
    ssl_ptr ssl, const void* buf, const size_t len, mode& out_mode) {
    lock_guard guard(lock);
    check_unprotected();
    if (secure_trace) {
        std::cout << "secure: write: ctx=" << ctx << " length=" << len
                  << std::endl << std::flush;
    }
    auto w = error_handler(
        ssl, ::SSL_write(ssl, buf, os_size_t_int(len)), "write", out_mode);
    return static_cast<ssize_t>(w);
}

void secure_context::check_unprotected() const {
    if (ctx == nullptr) {
        throw std::runtime_error("cs: net: secure: not open");
    }
}

int secure_context::error_handler(
    ssl_ptr ssl, int ret_value, const char* text, mode& out_mode) {
    if (ret_value <= 0) {
        const auto ec = SSL_get_error(ssl, ret_value);
        switch (ec) {
            case SSL_ERROR_NONE:
                break;
            case SSL_ERROR_ZERO_RETURN:
                ret_value = 0;
                break;
            case SSL_ERROR_SSL: /* not recoverable */
                errno = EPIPE;
                ret_value = -1;
                break;
            case SSL_ERROR_WANT_READ:
                out_mode = mode::rd;
                errno = EAGAIN;
                ret_value = -1;
                break;
            case SSL_ERROR_WANT_WRITE:
                out_mode = mode::wr;
                errno = EAGAIN;
                ret_value = -1;
                break;
            case SSL_ERROR_WANT_CONNECT:
            case SSL_ERROR_WANT_ACCEPT:
            case SSL_ERROR_WANT_X509_LOOKUP:
                out_mode = mode::rdwr;
                errno = EAGAIN;
                ret_value = -1;
                break;
            case SSL_ERROR_SYSCALL:
                if (::ERR_peek_error() == 0) {
                    int err = os_errno();
                    if (ret_value == 0 || err == 0 || os_is_epipe(err)) {
                        ret_value = 0;
                        break;
                    }
                }
                errno = EPIPE;
                ret_value = -1;
                break;
            default:
                get_error_string();
                throw std::runtime_error(
                    std::string("cs: net: secure: ") + text +
                    ": " + error_str);
        }
    }
    return ret_value;
}

int secure_context::get_file_type(const file_type& type) {
    if (type == "PEM") {
        return SSL_FILETYPE_PEM;
    } else if (type == "ASN1") {
        return SSL_FILETYPE_ASN1;
    }
    throw std::invalid_argument(
        "cs: net: secure: invalid file type: " + type);
}

bool secure_context::get_error_string() {
    const auto ec = ERR_get_error();
    if (ec != 0) {
        ERR_error_string_n(ec, error_str, sizeof(error_str));
    }
    ERR_clear_error();
    return ec != 0;
}

secure make_secure() {
    if (secure_trace) {
        std::cout << "secure: make"
                  << std::endl << std::flush;
    }
    return std::make_shared<secure_context>();
}

ssl_handle::ssl_handle(secure ctx_) : ssl(nullptr), ctx(ctx_) {
}

ssl_handle::ssl_handle() : ssl(nullptr) {
}

ssl_handle::~ssl_handle() {
    close();
}

bool ssl_handle::has_context() const {
    return ctx && ctx->is_open();
}

bool ssl_handle::is_secure() const {
    return ssl != nullptr;
}

void ssl_handle::check() const {
    if (!ctx || ctx->is_closed()) {
        throw std::runtime_error("cs: net: ssl: secure context is closed");
    }
    if (!is_secure()) {
        throw std::runtime_error("cs: net: ssl: not open");
    }
}

void ssl_handle::reset() {
    ssl = nullptr;
    ctx.reset();
}

void ssl_handle::open(int fd) {
    if (secure_trace) {
        std::cout << "secure: ssl: open: ctx=" << ctx << " fd=" << fd
                  << std::endl << std::flush;
    }
    if (!ctx || ctx->is_closed()) {
        throw std::runtime_error("cs: net: ssl:  secure context is closed");
    }
    ssl = ctx->ssl_new(fd);
}

void ssl_handle::close() {
    if (is_secure()) {
        if (secure_trace) {
            std::cout << "secure: ssl: close: ctx=" << ctx
                      << std::endl << std::flush;
        }
        ctx->ssl_delete(ssl);
        ssl = nullptr;
    }
}

void ssl_handle::accept() {
    if (is_secure()) {
        if ( secure_trace) {
            std::cout << "secure: ssl: accept: ctx=" << ctx
                      << std::endl << std::flush;
        }
        ctx->ssl_accept(ssl);
    }
}

void ssl_handle::connect() {
    if (is_secure()) {
        if (secure_trace) {
            std::cout << "secure: ssl: connect: ctx=" << ctx
                      << std::endl << std::flush;
        }
        ctx->ssl_connect(ssl);
    }
}

ssize_t ssl_handle::read(void* buf, const size_t len, mode& out_mode) {
    check();
    if (secure_trace) {
        std::cout << "secure: ssl: read: ctx=" << ctx << " length=" << len
                  << std::endl << std::flush;
    }
    return ctx->read(ssl, buf, len, out_mode);
}

ssize_t ssl_handle::write(const void* buf, const size_t len, mode& out_mode) {
    check();
    if (secure_trace) {
        std::cout << "secure: ssl: write: ctx=" << ctx << " length=" << len
                  << std::endl << std::flush;
    }
    return ctx->write(ssl, buf, len, out_mode);
}

ssl_handle& ssl_handle::operator=(const ssl_handle& from) {
    ssl = from.ssl;
    ctx = from.ctx;
    return *this;
}

socket::socket(const std::string& label_, secure ctx)
    : label(label_), connection(local), type(none), timeout(0),
      wait(std::make_shared<net_waiter>()), ssl(ctx), trace(false) {
}

socket::socket(const std::string& label_, const int fd_, secure ctx)
    : label(label_), connection(local), type(none), timeout(0),
      wait(std::make_shared<net_waiter>()), ssl(ctx), trace(false) {
    attach(fd_);
}

socket::socket()
    : connection(local), type(none), timeout(0),
      wait(std::make_shared<net_waiter>()), trace(false) {
}

socket::~socket() {
    try {
        close();
    } catch (...) {
        /* suppress */
    }
}

void socket::set(const std::string& label_) {
    lock_guard guard(lock);
    if (is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: set: socket is open");
    }
    label = label_;
}

void socket::set(secure ctx_) {
    lock_guard guard(lock);
    if (is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: set: socket is open");
    }
    ssl = ctx_;
}

void socket::open(connections connection_, types type_) {
    lock_guard guard(lock);
    if (label.empty()) {
        throw std::runtime_error("cs: net: socket: open: no label set");
    }
    if (is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: open: already open");
    }
    if (ssl.has_context() && type_ == types::udp) {
        throw std::runtime_error(
            "cs: net: socket: open: secured socket is type udp");
    }
    int s_domain;
    switch (connection_) {
#if !CS_NET_WINDOWS
        case connections::local:
            s_domain = PF_LOCAL;
            break;
        case connections::route:
            s_domain = PF_ROUTE;
            break;
#endif /* CS_NET_WINDOWS */
        case connections::inet:
            s_domain = PF_INET;
            break;
        case connections::inet6:
            s_domain = PF_INET6;
            break;
        default:
            throw std::invalid_argument(
                "cs: net: socket: open: invalid connection");
    }
    int s_type;
    switch (type_) {
        case types::tcp:
            s_type = SOCK_STREAM;
            break;
        case types::udp:
            s_type = SOCK_DGRAM;
            break;
        case types::raw:
            s_type = SOCK_RAW;
            break;
        default:
            throw std::invalid_argument(
                "cs: net: socket: open: invalid type");
    }

    int fd_ = -1;
#if CS_NET_WINDOWS
    SOCKET sock = ::socket(s_domain, s_type, 0);
    if (sock != INVALID_SOCKET) {
        fd_ = static_cast<int>(sock);
    }
#else /* CS_NET_WINDOWS */
    fd_ = ::socket(s_domain, s_type, 0);
#endif /* CS_NET_WINDOWS */
    if (fd_ < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: open: error: ") +
            os_strerror(os_errno()));
    }
    if (socket_trace && trace) {
        std::cout << "socket: open: " << label << " fd=" << fd_
                  << (char*)(ssl.is_secure() ? " secure" : "")
                  << std::endl << std::flush;
    }
    connection = connection_;
    type = type_;
    wait->open(fd_);
    if (ssl.has_context()) {
        ssl.open(fd_);
    }
}

void socket::close() {
    lock_guard guard(lock);
    if (socket_trace && trace) {
        std::cout << "socket: close: " << label << " fd=" << wait->fd
                  << " is_open=" << is_open_unprotected()
                  << std::endl << std::flush;
    }
    if (is_open_unprotected()) {
        if (socket_trace && trace) {
            std::cout << "socket: close: " << label << " fd=" << wait->fd
                      << (char*)(ssl.is_secure() ? " secure" : "")
                      << std::endl << std::flush;
        }
        int fd = wait->fd.load();
        wait->close();
        if (fd >= 0) {
#if CS_NET_WINDOWS
            ::shutdown(os_fd(fd), SD_BOTH);
            closesocket(os_fd(fd));
#else /* CS_NET_WINDOWS */
            ::shutdown(fd, SHUT_RDWR);
            ::close(fd);
#endif /* CS_NET_WINDOWS */
        }
        lock_guard tx_guard(tx_lock);
        lock_guard rx_guard(rx_lock);
        ssl.close();
    }
}

void socket::attach(const int fd_) {
    lock_guard guard(lock);
    if (is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: attach: already attached");
    }
    if (socket_trace && trace) {
        std::cout << "socket: attach: " << label << " fd=" << fd_
                  << (char*)(ssl.is_secure() ? " secure" : "")
                  << std::endl << std::flush;
    }
    wait->open(fd_);
    if (ssl.has_context()) {
        ssl.open(fd_);
        ssl.accept();
    }
    socklen_t saddr_len = sizeof(struct sockaddr_in);
    struct sockaddr_in saddr = {};
    auto r =
        ::getpeername(os_fd(wait->fd), (struct sockaddr*) &saddr, &saddr_len);
    if (r == 0) {
        remote_addr = saddr;
    }
    saddr_len = sizeof(struct sockaddr_in);
    saddr = {};
    r = ::getsockname(os_fd(wait->fd), (struct sockaddr*) &saddr, &saddr_len);
    if (r == 0) {
        local_addr = saddr;
    }
}

int socket::detach() {
    lock_guard guard(lock);
    int this_fd = wait->fd;
    if (socket_trace && trace) {
        std::cout << "socket: detach: " << label << " fd=" << wait->fd
                  << (char*)(ssl.is_secure() ? " secure" : "")
                  << std::endl << std::flush;
    }
    wait->close();
    ssl.close();
    return this_fd;
}

void socket::wake() {
    lock_guard guard(lock);
    wait->wake();
}

bool socket::is_open() {
    lock_guard guard(lock);
    return is_open_unprotected();
}

bool socket::is_closed() {
    lock_guard guard(lock);
    return !is_open_unprotected();
}

bool socket::has_secure_context() {
    lock_guard guard(lock);
    return ssl.has_context();
}

bool socket::is_secure() {
    lock_guard guard(lock);
    return ssl.is_secure();
}

int socket::fd() {
    lock_guard guard(lock);
    return wait->fd;
}

ssize_t socket::read(void* buf, const size_t len, timestamp& timeout_) {
    if (socket_trace && trace) {
        std::cout << "socket: read: " << label
                  << " fd=" << wait->fd
                  << (char*)(ssl.is_secure() ? " secure" : "")
                  << " length=" << len
                  << " timeout=" << timeout_
                  << std::endl << std::flush;
    }
    if (len == 0) {
        throw std::runtime_error("cs: net: socket: read: invalid len of 0");
    }
    ssize_t r;
    mode wait_mode = mode::rd;
    while (true) {
        lock_guard guard(rx_lock);
        int cur_fd = wait->fd.load();
        if (cur_fd < 0) {
            errno = EBADF;
            return -1;
        }
        if (ssl.is_secure()) {
            r = ssl.read(buf, len, wait_mode);
        } else {
            r = os_read(cur_fd, buf, len);
        }
        if (socket_trace && trace) {
            std::cout << "socket: read: " << label
                      << " fd=" << wait->fd << " read=" << r
                      << (char*)(ssl.is_secure() ? " secure" : "")
                      << std::endl << std::flush;
        }
        if (r == 0) {
            break;
        } else if (r < 0) {
            int err = os_errno();
            if (socket_trace && trace) {
                std::cout << "socket: read: " << label
                          << " fd=" << wait->fd
                          << (char*)(ssl.is_secure() ? " secure" : "")
                          << " error=" << err << ':' << os_strerror(err)
                          << ' ' << (char*)(os_is_eintr(err) ? "is_eintr" : "")
                          << ' ' << (char*)(os_is_epipe(err) ? "is_epipe" : "")
                          << std::endl << std::flush;
            }
            if (os_is_eintr(err)) {
                continue;
            } else if (wait->nonblocking && os_is_eagain(err)) {
                auto woken =
                    wait->wait(
                        ssl.is_secure() ? wait_mode : mode::rd, timeout_);
                if (woken) {
                    continue;
                }
                err = os_errno();
                if (os_is_eintr(err)) {
                    return -1;
                }
            }
            if (os_is_epipe(err)) {
                r = 0;
            } else {
                r = -1;
            }
        }
        break;
    }
    return r;
}

ssize_t socket::write(const void* buf, const size_t len, timestamp& timeout_) {
    if (socket_trace && trace) {
        std::cout << "socket: write: " << label
                  << " fd=" << wait->fd
                  << (char*)(ssl.is_secure() ? " secure" : "")
                  << " length=" << len
                  << " timeout=" << timeout_
                  << std::endl << std::flush;
    }
    ssize_t written = 0;
    mode wait_mode = mode::wr;
    const uint8_t* out = reinterpret_cast<const uint8_t*>(buf);
    while (true) {
        lock_guard guard(tx_lock);
        int cur_fd = wait->fd.load();
        if (cur_fd < 0) {
            errno = EBADF;
            return -1;
        }
        ssize_t w;
        if (ssl.is_secure()) {
            w = ssl.write(out, len - written, wait_mode);
        } else {
            w = os_write(cur_fd, out, len - written);
        }
        if (socket_trace && trace) {
            std::cout << "socket: write: " << label
                      << " fd=" << wait->fd << " len=" << len
                      << " write=" << w << " written=" << written
                      << " remaining=" << len - written - w
                      << (char*)(ssl.is_secure() ? " secure" : "")
                      << std::endl << std::flush;
        }
        if (w == 0) {
            break;
        } else if (w > 0) {
            out += w;
            written += w;
            if (written >= static_cast<ssize_t>(len)) {
                break;
            }
            if (wait->nonblocking) {
                if (!wait->wait(mode::wr, timeout_)) {
                    /* timeout, return what ever was written */
                    break;
                }
            } else {
                break;
            }
        } else {
            int err = os_errno();
            if (os_is_eintr(err)) {
                continue;
            } else if (wait->nonblocking && os_is_eagain(err)) {
                auto woken =
                    wait->wait(
                        ssl.is_secure() ? wait_mode : mode::wr, timeout_);
                if (woken) {
                    continue;
                }
                err = os_errno();
                if (os_is_eintr(err)) {
                    return -1;
                }
            }
            if (os_is_epipe(err)) {
                written = 0;
            } else {
                written = -1;
            }
        }
        break;
    }
    return written;
}

ssize_t socket::read(
    address& from, void* buf, const size_t len, timestamp& timeout_) {
    if (socket_trace && trace) {
        std::cout << "socket: read: udp: " << label
                  << " fd=" << wait->fd
                  << " timeout=" << timeout_
                  << std::endl << std::flush;
    }
    ssize_t r;
    while (true) {
        lock_guard guard(rx_lock);
        int cur_fd = wait->fd.load();
        if (cur_fd < 0) {
            errno = EBADF;
            r = -1;
            break;
        }
        struct sockaddr_in from_in = {};
        socklen_t from_in_len = sizeof(struct sockaddr_in);
        r = ::recvfrom(
            os_fd(cur_fd), os_in(buf), os_size_t_int(len), 0,
            (sockaddr*) &from_in, &from_in_len);
        if (r == 0) {
            if (socket_trace && trace) {
                std::cout << "socket: read: " << label
                          << " fd=" << wait->fd
                          << " r=" << r
                          << std::endl << std::flush;
            }
            break;
        } else if (r < 0) {
            int err = os_errno();
            if (socket_trace && trace) {
                std::cout << "socket: read: " << label
                          << " fd=" << wait->fd
                          << " nonblocking=" << wait->nonblocking
                          << " error=" << err << ':' << os_strerror(err)
                          << std::endl << std::flush;
            }
            bool closed = is_closed();
            if (closed) {
                /* fall through to the closed-connection case below */
            } else if (os_is_eintr(err)) {
                continue;
            } else if (wait->nonblocking && os_is_eagain(err)) {
                if (wait->wait(mode::rd, timeout_)) {
                    continue;
                }
            }
            if (closed || os_is_epipe(err)) {
                r = 0;
            } else {
                r = -1;
            }
        }
        if (socket_trace && trace) {
            std::cout << "socket: read: " << label
                      << " fd=" << wait->fd
                      << " r=" << r
                      << std::endl << std::flush;
        }
        from = from_in;
        break;
    }
    return r;
}

ssize_t socket::write(
    const address& to, const void* buf, const size_t len, timestamp& timeout_) {
    if (socket_trace && trace) {
        std::cout << "socket: write: udp: " << label
                  << " fd=" << wait->fd
                  << " to=" << to.get()
                  << " timeout=" << timeout_
                  << std::endl << std::flush;
    }
    ssize_t w;
    while (true) {
        struct sockaddr_in to_in = to;
        lock_guard guard(tx_lock);
        int cur_fd = wait->fd.load();
        if (cur_fd < 0) {
            errno = EBADF;
            w = -1;
            break;
        }
        w = ::sendto(
            os_fd(cur_fd), os_out(buf), os_size_t_int(len), 0,
            (struct sockaddr*) &to_in, sizeof(to_in));
        if (w < 0) {
            int err = os_errno();
            if (socket_trace && trace) {
                std::cout << "socket: write: " << label
                          << " fd=" << wait->fd
                          << " error=" << err << ':' << os_strerror(err)
                          << std::endl << std::flush;
            }
            if (os_is_eintr(err)) {
                continue;
            } else if (wait->nonblocking && os_is_eagain(err)) {
                if (wait->wait(mode::wr, timeout_)) {
                    continue;
                }
            }
            if (os_is_epipe(err)) {
                w = 0;
            } else {
                w = -1;
                break;
            }
        }
        break;
    }
    return w;
}

int socket::accept(address& client) {
    if (socket_trace && trace) {
        std::cout << "socket: accept: " << label
                  << " fd=" << wait->fd
                  << (char*)(is_secure() ? " secure" : "")
                  << std::endl << std::flush;
    }
    struct sockaddr_in saddr = {};
    int accept_fd = -1;
    while (true) {
        socklen_t saddr_len = sizeof(struct sockaddr_in);
        lock_guard guard(rx_lock);
        int cur_fd = wait->fd.load();
        if (cur_fd < 0) {
            accept_fd = -1;
            break;
        }
#if CS_NET_WINDOWS
        SOCKET sock = ::accept(
            os_fd(cur_fd), (struct sockaddr*) &saddr, &saddr_len);
        if (sock != INVALID_SOCKET) {
            accept_fd = static_cast<int>(sock);
        }
#else /* CS_NET_WINDOWS */
        accept_fd = ::accept(
            os_fd(cur_fd), (struct sockaddr*) &saddr, &saddr_len);
#endif /* CS_NET_WINDOWS */
        if (accept_fd < 0) {
            int err = os_errno();
            if (os_is_eintr(err)) {
                continue;
            } else if (os_is_ewouldblock(err)) {
                if (wait->wait(mode::rd, timeout)) {
                    continue;
                }
                if (os_is_epipe(err)) {
                    accept_fd = 0;
                }
            }
            if (accept_fd < 0) {
                throw std::runtime_error(
                    std::string("cs: net: accept: error: ") +
                    label + ": " + os_strerror(errno));
            }
        }
        break;
    }
    if (accept_fd >= 0) {
        client = saddr;
    }
    if (socket_trace && trace) {
        std::cout << "socket: accept: " << label
                  << " fd=" << wait->fd
                  << " client-fd=" << accept_fd
                  << (char*)(is_secure() ? "secure" : "")
                  << " address=" << client.get()
                  << std::endl << std::flush;
    }
    return accept_fd;
}

void socket::connect(const address& addr) {
    if (socket_trace && trace) {
        std::cout << "socket: connect: " << label
                  << " fd=" << wait->fd
                  << (char*)(is_secure() ? "secure" : "")
                  << " addr=" << addr.get()
                  << std::endl << std::flush;
    }
    while (true) {
        if (is_closed()) {
            throw std::runtime_error("cs: net: socket: connect: is closed");
        }
        lock_guard guard(rx_lock);
        constexpr socklen_t saddr_len = sizeof(struct sockaddr_in);
        struct sockaddr_in saddr = addr;
        auto r =
            ::connect(os_fd(wait->fd), (struct sockaddr*) &saddr, saddr_len);
        if (r < 0) {
            int err = os_errno();
             if (os_is_eisconn(err)) {
                break;
            } else if (os_is_eintr(err)) {
                continue;
            } else if (os_is_ealready(err) || os_is_eagain(err)) {
                if (wait->wait(mode::rdwr, timeout)) {
                    break;
                }
            }
            throw std::runtime_error(
                std::string("cs: net: connect: error: ") +
                label + ": " + os_strerror(err));
        }
        break;
    }
    if (ssl.is_secure()) {
        ssl.connect();
    }
    socklen_t saddr_len = sizeof(struct sockaddr_in);
    struct sockaddr_in saddr = {};
    auto r =
        ::getpeername(os_fd(wait->fd), (struct sockaddr*) &saddr, &saddr_len);
    if (r == 0) {
        remote_addr = saddr;
    }
    saddr_len = sizeof(struct sockaddr_in);
    saddr = {};
    r = ::getsockname(os_fd(wait->fd), (struct sockaddr*) &saddr, &saddr_len);
    if (r == 0) {
        local_addr = saddr;
    }
}

void socket::bind(const address addr) {
    if (socket_trace && trace) {
        std::cout << "socket: bind: " << label
                  << " fd=" << wait->fd
                  << (char*)(is_secure() ? "secure" : "")
                  << " addr=" << addr.get()
                  << std::endl << std::flush;
    }
    while (true) {
        if (is_closed()) {
            throw std::runtime_error("cs: net: socket: bind: is closed");
        }
        lock_guard guard(rx_lock);
        constexpr socklen_t saddr_len = sizeof(struct sockaddr_in);
        struct sockaddr_in saddr = addr;
        int r =
            ::bind(os_fd(wait->fd), (struct sockaddr*) &saddr, saddr_len);
        if (r < 0) {
            int err = os_errno();
            if (os_is_eintr(err)) {
                continue;
            } else if (os_is_eagain(err)) {
                if (wait->wait(mode::rd, timeout)) {
                    continue;
                }
            }
            throw std::runtime_error(
                std::string("cs: net: bind: error: ") +
                label + ": " + os_strerror(errno));
        }
        break;
    }
    local_addr = addr;
}

void socket::listen(const int backlog) {
    if (socket_trace && trace) {
        std::cout << "socket: listen: " << label
                  << " fd=" << wait->fd
                  << " backlog=" << backlog
                  << std::endl << std::flush;
    }
    while (true) {
        if (is_closed()) {
            throw std::runtime_error("cs: net: socket: listen: is closed");
        }
        lock_guard guard(rx_lock);
        int r = ::listen(os_fd(wait->fd), backlog);
        if (r < 0) {
            int err = os_errno();
            if (os_is_eintr(err)) {
                continue;
            } else if (os_is_ewouldblock(err)) {
                if (wait->wait(mode::rd, timeout)) {
                    continue;
                }
            }
            throw std::runtime_error(
                std::string("cs: net: bind: error: ") +
                label + ": " + os_strerror(errno));
        }
        break;
    }
}

void socket::shutdown(const mode how) {
    int shut = 0;
    switch (how) {
        case mode::rd:
#if defined(_WIN64) || defined(_WIN32)
            shut = SD_RECEIVE;
#else
            shut = SHUT_RD;
#endif
            break;
        case mode::wr:
#if defined(_WIN64) || defined(_WIN32)
            shut = SD_SEND;
#else
            shut = SHUT_WR;
#endif
            break;
        case mode::rdwr:
#if defined(_WIN64) || defined(_WIN32)
            shut = SD_BOTH;
#else
            shut = SHUT_RDWR;
#endif
            break;
        default:
            throw std::invalid_argument(
                std::string("cs: net: socket: shutdown: invalid arg: ") +
                std::to_string(int(how)));
    }
    lock_guard guard(lock);
    if (socket_trace && trace) {
        std::cout << "socket: shutdown: " << label
                  << " fd=" << wait->fd
                  << (char*)(ssl.is_secure() ? "secure" : "")
                  << " how=" << int(how) << " (" << shut << ')'
                  << std::endl << std::flush;
    }
    if (!is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: shutdown: is closed");
    }
    auto r = ::shutdown(os_fd(wait->fd), shut);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: shutdown: error: ") +
            label + ": " + os_strerror(os_errno()));
    }
}

void socket::set_option(options option, bool state) {
    int sopt = 0;
    switch (option) {
        case so_debug:
            sopt = SO_DEBUG;
            break;
        case so_acceptconn:
            sopt = SO_ACCEPTCONN;
            break;
        case so_reuseaddr:
            sopt = SO_REUSEADDR;
            break;
#if defined(SO_REUSEPORT)
        case so_reuseport:
            sopt = SO_REUSEPORT;
            break;
#endif /* SO_REUSEPORT */
        case so_keepalive:
            sopt = SO_KEEPALIVE;
            break;
        case so_dontroute:
            sopt = SO_DONTROUTE;
            break;
        case so_broadcast:
            sopt = SO_BROADCAST;
            break;
        case so_linger:
            sopt = SO_LINGER;
            break;
        case so_oobinline:
            sopt = SO_OOBINLINE;
            break;
#if defined(SO_NOSIGPIPE)
        case so_nosigpipe:
            sopt = SO_NOSIGPIPE;
            break;
#endif /* SO_NOSIGPIPE */
#if defined(SO_TIMESTAMP)
        case so_timestamp:
            sopt = SO_TIMESTAMP;
            break;
#endif /* SO_TIMESTAMP */
#if defined(SO_BINTIME)
        case so_bintime:
            sopt = SO_BINTIME;
            break;
#endif /* SO_BINTIME */
        default:
            throw std::invalid_argument(
                std::string("cs: net: socket: set-option: bool: invalid arg: ") +
                std::to_string(option));
    }
    lock_guard guard(lock);
    if (socket_trace && trace) {
        std::cout << "socket: set-option: " << label
                  << " fd=" << wait->fd
                  << (char*)(ssl.is_secure() ? "secure" : "")
                  << " option=" << int(option) << " (" << sopt << ')'
                  << " state=" << state
                  << std::endl << std::flush;
    }
    if (!is_open_unprotected()) {
        throw std::runtime_error(
            "cs: net: socket: set-option: bool: is closed");
    }
#if CS_NET_WINDOWS
    BOOL value = state ? TRUE : FALSE;
#else /* CS_NET_WINDOWS */
    int value = state ? 1 : 0;
#endif /* CS_NET_WINDOWS */
    auto r =
        ::setsockopt(
            os_fd(wait->fd), SOL_SOCKET, sopt,
            reinterpret_cast<const char*>(&value), sizeof(value));
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: set-option: bool: error: ") +
            os_strerror(os_errno()));
    }
}

void socket::set_option(options option, const int value) {
    int sopt = 0;
    void* opt_data = nullptr;
    socklen_t opt_len = 0;
    int opt_int;
#if CS_NET_WINDOWS
    DWORD opt_timeout_ms = 0;
#else /* CS_NET_WINDOWS */
    struct timeval opt_tv;
#endif /* CS_NET_WINDOWS */
    switch (option) {
        case so_sndbuf:
            sopt = SO_SNDBUF;
            opt_int = value;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        case so_rcvbuf:
            sopt = SO_RCVBUF;
            opt_int = value;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        case so_sndlowat:
            sopt = SO_SNDLOWAT;
            opt_int = value;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
#if !CS_NET_WINDOWS
        case so_rcvlowat:
            sopt = SO_RCVLOWAT;
            opt_int = value;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
#endif /* CS_NET_WINDOWS */
        case so_sndtimeo:
            sopt = SO_SNDTIMEO;
#if CS_NET_WINDOWS
            opt_timeout_ms = static_cast<DWORD>(value / 1000);
            opt_data = &opt_timeout_ms;
            opt_len = sizeof(opt_timeout_ms);
#else /* CS_NET_WINDOWS */
            opt_tv.tv_sec = value / 1000000;
            opt_tv.tv_usec = value % 1000000;
            opt_data = &opt_tv;
            opt_len = sizeof(opt_tv);
#endif /* CS_NET_WINDOWS */
            break;
        case so_rcvtimeo:
            sopt = SO_RCVTIMEO;
#if CS_NET_WINDOWS
            opt_timeout_ms = static_cast<DWORD>(value / 1000);
            opt_data = &opt_timeout_ms;
            opt_len = sizeof(opt_timeout_ms);
#else /* CS_NET_WINDOWS */
            opt_tv.tv_sec = value / 1000000;
            opt_tv.tv_usec = value % 1000000;
            opt_data = &opt_tv;
            opt_len = sizeof(opt_tv);
#endif /* CS_NET_WINDOWS */
            break;
        case so_error:
            sopt = SO_ERROR;
            break;
        case so_type:
            sopt = SO_TYPE;
            break;
        default:
            throw std::invalid_argument(
                std::string("cs: net: socket: set-option: int: invalid arg: ") +
                std::to_string(option));
    }
    lock_guard guard(lock);
    if (socket_trace && trace) {
        std::cout << "socket: set-option: " << label
                  << " fd=" << wait->fd
                  << (char*)(ssl.is_secure() ? "secure" : "")
                  << " option=" << int(option) << " (" << sopt << ')'
                  << " value=" << value
                  << std::endl << std::flush;
    }
    if (!is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: set-option: int: is closed");
    }
    auto r =
        ::setsockopt(
            os_fd(wait->fd), SOL_SOCKET, sopt,
            reinterpret_cast<const char*>(opt_data), opt_len);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: set-option: int: error: ") +
            os_strerror(os_errno()));
    }
}

void socket::set_option(tcp_options option, bool state) {
    int opt = 0;
    switch (option) {
        case tcp_nodelay:
            opt = TCP_NODELAY;
            break;
        case tcp_nopush:
#if defined(TCP_NOPUSH)
            opt = TCP_NOPUSH;
#elif defined(TCP_CORK)
            opt = TCP_CORK;
#else
            throw std::runtime_error(
                "cs: net: socket: set-option: tcp_nopush not supported on platform");
#endif
            break;
        default:
            throw std::invalid_argument(
                "cs: net: socket: set-option: tcp_options bool: invalid arg: " +
                std::to_string(option));
    }

    lock_guard guard(lock);
    if (socket_trace && trace) {
        std::cout << "socket: set-option: tcp: " << label
                  << " fd=" << wait->fd
                  << " option=" << int(option) << " (" << opt << ')'
                  << " state=" << state
                  << std::endl << std::flush;
    }
    if (!is_open_unprotected()) {
        throw std::runtime_error(
            "cs: net: socket: set-option: tcp_options bool: is closed");
    }

#if CS_NET_WINDOWS
    BOOL value = state ? TRUE : FALSE;
#else /* CS_NET_WINDOWS */
    int value = state ? 1 : 0;
#endif /* CS_NET_WINDOWS */

    auto r = ::setsockopt(
        os_fd(wait->fd), IPPROTO_TCP, opt,
        reinterpret_cast<const char*>(&value), sizeof(value));
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: set-option: tcp_options bool: error: ") +
            os_strerror(os_errno()));
    }
}

void socket::set_option(tcp_options option, const int value) {
    int opt = 0;
    switch (option) {
        case tcp_maxseg:
            opt = TCP_MAXSEG;
            break;
        case tcp_keepidle:
#if CS_NET_WINDOWS
            opt = TCP_KEEPALIVE;
#else
            opt = TCP_KEEPIDLE;
#endif
            break;
        case tcp_keepintvl:
            opt = TCP_KEEPINTVL;
            break;
        case tcp_keepcnt:
            opt = TCP_KEEPCNT;
            break;
        default:
            throw std::invalid_argument(
                "cs: net: socket: set-option: tcp_options int: invalid arg: " +
                std::to_string(option));
    }

    lock_guard guard(lock);
    if (socket_trace && trace) {
        std::cout << "socket: set-option: tcp: " << label
                  << " fd=" << wait->fd
                  << " option=" << int(option) << " (" << opt << ')'
                  << " value=" << value
                  << std::endl << std::flush;
    }
    if (!is_open_unprotected()) {
        throw std::runtime_error(
            "cs: net: socket: set-option: tcp_options int: is closed");
    }

    int opt_int = value;
    auto r = ::setsockopt(
        os_fd(wait->fd), IPPROTO_TCP, opt,
        reinterpret_cast<const char*>(&opt_int), sizeof(opt_int));
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: set-option: tcp_options int: error: ") +
            os_strerror(os_errno()));
    }
}

void socket::set_linger(bool state, int seconds) {
    lock_guard guard(lock);
    if (socket_trace && trace) {
        std::cout << "socket: set-linger: " << label
                  << " fd=" << wait->fd
                      << (char*)(ssl.is_secure() ? "secure" : "")
                  << " seconds=" << seconds
                  << std::endl << std::flush;
    }
    if (!is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: set-linger: is closed");
    }
    struct linger l;
    l.l_onoff = state ? 1 : 0;
    l.l_linger = static_cast<decltype(l.l_linger)>(seconds);
    auto r =
        ::setsockopt(
            os_fd(wait->fd), SOL_SOCKET, SO_LINGER,
            reinterpret_cast<const char*>(&l), sizeof(l));
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: set-linger: error: ") +
            os_strerror(os_errno()));
    }
}

void socket::get_option(options option, bool& state) {
    int sopt = 0;
    switch (option) {
        case so_debug:
            sopt = SO_DEBUG;
            break;
        case so_acceptconn:
            sopt = SO_ACCEPTCONN;
            break;
        case so_reuseaddr:
            sopt = SO_REUSEADDR;
            break;
#if defined(SO_REUSEPORT)
        case so_reuseport:
            sopt = SO_REUSEPORT;
            break;
#endif /* SO_REUSEPORT */
        case so_keepalive:
            sopt = SO_KEEPALIVE;
            break;
        case so_dontroute:
            sopt = SO_DONTROUTE;
            break;
        case so_broadcast:
            sopt = SO_BROADCAST;
            break;
        case so_linger:
            sopt = SO_LINGER;
            break;
        case so_oobinline:
            sopt = SO_OOBINLINE;
            break;
#if defined(SO_NOSIGPIPE)
        case so_nosigpipe:
            sopt = SO_NOSIGPIPE;
            break;
#endif /* SO_NOSIGPIPE */
#if defined(SO_TIMESTAMP)
        case so_timestamp:
            sopt = SO_TIMESTAMP;
            break;
#endif /* SO_TIMESTAMP */
#if defined(SO_BINTIME)
        case so_bintime:
            sopt = SO_BINTIME;
            break;
#endif /* SO_BINTIME */
        default:
            throw std::invalid_argument(
                std::string("cs: net: socket: get-option: bool: invalid arg: ") +
                std::to_string(option));
    }
    lock_guard guard(lock);
    if (!is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: get-option: bool: is closed");
    }
#if CS_NET_WINDOWS
    BOOL opt_value = FALSE;
    int opt_len = sizeof(opt_value);
#else  /* CS_NET_WINDOWS */
    int opt_value = 0;
    socklen_t opt_len = sizeof(opt_value);
#endif /* CS_NET_WINDOWS */
    auto r =
        ::getsockopt(
            os_fd(wait->fd), SOL_SOCKET, sopt,
            reinterpret_cast<char*>(&opt_value), &opt_len);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: get-option: bool: error: ") +
            os_strerror(os_errno()));
    }
    state = opt_value == 1 ? true : false;
}

void socket::get_option(options option, int& value) {
    int sopt = 0;
    void* opt_data = nullptr;
    socklen_t opt_len = 0;
    int opt_int = 0;
    struct timeval opt_tv = {};
    switch (option) {
        case so_sndbuf:
            sopt = SO_SNDBUF;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        case so_rcvbuf:
            sopt = SO_RCVBUF;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        case so_sndlowat:
            sopt = SO_SNDLOWAT;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        case so_rcvlowat:
            sopt = SO_RCVLOWAT;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        case so_sndtimeo:
            sopt = SO_SNDTIMEO;
            opt_data = &opt_tv;
            opt_len = sizeof(opt_tv);
            break;
        case so_rcvtimeo:
            sopt = SO_RCVTIMEO;
            opt_data = &opt_tv;
            opt_len = sizeof(opt_tv);
            break;
        case so_error:
            sopt = SO_ERROR;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        case so_type:
            sopt = SO_TYPE;
            opt_data = &opt_int;
            opt_len = sizeof(opt_int);
            break;
        default:
            throw std::invalid_argument(
                std::string("cs: net: socket: get-option: int: invalid arg: ") +
                std::to_string(option));
    }
    lock_guard guard(lock);
    if (!is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: get-option: int: is closed");
    }
    auto r =
        ::getsockopt(
            os_fd(wait->fd), SOL_SOCKET, sopt,
            reinterpret_cast<char*>(opt_data), &opt_len);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: set-linger: error: ") +
            os_strerror(os_errno()));
    }
    switch (option) {
        case so_sndbuf:
        case so_rcvbuf:
        case so_sndlowat:
        case so_rcvlowat:
        case so_error:
        case so_type:
            value = opt_int;
            break;
        case so_sndtimeo:
        case so_rcvtimeo:
            value = opt_tv.tv_sec * 1000000 + opt_tv.tv_usec;
            break;
        default:
            break;
    }
}

void socket::get_option(tcp_options option, bool& state) {
    int opt = 0;
    switch (option) {
        case tcp_nodelay:
            opt = TCP_NODELAY;
            break;
        case tcp_nopush:
#if defined(TCP_NOPUSH)
            opt = TCP_NOPUSH;
#elif defined(TCP_CORK)
            opt = TCP_CORK;
#else
            throw std::runtime_error(
                "cs: net: socket: get-option: tcp_nopush not supported on platform");
#endif
            break;
        default:
            throw std::invalid_argument(
                "cs: net: socket: get-option: tcp_options bool: invalid arg: " +
                std::to_string(option));
    }

    lock_guard guard(lock);
    if (!is_open_unprotected()) {
        throw std::runtime_error(
            "cs: net: socket: get-option: tcp_options bool: is closed");
    }

#if CS_NET_WINDOWS
    BOOL opt_value = FALSE;
    int opt_len = sizeof(opt_value);
#else  /* CS_NET_WINDOWS */
    int opt_value = 0;
    socklen_t opt_len = sizeof(opt_value);
#endif /* CS_NET_WINDOWS */

    auto r = ::getsockopt(
        os_fd(wait->fd), IPPROTO_TCP, opt,
        reinterpret_cast<char*>(&opt_value), &opt_len);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: get-option: tcp_options bool: error: ") +
            os_strerror(os_errno()));
    }
    state = (opt_value != 0);
}

void socket::get_option(tcp_options option, int& value) {
    int opt = 0;
    switch (option) {
        case tcp_maxseg:
            opt = TCP_MAXSEG;
            break;
        case tcp_keepidle:
#if CS_NET_WINDOWS
            opt = TCP_KEEPALIVE;
#else
            opt = TCP_KEEPIDLE;
#endif
            break;
        case tcp_keepintvl:
            opt = TCP_KEEPINTVL;
            break;
        case tcp_keepcnt:
            opt = TCP_KEEPCNT;
            break;
        default:
            throw std::invalid_argument(
                "cs: net: socket: get-option: tcp_options int: invalid arg: " +
                std::to_string(option));
    }

    lock_guard guard(lock);
    if (!is_open_unprotected()) {
        throw std::runtime_error(
            "cs: net: socket: get-option: tcp_options int: is closed");
    }

    int opt_int = 0;
#if CS_NET_WINDOWS
    int opt_len = sizeof(opt_int);
#else  /* CS_NET_WINDOWS */
    socklen_t opt_len = sizeof(opt_int);
#endif /* CS_NET_WINDOWS */

    auto r = ::getsockopt(
        os_fd(wait->fd), IPPROTO_TCP, opt,
        reinterpret_cast<char*>(&opt_int), &opt_len);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: get-option: tcp_options int: error: ") +
            os_strerror(os_errno()));
    }
    value = opt_int;
}

void socket::get_linger(bool& state, int& seconds) {
    lock_guard guard(lock);
    if (!is_open_unprotected()) {
        throw std::runtime_error("cs: net: socket: get-linger: is closed");
    }
    struct linger l = {};
#if CS_NET_WINDOWS
    int len = sizeof(l);
#else /* CS_NET_WINDOWS */
    socklen_t len = sizeof(l);
#endif /* CS_NET_WINDOWS */
    auto r =
        ::getsockopt(
            os_fd(wait->fd), SOL_SOCKET, SO_LINGER,
            reinterpret_cast<char*>(&l), &len);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: socket: get-linger: error: ") +
            os_strerror(os_errno()));
    }
    state = l.l_onoff == 1 ? true : false;
    seconds = l.l_linger;
}

bool socket::is_blocking() const {
    return true;
}

bool socket::is_nonblocking() const {
    return !is_blocking();
}

bool socket::is_open_unprotected() const {
    return wait->fd != -1;
}

socket& socket::operator=(socket&& from) noexcept {
    if (this == &from) {
        return *this;
    }
    std::scoped_lock guard(lock, from.lock);
    label = from.label;
    from.label.clear();
    connection = from.connection;
    from.connection = local;
    type = from.type;
    from.type = none;
    local_addr = from.local_addr;
    from.local_addr.reset();
    remote_addr = from.remote_addr;
    from.remote_addr.reset();
    timeout = from.timeout;
    from.timeout = 0;
    wait = from.wait;
    from.wait = std::make_shared<net_waiter>();
    ssl = from.ssl;
    from.ssl.reset();
    trace = from.trace.load();
    from.trace = false;
    return *this;
}

void secure_init() {
    bool is_initialised = secure_initialised.exchange(true);
    if (!is_initialised) {
        ::OPENSSL_init_crypto(
            OPENSSL_INIT_NO_ADD_ALL_CIPHERS |
            OPENSSL_INIT_NO_ADD_ALL_DIGESTS,
            nullptr);
#if USE_OPENSSL_FIPS
        secure_fips = ::OSSL_PROVIDER_load(nullptr, "fips");
        if (secure_fips == nullptr) {
            std::cout << "cs: net: secure: failed to load FIPS provider"
                      << std::endl;
            return;
        }
        secure_base = ::OSSL_PROVIDER_load(nullptr, "base");
        if (secure_base == nullptr) {
            ::OSSL_PROVIDER_unload(secure_fips);
            std::cout << "cs: net: secure: failed to load base provider"
                      << std::endl;
            return;
        }
#endif
    }
}

address get_iface_address(const std::string& iface) {
    address ip;
#if CS_NET_WINDOWS
    ULONG buf_len = 15000;
    std::vector<uint8_t> buf(buf_len);
    auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
        GAA_FLAG_SKIP_DNS_SERVER;
    ULONG r = ::GetAdaptersAddresses(AF_INET, flags, nullptr, addrs, &buf_len);
    if (r == ERROR_BUFFER_OVERFLOW) {
        buf.resize(buf_len);
        addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        r = ::GetAdaptersAddresses(AF_INET, flags, nullptr, addrs, &buf_len);
    }
    if (r != NO_ERROR) {
        throw std::runtime_error(
            std::string("cs: net: get-iface-address: ") +
            os_strerror(static_cast<int>(r)));
    }
    for (auto* a = addrs; a != nullptr; a = a->Next) {
        std::string adapter_name =
            a->AdapterName != nullptr ? a->AdapterName : "";
        std::string friendly_name;
        if (a->FriendlyName != nullptr) {
            int len = ::WideCharToMultiByte(
                CP_UTF8, 0, a->FriendlyName, -1, nullptr, 0, nullptr, nullptr);
            if (len > 0) {
                friendly_name.resize(static_cast<size_t>(len - 1));
                ::WideCharToMultiByte(
                    CP_UTF8, 0, a->FriendlyName, -1, &friendly_name[0], len,
                    nullptr, nullptr);
            }
        }
        if (adapter_name != iface && friendly_name != iface) {
            continue;
        }
        for (auto* ua = a->FirstUnicastAddress; ua != nullptr; ua = ua->Next) {
            if (ua->Address.lpSockaddr->sa_family == AF_INET) {
                ip = ((struct sockaddr_in*) ua->Address.lpSockaddr)->sin_addr;
                break;
            }
        }
        break;
    }
#elif __FreeBSD__ || __rtems__ || __linux__
    struct ifaddrs *ifaddr;
    auto r = ::getifaddrs(&ifaddr);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: getifaddrs: ") + std::strerror(errno));
    }

    for (auto* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == nullptr) {
            continue;
        }
        if (ifa->ifa_name == iface && ifa->ifa_addr->sa_family == AF_INET) {
            ip = ((struct sockaddr_in *) ifa->ifa_addr)->sin_addr;
            break;
        }
    }

    ::freeifaddrs(ifaddr);
#else
    (void) iface;
    throw std::runtime_error("cs: net: get address: not support");
#endif
    return ip;
}

mac get_iface_mac(const std::string& iface) {
    mac maddr;
#if CS_NET_WINDOWS
    ULONG buf_len = 15000;
    std::vector<uint8_t> buf(buf_len);
    auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
        GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_SKIP_UNICAST;
    ULONG r = ::GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, addrs, &buf_len);
    if (r == ERROR_BUFFER_OVERFLOW) {
        buf.resize(buf_len);
        addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        r = ::GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, addrs, &buf_len);
    }
    if (r != NO_ERROR) {
        throw std::runtime_error(
            std::string("cs: net: iface-mac: ") +
            os_strerror(static_cast<int>(r)));
    }
    bool found = false;
    for (auto* a = addrs; a != nullptr; a = a->Next) {
        std::string adapter_name =
            a->AdapterName != nullptr ? a->AdapterName : "";
        std::string friendly_name;
        if (a->FriendlyName != nullptr) {
            int len = ::WideCharToMultiByte(
                CP_UTF8, 0, a->FriendlyName, -1, nullptr, 0, nullptr, nullptr);
            if (len > 0) {
                friendly_name.resize(static_cast<size_t>(len - 1));
                ::WideCharToMultiByte(
                    CP_UTF8, 0, a->FriendlyName, -1, &friendly_name[0], len,
                    nullptr, nullptr);
            }
        }
        if (adapter_name != iface && friendly_name != iface) {
            continue;
        }
        /* A 0 length is valid if there is not physical media */
        if (a->PhysicalAddressLength == 0) {
            found = true;
            break;
        }
        if (a->PhysicalAddressLength != maddr.size) {
            throw std::runtime_error(
                "cs: net: iface-mac: unexpected address length: " +
                std::to_string(a->PhysicalAddressLength) + " iface=" + iface);
        }
        for (size_t o = 0; o < maddr.size; ++o) {
            maddr[o] = a->PhysicalAddress[o];
        }
        found = true;
        break;
    }
    if (!found) {
        throw std::runtime_error(
            "cs: net: iface-mac: iface not found: " + iface);
    }
#elif __FreeBSD__ || __rtems__
    struct ifaddrs *ifaddr;
    auto r = ::getifaddrs(&ifaddr);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: iface-mac: getifaddrs: ") + std::strerror(errno));
    }
    for (auto* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == nullptr) {
            continue;
        }
        if (ifa->ifa_name == iface && ifa->ifa_addr->sa_family == AF_LINK) {
            auto* sdl = (struct sockaddr_dl *)(ifa)->ifa_addr;
            if (sdl->sdl_alen == 0) {
                break;
            }
            if (sdl->sdl_alen != maddr.size) {
                throw std::runtime_error(
                    "cs: net: iface-mac: unexpected address length: " +
                    std::to_string(sdl->sdl_alen) + " iface=" + iface);
            }
            auto maddrp = (unsigned char *)LLADDR(sdl);
            for (size_t o = 0; o < maddr.size; ++o) {
                maddr[o] = *maddrp++;
            }
            break;
        }
    }
    ::freeifaddrs(ifaddr);
#elif __linux__
    std::filesystem::path iface_addr_path = "/sys/class/net/" + iface + "/address";
    if (!std::filesystem::exists(iface_addr_path)) {
        throw std::runtime_error(
            std::string("cs: net: iface-mac: iface /sys path not found"));
    }
    std::ifstream iface_addr(iface_addr_path);
    std::string addr;
    if (!std::getline(iface_addr, addr)) {
        iface_addr.close();
        throw std::runtime_error(
            std::string("cs: net: iface-mac: cannot read iface address"));
    }
    iface_addr.close();
    if (addr.size() != (maddr.size * 3 - 1)) {
        throw std::runtime_error(
            std::string("cs: net: iface-mac: invalid addres sizes"));
    }
    for (size_t o = 0; o < maddr.size; ++o) {
        size_t off = o * 3;
        uint8_t val = 0;
        auto [ptr, ec] = std::from_chars(
            addr.data() + off, addr.data() + off + 2, val, 16);
        if (ec != std::errc()) {
            throw std::runtime_error(
                std::string("cs: net: iface-mac: invalid addres: " + addr));
        }
        maddr[o] = val;
    }
#else
    (void) iface;
    throw std::runtime_error("cs: net: get mac: not support");
#endif
    return maddr;
}

/*
 * Taken from FreeBSD net/route.h ad adpated to not cast in C++
 *
 * This macro returns the size of a struct sockaddr when passed
 * through a routing socket. Basically we round up sa_len to
 * a multiple of sizeof(long), with a minimum of sizeof(long).
 * The case sa_len == 0 should only apply to empty structures.
 */
#define SA_SIZE_LEN(sa_len) \
    ((sa_len == 0) ? sizeof(long) : 1 + ((sa_len - 1) | (sizeof(long) - 1)))

mac get_arp_mac(const address& addr) {
    mac maddr;
#if CS_NET_WINDOWS
    auto saddr = addr;
    saddr.set_port(0);
    ULONG mac_addr[2] = { 0, 0 };
    ULONG mac_len = 6;
    DWORD r = ::SendARP(
        static_cast<IPAddr>(saddr.get_net_addr()), 0, mac_addr, &mac_len);
    if (r != NO_ERROR) {
        throw std::runtime_error(
            "cs: net: get arp mac: SendARP: " +
            os_strerror(static_cast<int>(r)));
    }
    if (mac_len != maddr.size) {
        throw std::runtime_error(
            "cs: net: get arp mac: unexpected address length");
    }
    auto* p = reinterpret_cast<uint8_t*>(mac_addr);
    for (size_t o = 0; o < maddr.size; ++o) {
        maddr[o] = p[o];
    }
#elif __FreeBSD__ || __rtems__
    constexpr int rtf_llinfo =
#ifdef RTF_LLINFO
        RTF_LLINFO;
#else
        0;
#endif
    int mib[6] = { CTL_NET, PF_ROUTE, 0, AF_INET, NET_RT_FLAGS, rtf_llinfo };
    size_t needed = 0;
    auto r = sysctl(mib, 6, nullptr, &needed, nullptr, 0);
    if (r < 0) {
        throw std::runtime_error(
            std::string("cs: net: get arp mac: sysctl: sizing: ") +
            std::strerror(errno));
    }
    std::vector<uint8_t> buf;
    while (true) {
        buf.resize(needed);
        r = sysctl(mib, 6, buf.data(), &needed, nullptr, 0);
        if (r < 0) {
            throw std::runtime_error(
                std::string("cs: net: get arp mac: sysctl: ") +
                std::strerror(errno));
        }
        if (r == 0 || errno != ENOMEM) {
            break;
        }
        needed += needed / 8;
    }
    auto saddr = addr;
    saddr.set_port(0);
    size_t offset = 0;
    bool found = false;
    while (offset < buf.size()) {
        struct rt_msghdr* rtm =
            reinterpret_cast<struct rt_msghdr*>(&buf[offset]);
        struct sockaddr_in* sin =
            reinterpret_cast<struct sockaddr_in*>(&buf[offset + sizeof(*rtm)]);
        if (saddr == *sin) {
            struct sockaddr_dl* sdl =
                reinterpret_cast<struct sockaddr_dl*>(
                    &buf[offset + sizeof(*rtm) + SA_SIZE_LEN(sin->sin_len)]);
            if (sdl->sdl_alen == maddr.size) {
                for (size_t o = 0; o < maddr.size; ++o) {
                    maddr[o] = sdl->sdl_data[o];
                }
                found = true;
                break;
            }
        }
        offset += rtm->rtm_msglen;
    }
    if (!found) {
        throw std::runtime_error(
            "cs: net: get arp mac: not found: " + saddr.get());
    }
#else
    (void) addr;
    throw std::runtime_error("cs: net: get arp mac: not supported");
#endif
    return maddr;
}
}  // namespace ip
}  // namespace net
}  // namespace cs
