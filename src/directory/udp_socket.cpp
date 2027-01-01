#include "udp_socket.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace psynet_directory {

namespace {

#ifdef _WIN32
struct WinsockGuard {
    WinsockGuard() {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
    }
    ~WinsockGuard() { WSACleanup(); }
};
void ensure_winsock() {
    static WinsockGuard guard;
    (void)guard;
}
#else
void ensure_winsock() {}
#endif

std::uint16_t extract_port(const sockaddr* sa) noexcept {
    if (!sa) return 0u;
    if (sa->sa_family == AF_INET) {
        return ntohs(reinterpret_cast<const sockaddr_in*>(sa)->sin_port);
    }
    if (sa->sa_family == AF_INET6) {
        return ntohs(reinterpret_cast<const sockaddr_in6*>(sa)->sin6_port);
    }
    return 0u;
}

bool address_bytes_equal(const SocketAddress& a, const SocketAddress& b) noexcept {
    if (a.family != b.family || a.port != b.port) return false;
    const auto* sa = reinterpret_cast<const sockaddr*>(a.storage);
    const auto* sb = reinterpret_cast<const sockaddr*>(b.storage);
    if (a.family == AF_INET) {
        const auto* ia = reinterpret_cast<const sockaddr_in*>(sa);
        const auto* ib = reinterpret_cast<const sockaddr_in*>(sb);
        return std::memcmp(&ia->sin_addr, &ib->sin_addr, sizeof(ia->sin_addr)) == 0;
    }
    if (a.family == AF_INET6) {
        const auto* ia = reinterpret_cast<const sockaddr_in6*>(sa);
        const auto* ib = reinterpret_cast<const sockaddr_in6*>(sb);
        return std::memcmp(&ia->sin6_addr, &ib->sin6_addr, sizeof(ia->sin6_addr)) == 0;
    }
    return false;
}

} // namespace

bool SocketAddress::matches(const SocketAddress& other) const noexcept {
    return address_bytes_equal(*this, other);
}

std::vector<SocketAddress> resolve_udp_addresses(const std::string& host, std::uint16_t port, int timeout_ms,
                                                 const std::atomic<bool>* cancel) {
    ensure_winsock();
    std::vector<SocketAddress> out;
    if (host.empty() || port == 0u) return out;
    if (cancel && cancel->load(std::memory_order_relaxed)) return out;

    // Fast path: numeric IPv4 literal (no DNS stall).
    {
        sockaddr_in sin{};
        if (::inet_pton(AF_INET, host.c_str(), &sin.sin_addr) == 1) {
            sin.sin_family = AF_INET;
            sin.sin_port = htons(port);
            SocketAddress addr;
            std::memcpy(addr.storage, &sin, sizeof(sin));
            addr.length = sizeof(sin);
            addr.family = AF_INET;
            addr.port = port;
            out.push_back(addr);
            return out;
        }
    }
    // Fast path: numeric IPv6 literal (no DNS stall).
    {
        sockaddr_in6 sin6{};
        if (::inet_pton(AF_INET6, host.c_str(), &sin6.sin6_addr) == 1) {
            sin6.sin6_family = AF_INET6;
            sin6.sin6_port = htons(port);
            SocketAddress addr;
            std::memcpy(addr.storage, &sin6, sizeof(sin6));
            addr.length = sizeof(sin6);
            addr.family = AF_INET6;
            addr.port = port;
            out.push_back(addr);
            return out;
        }
    }

    constexpr int kMaxResolverThreads = 4;
    static std::atomic<int> g_active_resolvers{0};
    int cur = g_active_resolvers.load(std::memory_order_relaxed);
    while (true) {
        if (cur >= kMaxResolverThreads) {
            return {};
        }
        if (g_active_resolvers.compare_exchange_weak(cur, cur + 1, std::memory_order_acq_rel,
                                                     std::memory_order_relaxed)) {
            break;
        }
    }

    struct ResolveState {
        std::mutex mu;
        std::condition_variable cv;
        bool done = false;
        std::vector<SocketAddress> results;
    };
    auto state = std::make_shared<ResolveState>();
    const std::string host_copy = host;
    const std::string port_str = std::to_string(port);

    try {
        std::thread([state, host_copy, port_str]() {
            struct Guard {
                ~Guard() { g_active_resolvers.fetch_sub(1, std::memory_order_acq_rel); }
            } guard;

            addrinfo hints{};
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_DGRAM;
            hints.ai_protocol = IPPROTO_UDP;

            addrinfo* res = nullptr;
            std::vector<SocketAddress> local;
            if (::getaddrinfo(host_copy.c_str(), port_str.c_str(), &hints, &res) == 0 && res != nullptr) {
                for (addrinfo* p = res; p != nullptr; p = p->ai_next) {
                    if ((p->ai_family != AF_INET && p->ai_family != AF_INET6) || p->ai_addr == nullptr) {
                        continue;
                    }
                    if (static_cast<std::size_t>(p->ai_addrlen) > sizeof(SocketAddress::storage)) {
                        continue;
                    }
                    SocketAddress addr;
                    std::memcpy(addr.storage, p->ai_addr, static_cast<std::size_t>(p->ai_addrlen));
                    addr.length = static_cast<std::size_t>(p->ai_addrlen);
                    addr.family = p->ai_family;
                    addr.port = extract_port(p->ai_addr);
                    local.push_back(addr);
                }
                ::freeaddrinfo(res);
            }
            {
                std::lock_guard<std::mutex> lock(state->mu);
                state->results = std::move(local);
                state->done = true;
            }
            state->cv.notify_one();
        }).detach();
    } catch (...) {
        g_active_resolvers.fetch_sub(1, std::memory_order_acq_rel);
        return {};
    }

    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::now() + std::chrono::milliseconds(std::max(1, timeout_ms));
    std::unique_lock<std::mutex> lock(state->mu);
    while (!state->done) {
        if (cancel && cancel->load(std::memory_order_relaxed)) {
            return {};
        }
        const auto now = Clock::now();
        if (now >= deadline) {
            return {};
        }
        const auto rem = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
        const auto slice = std::chrono::milliseconds(std::min<long long>(rem, 25));
        state->cv.wait_for(lock, slice, [&state]() { return state->done; });
    }
    return state->results;
}

UdpSocket::~UdpSocket() {
    close();
}

bool UdpSocket::open_for_family(int family) {
    ensure_winsock();
    close();
    if (family != AF_INET && family != AF_INET6) return false;

#ifdef _WIN32
    SOCKET s = ::socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return false;
    u_long non_blocking = 1;
    if (::ioctlsocket(s, FIONBIO, &non_blocking) != 0) {
        ::closesocket(s);
        return false;
    }
    constexpr DWORD kSioUdpConnReset = _WSAIOW(IOC_VENDOR, 12);
    BOOL conn_reset = FALSE;
    DWORD bytes_returned = 0;
    ::WSAIoctl(s, kSioUdpConnReset, &conn_reset, sizeof(conn_reset), nullptr, 0, &bytes_returned, nullptr, nullptr);
    handle_ = static_cast<std::intptr_t>(s);
#else
    int s = ::socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (s < 0) return false;
    const int flags = ::fcntl(s, F_GETFL, 0);
    if (flags < 0 || ::fcntl(s, F_SETFL, flags | O_NONBLOCK) < 0) {
        ::close(s);
        return false;
    }
    handle_ = static_cast<std::intptr_t>(s);
#endif
    return true;
}

void UdpSocket::close() noexcept {
    if (!is_open()) return;
#ifdef _WIN32
    ::closesocket(static_cast<SOCKET>(handle_));
#else
    ::close(static_cast<int>(handle_));
#endif
    handle_ = kInvalidHandle;
}

bool UdpSocket::send_to(const SocketAddress& dest, const void* data, std::size_t len) {
    if (!is_open() || data == nullptr || len == 0u || dest.length == 0u) return false;
#ifdef _WIN32
    const int sent = ::sendto(static_cast<SOCKET>(handle_), static_cast<const char*>(data), static_cast<int>(len), 0,
                              reinterpret_cast<const sockaddr*>(dest.storage), static_cast<int>(dest.length));
    return sent == static_cast<int>(len);
#else
    const ssize_t sent = ::sendto(static_cast<int>(handle_), data, len, 0,
                                  reinterpret_cast<const sockaddr*>(dest.storage),
                                  static_cast<socklen_t>(dest.length));
    return sent == static_cast<ssize_t>(len);
#endif
}

int UdpSocket::recv_from(SocketAddress& out_from, std::string& out_data, std::size_t max_bytes, int timeout_ms,
                         const std::atomic<bool>* cancel) {
    if (!is_open()) return -1;
    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::now() + std::chrono::milliseconds(std::max(0, timeout_ms));

    while (true) {
        if (cancel && cancel->load(std::memory_order_relaxed)) {
            return -1;
        }
        const auto now = Clock::now();
        if (now >= deadline) {
            return 0;
        }
        const auto rem_ms = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
        const int slice_ms = static_cast<int>(std::min<long long>(rem_ms, 25));

#ifdef _WIN32
        WSAPOLLFD pfd{};
        pfd.fd = static_cast<SOCKET>(handle_);
        pfd.events = POLLRDNORM;
        const int pr = ::WSAPoll(&pfd, 1, slice_ms);
        if (pr < 0) return -1;
        if (pr == 0 || (pfd.revents & POLLRDNORM) == 0) continue;

        sockaddr_storage src{};
        int src_len = static_cast<int>(sizeof(src));
        out_data.assign(max_bytes, '\0');
        const int n = ::recvfrom(static_cast<SOCKET>(handle_), out_data.data(), static_cast<int>(max_bytes), 0,
                                 reinterpret_cast<sockaddr*>(&src), &src_len);
        if (n < 0) {
            const int err = ::WSAGetLastError();
            if (err == WSAEWOULDBLOCK || err == WSAEINTR || err == WSAEMSGSIZE) continue;
            return -1;
        }
#else
        pollfd pfd{};
        pfd.fd = static_cast<int>(handle_);
        pfd.events = POLLIN;
        const int pr = ::poll(&pfd, 1, slice_ms);
        if (pr < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (pr == 0 || (pfd.revents & POLLIN) == 0) continue;

        sockaddr_storage src{};
        socklen_t src_len = sizeof(src);
        out_data.assign(max_bytes, '\0');
        const ssize_t n = ::recvfrom(static_cast<int>(handle_), out_data.data(), max_bytes, 0,
                                     reinterpret_cast<sockaddr*>(&src), &src_len);
        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) continue;
            return -1;
        }
#endif
        if (n <= 0) continue;
        out_data.resize(static_cast<std::size_t>(n));
        out_from = SocketAddress{};
        const std::size_t copy_len = std::min<std::size_t>(static_cast<std::size_t>(src_len), sizeof(out_from.storage));
        std::memcpy(out_from.storage, &src, copy_len);
        out_from.length = copy_len;
        out_from.family = reinterpret_cast<const sockaddr*>(out_from.storage)->sa_family;
        out_from.port = extract_port(reinterpret_cast<const sockaddr*>(out_from.storage));
        return 1;
    }
}

} // namespace psynet_directory
