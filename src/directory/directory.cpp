#include "psynet_directory/directory.h"

#include "udp_socket.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace psynet_directory {

namespace {

using SteadyClock = std::chrono::steady_clock;

int clamp_ms(int val, int min_v, int max_v) noexcept {
    return std::max(min_v, std::min(val, max_v));
}

int elapsed_ms(SteadyClock::time_point start) noexcept {
    const auto d = std::chrono::duration_cast<std::chrono::milliseconds>(SteadyClock::now() - start).count();
    return static_cast<int>(std::max<long long>(1, std::min<long long>(d, 5000)));
}

bool ascii_iequals(const std::string& a, const std::string& b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb + ('a' - 'A'));
        if (ca != cb) return false;
    }
    return true;
}

DirectoryEvent make_error_event(DirectoryEventKind kind, std::uint64_t req_id, const std::string& server_addr,
                                DirectoryErrorKind err, bool retried = false) {
    DirectoryEvent ev;
    ev.kind = kind;
    ev.request_id = req_id;
    ev.server_address = server_addr;
    ev.ok = false;
    ev.error = err;
    ev.error_code = error_code_string(err);
    ev.retried = retried;
    return ev;
}

DirectoryEvent execute_list3(const DirectoryConfig& cfg, std::uint64_t req_id, const std::string& server_addr,
                             const std::atomic<bool>& cancel) {
    std::string host;
    std::uint16_t port = kDefaultPort;
    if (!is_valid_game_id(cfg.game_id) || !parse_endpoint(server_addr, host, port)) {
        return make_error_event(DirectoryEventKind::ListResult, req_id, server_addr, DirectoryErrorKind::InvalidInput);
    }

    const int timeout_ms = clamp_ms(cfg.timeout_ms, 50, 30000);
    const int challenge_ms = clamp_ms(cfg.challenge_timeout_ms, 50, 4000);
    const int max_attempts = clamp_ms(cfg.max_retries, 0, 3) + 1;

    const auto addrs = resolve_udp_addresses(host, port, timeout_ms, &cancel);
    if (cancel.load(std::memory_order_relaxed)) {
        return make_error_event(DirectoryEventKind::ListResult, req_id, server_addr, DirectoryErrorKind::Cancelled);
    }
    if (addrs.empty()) {
        return make_error_event(DirectoryEventKind::ListResult, req_id, server_addr, DirectoryErrorKind::Offline);
    }

    const std::string initial_req = build_list3_request(cfg.game_id);
    if (initial_req.empty()) {
        return make_error_event(DirectoryEventKind::ListResult, req_id, server_addr, DirectoryErrorKind::InvalidInput);
    }

    DirectoryEvent last_ev =
        make_error_event(DirectoryEventKind::ListResult, req_id, server_addr, DirectoryErrorKind::Offline);

    for (const SocketAddress& target : addrs) {
        bool retried = false;
        for (int attempt = 0; attempt < max_attempts; ++attempt) {
            if (cancel.load(std::memory_order_relaxed)) {
                return make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                        DirectoryErrorKind::Cancelled, retried);
            }
            if (attempt > 0) retried = true;

            UdpSocket sock;
            if (!sock.open_for_family(target.family)) {
                last_ev = make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                           DirectoryErrorKind::NetworkError, retried);
                continue;
            }

            const auto start_tp = SteadyClock::now();
            if (!sock.send_to(target, initial_req.data(), initial_req.size())) {
                last_ev = make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                           DirectoryErrorKind::Offline, retried);
                continue;
            }

            // Wait for LIST_CHALLENGE on this socket.
            std::string token;
            const auto ch_deadline =
                SteadyClock::now() + std::chrono::milliseconds(std::min(timeout_ms, challenge_ms));
            SocketAddress from;
            std::string buf;
            bool terminal_err = false;
            while (token.empty()) {
                const auto rem = std::chrono::duration_cast<std::chrono::milliseconds>(ch_deadline - SteadyClock::now())
                                     .count();
                if (rem <= 0) {
                    last_ev = make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                               DirectoryErrorKind::Timeout, retried);
                    break;
                }
                const int rc = sock.recv_from(from, buf, kMaxPacketBytes + 64u, static_cast<int>(rem), &cancel);
                if (rc < 0) {
                    return make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                            cancel.load(std::memory_order_relaxed) ? DirectoryErrorKind::Cancelled
                                                                                   : DirectoryErrorKind::NetworkError,
                                            retried);
                }
                if (rc == 0) {
                    last_ev = make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                               DirectoryErrorKind::Timeout, retried);
                    break;
                }
                if (!from.matches(target)) continue;

                const ParsedPacket pkt = parse_server_packet(buf);
                if (pkt.kind == PacketKind::ListChallenge) {
                    token = pkt.token;
                    break;
                }
                if (pkt.kind == PacketKind::UnsupportedGame || pkt.kind == PacketKind::UpdateRequired ||
                    pkt.kind == PacketKind::RateLimit) {
                    DirectoryEvent ev =
                        make_error_event(DirectoryEventKind::ListResult, req_id, server_addr, pkt.error_kind, retried);
                    ev.min_version = pkt.min_version;
                    return ev;
                }
            }
            if (token.empty()) {
                if (terminal_err) return last_ev;
                continue;
            }

            // Answer LIST_CHALLENGE from the exact same socket within challenge_timeout_ms.
            const std::string challenged_req = build_list3_request(cfg.game_id, token);
            if (challenged_req.empty() || !sock.send_to(target, challenged_req.data(), challenged_req.size())) {
                last_ev = make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                           DirectoryErrorKind::NetworkError, retried);
                continue;
            }

            std::vector<ParsedLobby> lobbies;
            std::set<std::string> seen;
            const auto list_deadline =
                SteadyClock::now() + std::chrono::milliseconds(std::min(timeout_ms, challenge_ms));
            bool got_end = false;
            int expected_count = 0;

            while (!got_end) {
                const auto rem =
                    std::chrono::duration_cast<std::chrono::milliseconds>(list_deadline - SteadyClock::now()).count();
                if (rem <= 0) {
                    last_ev = make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                               DirectoryErrorKind::Timeout, retried);
                    last_ev.lobbies = lobbies;
                    break;
                }
                const int rc = sock.recv_from(from, buf, kMaxPacketBytes + 64u, static_cast<int>(rem), &cancel);
                if (rc < 0) {
                    return make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                            cancel.load(std::memory_order_relaxed) ? DirectoryErrorKind::Cancelled
                                                                                   : DirectoryErrorKind::NetworkError,
                                            retried);
                }
                if (rc == 0) {
                    last_ev = make_error_event(DirectoryEventKind::ListResult, req_id, server_addr,
                                               DirectoryErrorKind::Timeout, retried);
                    last_ev.lobbies = lobbies;
                    break;
                }
                if (!from.matches(target)) continue;

                const ParsedPacket pkt = parse_server_packet(buf);
                if (pkt.kind == PacketKind::Lobby) {
                    if (lobbies.size() < kMaxRooms && seen.insert(pkt.lobby.code).second) {
                        lobbies.push_back(pkt.lobby);
                    }
                } else if (pkt.kind == PacketKind::ListEnd) {
                    got_end = true;
                    expected_count = pkt.list_count;
                } else if (pkt.kind == PacketKind::UnsupportedGame || pkt.kind == PacketKind::UpdateRequired ||
                           pkt.kind == PacketKind::RateLimit) {
                    DirectoryEvent ev =
                        make_error_event(DirectoryEventKind::ListResult, req_id, server_addr, pkt.error_kind, retried);
                    ev.min_version = pkt.min_version;
                    return ev;
                }
            }

            if (got_end) {
                const bool complete =
                    static_cast<int>(lobbies.size()) >= expected_count || lobbies.size() >= kMaxRooms;
                DirectoryEvent ev;
                ev.kind = DirectoryEventKind::ListResult;
                ev.request_id = req_id;
                ev.server_address = server_addr;
                ev.ok = complete;
                ev.retried = retried;
                ev.expected_count = expected_count;
                ev.rtt_ms = elapsed_ms(start_tp);
                ev.lobbies = std::move(lobbies);
                if (!complete) {
                    ev.error = DirectoryErrorKind::Timeout;
                    ev.error_code = error_code_string(DirectoryErrorKind::Timeout);
                }
                last_ev = ev;
                if (complete || attempt + 1 >= max_attempts) {
                    return ev;
                }
            }
        }
        if (last_ev.ok) return last_ev;
    }

    return last_ev;
}

DirectoryEvent execute_lookup3(const DirectoryConfig& cfg, std::uint64_t req_id, const std::string& server_addr,
                               const std::string& code, const std::atomic<bool>& cancel) {
    std::string host;
    std::uint16_t port = kDefaultPort;
    if (!is_valid_game_id(cfg.game_id) || !is_valid_room_code(code) || !parse_endpoint(server_addr, host, port)) {
        DirectoryEvent ev =
            make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, DirectoryErrorKind::InvalidInput);
        ev.query_code = code;
        return ev;
    }

    const int timeout_ms = clamp_ms(cfg.timeout_ms, 50, 30000);
    const int challenge_ms = clamp_ms(cfg.challenge_timeout_ms, 50, 4000);

    const auto addrs = resolve_udp_addresses(host, port, timeout_ms, &cancel);
    if (cancel.load(std::memory_order_relaxed)) {
        DirectoryEvent ev =
            make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, DirectoryErrorKind::Cancelled);
        ev.query_code = code;
        return ev;
    }
    if (addrs.empty()) {
        DirectoryEvent ev =
            make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, DirectoryErrorKind::Offline);
        ev.query_code = code;
        return ev;
    }

    const std::string initial_req = build_lookup3_request(cfg.game_id, code);

    DirectoryEvent last_ev =
        make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, DirectoryErrorKind::Offline);
    last_ev.query_code = code;

    for (const SocketAddress& target : addrs) {
        if (cancel.load(std::memory_order_relaxed)) {
            DirectoryEvent ev =
                make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, DirectoryErrorKind::Cancelled);
            ev.query_code = code;
            return ev;
        }

        UdpSocket sock;
        if (!sock.open_for_family(target.family)) {
            last_ev = make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr,
                                       DirectoryErrorKind::NetworkError);
            last_ev.query_code = code;
            continue;
        }

        const auto start_tp = SteadyClock::now();
        if (!sock.send_to(target, initial_req.data(), initial_req.size())) {
            last_ev =
                make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, DirectoryErrorKind::Offline);
            last_ev.query_code = code;
            continue;
        }

        std::string token;
        const auto ch_deadline =
            SteadyClock::now() + std::chrono::milliseconds(std::min(timeout_ms, challenge_ms));
        SocketAddress from;
        std::string buf;
        while (token.empty()) {
            const auto rem =
                std::chrono::duration_cast<std::chrono::milliseconds>(ch_deadline - SteadyClock::now()).count();
            if (rem <= 0) {
                last_ev = make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr,
                                           DirectoryErrorKind::Timeout);
                last_ev.query_code = code;
                break;
            }
            const int rc = sock.recv_from(from, buf, kMaxPacketBytes + 64u, static_cast<int>(rem), &cancel);
            if (rc < 0) {
                DirectoryEvent ev = make_error_event(
                    DirectoryEventKind::LookupResult, req_id, server_addr,
                    cancel.load(std::memory_order_relaxed) ? DirectoryErrorKind::Cancelled
                                                           : DirectoryErrorKind::NetworkError);
                ev.query_code = code;
                return ev;
            }
            if (rc == 0) {
                last_ev = make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr,
                                           DirectoryErrorKind::Timeout);
                last_ev.query_code = code;
                break;
            }
            if (!from.matches(target)) continue;

            const ParsedPacket pkt = parse_server_packet(buf);
            if (pkt.kind == PacketKind::ListChallenge) {
                token = pkt.token;
                break;
            }
            if (pkt.kind == PacketKind::UnsupportedGame || pkt.kind == PacketKind::UpdateRequired ||
                pkt.kind == PacketKind::RateLimit) {
                DirectoryEvent ev =
                    make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, pkt.error_kind);
                ev.query_code = code;
                ev.min_version = pkt.min_version;
                return ev;
            }
        }
        if (token.empty()) continue;

        const std::string challenged_req = build_lookup3_request(cfg.game_id, code, token);
        if (challenged_req.empty() || !sock.send_to(target, challenged_req.data(), challenged_req.size())) {
            last_ev = make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr,
                                       DirectoryErrorKind::NetworkError);
            last_ev.query_code = code;
            continue;
        }

        const auto deadline = SteadyClock::now() + std::chrono::milliseconds(std::min(timeout_ms, challenge_ms));
        while (true) {
            const auto rem =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - SteadyClock::now()).count();
            if (rem <= 0) {
                last_ev = make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr,
                                           DirectoryErrorKind::Timeout);
                last_ev.query_code = code;
                break;
            }
            const int rc = sock.recv_from(from, buf, kMaxPacketBytes + 64u, static_cast<int>(rem), &cancel);
            if (rc < 0) {
                DirectoryEvent ev = make_error_event(
                    DirectoryEventKind::LookupResult, req_id, server_addr,
                    cancel.load(std::memory_order_relaxed) ? DirectoryErrorKind::Cancelled
                                                           : DirectoryErrorKind::NetworkError);
                ev.query_code = code;
                return ev;
            }
            if (rc == 0) {
                last_ev = make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr,
                                           DirectoryErrorKind::Timeout);
                last_ev.query_code = code;
                break;
            }
            if (!from.matches(target)) continue;

            const ParsedPacket pkt = parse_server_packet(buf);
            if (pkt.kind == PacketKind::Room) {
                if (!ascii_iequals(pkt.room.code, code) ||
                    (!pkt.room.game.empty() && !ascii_iequals(pkt.room.game, cfg.game_id))) {
                    continue;
                }
                DirectoryEvent ev;
                ev.kind = DirectoryEventKind::LookupResult;
                ev.request_id = req_id;
                ev.server_address = server_addr;
                ev.query_code = code;
                ev.ok = true;
                ev.found = true;
                ev.rtt_ms = elapsed_ms(start_tp);
                ev.room = pkt.room;
                return ev;
            }
            if (pkt.kind == PacketKind::NotFound) {
                DirectoryEvent ev;
                ev.kind = DirectoryEventKind::LookupResult;
                ev.request_id = req_id;
                ev.server_address = server_addr;
                ev.query_code = code;
                ev.ok = true;
                ev.found = false;
                ev.rtt_ms = elapsed_ms(start_tp);
                ev.error = DirectoryErrorKind::NotFound;
                ev.error_code = error_code_string(DirectoryErrorKind::NotFound);
                return ev;
            }
            if (pkt.kind == PacketKind::UnsupportedGame || pkt.kind == PacketKind::UpdateRequired ||
                pkt.kind == PacketKind::RateLimit || pkt.kind == PacketKind::RoomClosed) {
                DirectoryEvent ev =
                    make_error_event(DirectoryEventKind::LookupResult, req_id, server_addr, pkt.error_kind);
                ev.query_code = code;
                ev.min_version = pkt.min_version;
                return ev;
            }
        }
    }

    return last_ev;
}

DirectoryEvent execute_ping(const DirectoryConfig& cfg, std::uint64_t req_id, const std::string& server_addr,
                            const std::atomic<bool>& cancel) {
    std::string host;
    std::uint16_t port = kDefaultPort;
    if (!is_valid_game_id(cfg.game_id) || !parse_endpoint(server_addr, host, port)) {
        return make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::InvalidInput);
    }

    const int timeout_ms = clamp_ms(cfg.timeout_ms, 50, 30000);
    const auto addrs = resolve_udp_addresses(host, port, timeout_ms, &cancel);
    if (cancel.load(std::memory_order_relaxed)) {
        return make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::Cancelled);
    }
    if (addrs.empty()) {
        return make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::Offline);
    }

    const std::string req = build_ping_request(cfg.game_id);
    DirectoryEvent last_ev =
        make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::Offline);

    for (const SocketAddress& target : addrs) {
        if (cancel.load(std::memory_order_relaxed)) {
            return make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::Cancelled);
        }
        UdpSocket sock;
        if (!sock.open_for_family(target.family)) {
            last_ev = make_error_event(DirectoryEventKind::PingResult, req_id, server_addr,
                                       DirectoryErrorKind::NetworkError);
            continue;
        }
        const auto start_tp = SteadyClock::now();
        if (!sock.send_to(target, req.data(), req.size())) {
            last_ev = make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::Offline);
            continue;
        }
        const auto deadline = SteadyClock::now() + std::chrono::milliseconds(timeout_ms);
        SocketAddress from;
        std::string buf;
        while (true) {
            const auto rem =
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - SteadyClock::now()).count();
            if (rem <= 0) {
                last_ev =
                    make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::Timeout);
                break;
            }
            const int rc = sock.recv_from(from, buf, kMaxPacketBytes + 64u, static_cast<int>(rem), &cancel);
            if (rc < 0) {
                return make_error_event(
                    DirectoryEventKind::PingResult, req_id, server_addr,
                    cancel.load(std::memory_order_relaxed) ? DirectoryErrorKind::Cancelled
                                                           : DirectoryErrorKind::NetworkError);
            }
            if (rc == 0) {
                last_ev =
                    make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, DirectoryErrorKind::Timeout);
                break;
            }
            if (!from.matches(target)) continue;

            const ParsedPacket pkt = parse_server_packet(buf);
            if (pkt.kind == PacketKind::Pong) {
                DirectoryEvent ev;
                ev.kind = DirectoryEventKind::PingResult;
                ev.request_id = req_id;
                ev.server_address = server_addr;
                ev.ok = true;
                ev.rtt_ms = elapsed_ms(start_tp);
                ev.pong = pkt.pong;
                return ev;
            }
            if (pkt.kind == PacketKind::UnsupportedGame || pkt.kind == PacketKind::RateLimit) {
                return make_error_event(DirectoryEventKind::PingResult, req_id, server_addr, pkt.error_kind);
            }
        }
    }
    return last_ev;
}

} // namespace

struct DirectoryClient::Impl {
    enum class JobKind : std::uint8_t {
        List,
        Lookup,
        Ping,
    };
    struct Job {
        JobKind kind = JobKind::List;
        std::uint64_t request_id = 0u;
        std::string server_address;
        std::string room_code;
        bool forced = false;
    };

    explicit Impl(DirectoryConfig cfg) : config(std::move(cfg)) {
        config.timeout_ms = clamp_ms(config.timeout_ms, 50, 30000);
        config.challenge_timeout_ms = clamp_ms(config.challenge_timeout_ms, 50, 4000);
        config.max_retries = clamp_ms(config.max_retries, 0, 3);
        config.background_poll_interval_ms = clamp_ms(config.background_poll_interval_ms, 1000, 300000);
        config.menu_interval_ms = clamp_ms(config.menu_interval_ms, 150, 5000);
    }

    ~Impl() { shutdown(); }

    void ensure_worker_locked() {
        if (!worker.joinable()) {
            stop_requested = false;
            stop_flag.store(false, std::memory_order_relaxed);
            worker = std::thread([this]() { run(); });
        }
    }

    void push_event(DirectoryEvent ev) {
        std::lock_guard<std::mutex> lock(events_mu);
        if (events.size() >= 128u) {
            events.pop_front();
        }
        events.push_back(std::move(ev));
    }

    void send_menu_leave_if_active(UdpSocket& sock, bool& active, const SocketAddress& target, bool& has_target) {
        if (active && has_target && sock.is_open()) {
            const std::string leave = build_menu_leave_request();
            sock.send_to(target, leave.data(), leave.size());
        }
        active = false;
        has_target = false;
        sock.close();
    }

    void run() {
        UdpSocket menu_sock;
        SocketAddress menu_target;
        bool menu_has_target = false;
        bool menu_active = false;
        std::string menu_server_addr;
        std::string menu_token;
        SteadyClock::time_point next_menu_tick{};
        SteadyClock::time_point next_bg_poll{};

        while (true) {
            Job job;
            bool has_job = false;
            bool suppress_list = false;
            bool do_menu = false;
            bool menu_leave = false;
            MenuPresenceConfig menu_cfg_copy;
            bool do_bg_poll = false;
            std::string bg_server_copy;

            {
                std::unique_lock<std::mutex> lock(mu);
                auto now = SteadyClock::now();

                const auto wake_time = [&]() {
                    SteadyClock::time_point t = now + std::chrono::milliseconds(500);
                    if (menu_enabled && next_menu_tick < t) t = next_menu_tick;
                    if (bg_polling_enabled && !bg_server.empty() && next_bg_poll < t) t = next_bg_poll;
                    return t;
                };

                if (jobs.empty() && !stop_requested) {
                    const bool need_menu_leave = (!menu_enabled && menu_active);
                    const bool need_menu_now =
                        menu_enabled && (menu_cfg.server_address != menu_server_addr || now >= next_menu_tick);
                    const bool need_bg_now = bg_polling_enabled && !bg_server.empty() && now >= next_bg_poll;
                    if (!need_menu_leave && !need_menu_now && !need_bg_now) {
                        cv.wait_until(lock, wake_time());
                    }
                }

                if (stop_requested) {
                    menu_leave = menu_active;
                    break;
                }

                if (!jobs.empty()) {
                    job = std::move(jobs.front());
                    jobs.pop_front();
                    if (job.kind == JobKind::List && !job.forced && !join_panel_open && !bg_polling_enabled) {
                        suppress_list = true;
                    } else {
                        has_job = true;
                        active_list_unforced = (job.kind == JobKind::List && !job.forced);
                        cancel_flag.store(false, std::memory_order_relaxed);
                    }
                } else {
                    now = SteadyClock::now();
                    if (!menu_enabled && menu_active) {
                        menu_leave = true;
                    } else if (menu_enabled && (menu_cfg.server_address != menu_server_addr ||
                                                now >= next_menu_tick)) {
                        do_menu = true;
                        menu_cfg_copy = menu_cfg;
                        menu_cancel_flag.store(false, std::memory_order_relaxed);
                        next_menu_tick = now + std::chrono::milliseconds(config.menu_interval_ms);
                    } else if (bg_polling_enabled && !bg_server.empty() && now >= next_bg_poll) {
                        do_bg_poll = true;
                        bg_server_copy = bg_server;
                        next_bg_poll = now + std::chrono::milliseconds(config.background_poll_interval_ms);
                        cancel_flag.store(false, std::memory_order_relaxed);
                    }
                }
            }

            if (suppress_list) {
                push_event(make_error_event(DirectoryEventKind::ListResult, job.request_id, job.server_address,
                                            DirectoryErrorKind::Cancelled));
                continue;
            }

            if (menu_leave) {
                send_menu_leave_if_active(menu_sock, menu_active, menu_target, menu_has_target);
                menu_server_addr.clear();
                menu_token.clear();
            }

            if (has_job) {
                DirectoryEvent ev;
                if (job.kind == JobKind::List) {
                    ev = execute_list3(config, job.request_id, job.server_address, cancel_flag);
                } else if (job.kind == JobKind::Lookup) {
                    ev = execute_lookup3(config, job.request_id, job.server_address, job.room_code, cancel_flag);
                } else {
                    ev = execute_ping(config, job.request_id, job.server_address, cancel_flag);
                }
                {
                    std::lock_guard<std::mutex> lock(mu);
                    active_list_unforced = false;
                }
                push_event(std::move(ev));
                continue;
            }

            if (do_bg_poll) {
                DirectoryEvent ev = execute_list3(config, 0u, bg_server_copy, cancel_flag);
                push_event(std::move(ev));
                continue;
            }

            if (do_menu) {
                if (menu_cfg_copy.server_address != menu_server_addr || !menu_sock.is_open()) {
                    send_menu_leave_if_active(menu_sock, menu_active, menu_target, menu_has_target);
                    menu_server_addr = menu_cfg_copy.server_address;
                    menu_token.clear();
                    std::string host;
                    std::uint16_t port = kDefaultPort;
                    if (parse_endpoint(menu_cfg_copy.server_address, host, port)) {
                        const auto addrs = resolve_udp_addresses(host, port, config.timeout_ms, &menu_cancel_flag);
                        if (menu_cancel_flag.load(std::memory_order_relaxed)) {
                            continue;
                        }
                        if (!addrs.empty() && menu_sock.open_for_family(addrs.front().family)) {
                            menu_target = addrs.front();
                            menu_has_target = true;
                        }
                    }
                    if (!menu_has_target) {
                        push_event(make_error_event(DirectoryEventKind::MenuUpdate, 0u, menu_cfg_copy.server_address,
                                                    DirectoryErrorKind::Offline));
                        continue;
                    }
                }
                if (menu_cancel_flag.load(std::memory_order_relaxed)) {
                    continue;
                }

                const std::string req =
                    build_menu_request(config.game_id, config.protocol_version, menu_cfg_copy.player_name,
                                       menu_cfg_copy.state, menu_active ? std::string_view() : menu_token);
                if (req.empty()) {
                    push_event(make_error_event(DirectoryEventKind::MenuUpdate, 0u, menu_cfg_copy.server_address,
                                                DirectoryErrorKind::InvalidInput));
                    continue;
                }
                if (!menu_sock.send_to(menu_target, req.data(), req.size())) {
                    push_event(make_error_event(DirectoryEventKind::MenuUpdate, 0u, menu_cfg_copy.server_address,
                                                DirectoryErrorKind::Offline));
                    continue;
                }
                SocketAddress from;
                std::string buf;
                const int menu_wait_ms = clamp_ms(std::min(config.timeout_ms, config.challenge_timeout_ms), 50, 4000);
                const int rc = menu_sock.recv_from(from, buf, kMaxPacketBytes + 64u, menu_wait_ms, &menu_cancel_flag);
                if (menu_cancel_flag.load(std::memory_order_relaxed)) {
                    continue;
                }
                if (rc > 0 && from.matches(menu_target)) {
                    const ParsedPacket pkt = parse_server_packet(buf);
                    if (pkt.kind == PacketKind::ListChallenge) {
                        menu_token = pkt.token;
                        const std::string ch_req =
                            build_menu_request(config.game_id, config.protocol_version, menu_cfg_copy.player_name,
                                               menu_cfg_copy.state, menu_token);
                        if (!ch_req.empty()) {
                            menu_sock.send_to(menu_target, ch_req.data(), ch_req.size());
                            const int rc2 = menu_sock.recv_from(from, buf, kMaxPacketBytes + 64u, menu_wait_ms,
                                                                &menu_cancel_flag);
                            if (menu_cancel_flag.load(std::memory_order_relaxed)) {
                                continue;
                            }
                            if (rc2 > 0 && from.matches(menu_target)) {
                                const ParsedPacket pkt2 = parse_server_packet(buf);
                                if (pkt2.kind == PacketKind::Menu) {
                                    menu_active = true;
                                    DirectoryEvent ev;
                                    ev.kind = DirectoryEventKind::MenuUpdate;
                                    ev.server_address = menu_cfg_copy.server_address;
                                    ev.ok = true;
                                    ev.menu_players = pkt2.menu_players;
                                    push_event(std::move(ev));
                                } else if (pkt2.kind == PacketKind::UnsupportedGame ||
                                           pkt2.kind == PacketKind::UpdateRequired ||
                                           pkt2.kind == PacketKind::RateLimit) {
                                    DirectoryEvent ev = make_error_event(DirectoryEventKind::MenuUpdate, 0u,
                                                                         menu_cfg_copy.server_address, pkt2.error_kind);
                                    ev.min_version = pkt2.min_version;
                                    push_event(std::move(ev));
                                }
                            }
                        }
                    } else if (pkt.kind == PacketKind::Menu) {
                        menu_active = true;
                        DirectoryEvent ev;
                        ev.kind = DirectoryEventKind::MenuUpdate;
                        ev.server_address = menu_cfg_copy.server_address;
                        ev.ok = true;
                        ev.menu_players = pkt.menu_players;
                        push_event(std::move(ev));
                    } else if (pkt.kind == PacketKind::UnsupportedGame || pkt.kind == PacketKind::UpdateRequired ||
                               pkt.kind == PacketKind::RateLimit) {
                        DirectoryEvent ev = make_error_event(DirectoryEventKind::MenuUpdate, 0u,
                                                             menu_cfg_copy.server_address, pkt.error_kind);
                        ev.min_version = pkt.min_version;
                        push_event(std::move(ev));
                    }
                }
            }
        }

        if (menu_active) {
            send_menu_leave_if_active(menu_sock, menu_active, menu_target, menu_has_target);
        }
    }

    void shutdown() {
        std::thread to_join;
        {
            std::lock_guard<std::mutex> lock(mu);
            stop_requested = true;
            stop_flag.store(true, std::memory_order_relaxed);
            menu_cancel_flag.store(true, std::memory_order_relaxed);
            cancel_flag.store(true, std::memory_order_relaxed);
            jobs.clear();
            menu_enabled = false;
            bg_polling_enabled = false;
            if (worker.joinable()) {
                to_join = std::move(worker);
            }
        }
        cv.notify_all();
        if (to_join.joinable()) {
            to_join.join();
        }
    }

    DirectoryConfig config;
    mutable std::mutex mu;
    std::condition_variable cv;
    std::thread worker;
    bool stop_requested = false;
    std::atomic<bool> stop_flag{false};
    std::atomic<bool> menu_cancel_flag{false};
    std::atomic<bool> cancel_flag{false};
    bool active_list_unforced = false;

    bool join_panel_open = false;
    bool bg_polling_enabled = false;
    std::string bg_server;
    bool menu_enabled = false;
    MenuPresenceConfig menu_cfg;

    std::deque<Job> jobs;
    std::uint64_t next_id = 1u;
    std::uint64_t queued_count = 0u;

    std::mutex events_mu;
    std::deque<DirectoryEvent> events;
};

DirectoryClient::DirectoryClient(DirectoryConfig config) : impl_(std::make_unique<Impl>(std::move(config))) {}

DirectoryClient::~DirectoryClient() = default;

void DirectoryClient::set_join_panel_open(bool open) {
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        impl_->join_panel_open = open;
        if (!open && !impl_->bg_polling_enabled) {
            impl_->jobs.erase(std::remove_if(impl_->jobs.begin(), impl_->jobs.end(),
                                             [](const Impl::Job& j) {
                                                 return j.kind == Impl::JobKind::List && !j.forced;
                                             }),
                              impl_->jobs.end());
            if (impl_->active_list_unforced) {
                impl_->cancel_flag.store(true, std::memory_order_relaxed);
            }
        }
    }
    impl_->cv.notify_all();
}

bool DirectoryClient::join_panel_open() const {
    std::lock_guard<std::mutex> lock(impl_->mu);
    return impl_->join_panel_open;
}

void DirectoryClient::set_background_polling_enabled(bool enabled, const std::string& server_address) {
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        impl_->bg_polling_enabled = enabled;
        if (!server_address.empty()) {
            impl_->bg_server = server_address;
        }
        if (enabled && !impl_->bg_server.empty()) {
            impl_->ensure_worker_locked();
        }
    }
    impl_->cv.notify_all();
}

bool DirectoryClient::background_polling_enabled() const {
    std::lock_guard<std::mutex> lock(impl_->mu);
    return impl_->bg_polling_enabled;
}

void DirectoryClient::set_menu_presence_enabled(bool enabled, const MenuPresenceConfig& config) {
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        impl_->menu_enabled = enabled;
        if (enabled) {
            impl_->menu_cfg = config;
            impl_->ensure_worker_locked();
        } else {
            impl_->menu_cancel_flag.store(true, std::memory_order_relaxed);
        }
    }
    impl_->cv.notify_all();
}

bool DirectoryClient::menu_presence_enabled() const {
    std::lock_guard<std::mutex> lock(impl_->mu);
    return impl_->menu_enabled;
}

std::uint64_t DirectoryClient::request_list(const std::string& server_address, bool force) {
    if (server_address.empty()) return 0u;
    std::uint64_t id = 0u;
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        if (!force && !impl_->join_panel_open && !impl_->bg_polling_enabled) {
            return 0u;
        }
        impl_->ensure_worker_locked();
        id = impl_->next_id++;
        ++impl_->queued_count;
        impl_->jobs.push_back(Impl::Job{Impl::JobKind::List, id, server_address, {}, force});
    }
    impl_->cv.notify_all();
    return id;
}

std::uint64_t DirectoryClient::request_lookup(const std::string& server_address, const std::string& room_code) {
    if (server_address.empty() || room_code.empty()) return 0u;
    std::uint64_t id = 0u;
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        impl_->ensure_worker_locked();
        id = impl_->next_id++;
        ++impl_->queued_count;
        impl_->jobs.push_back(Impl::Job{Impl::JobKind::Lookup, id, server_address, room_code});
    }
    impl_->cv.notify_all();
    return id;
}

std::uint64_t DirectoryClient::request_ping(const std::string& server_address) {
    if (server_address.empty()) return 0u;
    std::uint64_t id = 0u;
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        impl_->ensure_worker_locked();
        id = impl_->next_id++;
        ++impl_->queued_count;
        impl_->jobs.push_back(Impl::Job{Impl::JobKind::Ping, id, server_address, {}});
    }
    impl_->cv.notify_all();
    return id;
}

void DirectoryClient::cancel_all() {
    {
        std::lock_guard<std::mutex> lock(impl_->mu);
        impl_->cancel_flag.store(true, std::memory_order_relaxed);
        impl_->jobs.clear();
    }
    impl_->cv.notify_all();
}

void DirectoryClient::shutdown() {
    impl_->shutdown();
}

std::vector<DirectoryEvent> DirectoryClient::poll_results() {
    std::vector<DirectoryEvent> out;
    std::lock_guard<std::mutex> lock(impl_->events_mu);
    out.reserve(impl_->events.size());
    while (!impl_->events.empty()) {
        out.push_back(std::move(impl_->events.front()));
        impl_->events.pop_front();
    }
    return out;
}

std::uint64_t DirectoryClient::queued_request_count() const {
    std::lock_guard<std::mutex> lock(impl_->mu);
    return impl_->queued_count;
}

void apply_directory_event(const DirectoryEvent& event, psynet_ui::LobbySnapshot& snapshot,
                           std::uint32_t local_version) {
    switch (event.kind) {
    case DirectoryEventKind::ListResult:
        if (event.ok) {
            snapshot.online_status = psynet_ui::DirectoryStatus::Ready;
            snapshot.online_error_code.clear();
            snapshot.online_error_message.clear();
            snapshot.server_ping_ms = event.rtt_ms;
            snapshot.online_rooms.clear();
            snapshot.online_rooms.reserve(event.lobbies.size());
            for (const ParsedLobby& l : event.lobbies) {
                snapshot.online_rooms.push_back(to_room_entry(l, event.server_address, local_version));
            }
        } else if (event.error == DirectoryErrorKind::Offline || event.error == DirectoryErrorKind::Timeout) {
            snapshot.online_status = psynet_ui::DirectoryStatus::Offline;
            snapshot.online_error_code = event.error_code;
        } else if (event.error != DirectoryErrorKind::Cancelled) {
            snapshot.online_status = psynet_ui::DirectoryStatus::Error;
            snapshot.online_error_code = event.error_code;
            snapshot.online_error_message = event.min_version;
        }
        break;
    case DirectoryEventKind::LookupResult:
        snapshot.lookup.request_id = event.request_id;
        snapshot.lookup.query_code = event.query_code;
        snapshot.lookup.server_address = event.server_address;
        if (event.ok && event.found) {
            snapshot.lookup.state = psynet_ui::RoomLookupState::Found;
            snapshot.lookup.room = to_room_entry(event.room, event.server_address, local_version);
            snapshot.lookup.error_code.clear();
            snapshot.lookup.error_message.clear();
        } else if (event.ok && !event.found) {
            snapshot.lookup.state = psynet_ui::RoomLookupState::NotFound;
            snapshot.lookup.error_code = error_code_string(DirectoryErrorKind::NotFound);
        } else if (event.error == DirectoryErrorKind::Timeout || event.error == DirectoryErrorKind::Offline) {
            snapshot.lookup.state = psynet_ui::RoomLookupState::NoAnswer;
            snapshot.lookup.error_code = event.error_code;
        } else if (event.error != DirectoryErrorKind::Cancelled) {
            snapshot.lookup.state = psynet_ui::RoomLookupState::Error;
            snapshot.lookup.error_code = event.error_code;
            snapshot.lookup.error_message = event.min_version;
        }
        break;
    case DirectoryEventKind::PingResult:
        for (psynet_ui::ServerEntry& s : snapshot.servers) {
            if (s.address == event.server_address) {
                s.pinging = false;
                s.reachable = event.ok;
                s.ping_ms = event.ok ? event.rtt_ms : -1;
                if (event.ok) {
                    s.public_rooms = event.pong.public_rooms;
                    s.total_rooms = event.pong.total_rooms;
                    if (!event.pong.server_name.empty()) {
                        s.name = event.pong.server_name;
                    }
                }
            }
        }
        if (event.ok && snapshot.active_server == event.server_address) {
            snapshot.server_ping_ms = event.rtt_ms;
        }
        break;
    case DirectoryEventKind::MenuUpdate:
        break;
    }
}

} // namespace psynet_directory
