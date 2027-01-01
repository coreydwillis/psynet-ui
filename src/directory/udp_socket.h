#pragma once

// Internal cross-platform UDP socket wrapper (IPv4 + IPv6) for psynet_directory.
// Never included from public headers.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace psynet_directory {

struct SocketAddress {
    alignas(16) std::uint8_t storage[128] = {};
    std::size_t length = 0u;
    int family = 0;
    std::uint16_t port = 0u;

    bool matches(const SocketAddress& other) const noexcept;
};

// Resolves host:port to one or more IPv4/IPv6 UDP addresses.
// Numeric IPv4/IPv6 literals bypass getaddrinfo. Hostname lookups run on a
// bounded helper thread so timeout_ms and cancel are always honored.
std::vector<SocketAddress> resolve_udp_addresses(const std::string& host, std::uint16_t port,
                                                 int timeout_ms = 2000,
                                                 const std::atomic<bool>* cancel = nullptr);

class UdpSocket {
public:
    UdpSocket() = default;
    ~UdpSocket();

    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    bool open_for_family(int family);
    void close() noexcept;
    bool is_open() const noexcept { return handle_ != kInvalidHandle; }

    bool send_to(const SocketAddress& dest, const void* data, std::size_t len);

    // Waits up to timeout_ms (checking cancel every ~25ms) for a datagram.
    // Returns 1 on datagram received, 0 on timeout, -1 on cancel or socket error.
    int recv_from(SocketAddress& out_from, std::string& out_data, std::size_t max_bytes, int timeout_ms,
                  const std::atomic<bool>* cancel = nullptr);

private:
    static constexpr std::intptr_t kInvalidHandle = -1;
    std::intptr_t handle_ = kInvalidHandle;
};

} // namespace psynet_directory
