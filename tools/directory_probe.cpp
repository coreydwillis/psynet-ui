// Small CLI harness driving psynet_directory::DirectoryClient for CI contract tests.

#include "psynet_directory/directory.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

namespace {

bool wait_for_event(psynet_directory::DirectoryClient& client, psynet_directory::DirectoryEventKind kind,
                    int timeout_ms, psynet_directory::DirectoryEvent& out) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        for (auto& ev : client.poll_results()) {
            if (ev.kind == kind) {
                out = std::move(ev);
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }
    return false;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "usage: psynet_directory_probe <cmd> <server> <game_id> [arg]\n";
        return 2;
    }
    const std::string cmd = argv[1];
    const std::string server = argv[2];
    const std::string game_id = argv[3];
    const std::string arg = (argc >= 5) ? argv[4] : "";

    psynet_directory::DirectoryConfig cfg;
    cfg.game_id = game_id;
    cfg.protocol_version = 1u;
    cfg.timeout_ms = 2000;
    cfg.challenge_timeout_ms = 4000;
    cfg.max_retries = 1;
    cfg.menu_interval_ms = 200;

    psynet_directory::DirectoryClient client(cfg);
    psynet_directory::DirectoryEvent ev;

    if (cmd == "zero-traffic") {
        const auto id = client.request_list(server, false);
        const auto q = client.queued_request_count();
        std::cout << "id=" << id << " queued=" << q << "\n";
        return (id == 0u && q == 0u) ? 0 : 1;
    }
    if (cmd == "ping") {
        client.request_ping(server);
        if (!wait_for_event(client, psynet_directory::DirectoryEventKind::PingResult, 4000, ev)) {
            std::cerr << "timeout\n";
            return 1;
        }
        std::cout << "ok=" << (ev.ok ? 1 : 0) << " err=" << ev.error_code << " pub=" << ev.pong.public_rooms
                  << " total=" << ev.pong.total_rooms << " rtt=" << ev.rtt_ms << "\n";
        return 0;
    }
    if (cmd == "list") {
        client.set_join_panel_open(true);
        client.request_list(server, false);
        if (!wait_for_event(client, psynet_directory::DirectoryEventKind::ListResult, 5000, ev)) {
            std::cerr << "timeout\n";
            return 1;
        }
        std::cout << "ok=" << (ev.ok ? 1 : 0) << " err=" << ev.error_code << " expected=" << ev.expected_count
                  << " count=" << ev.lobbies.size() << "\n";
        for (const auto& l : ev.lobbies) {
            std::cout << "LOBBY " << l.code << " " << l.players << "/" << l.max_players << " " << l.mode << " "
                      << l.level << " " << l.host_name << "\n";
        }
        return 0;
    }
    if (cmd == "lookup") {
        client.request_lookup(server, arg);
        if (!wait_for_event(client, psynet_directory::DirectoryEventKind::LookupResult, 5000, ev)) {
            std::cerr << "timeout\n";
            return 1;
        }
        std::cout << "ok=" << (ev.ok ? 1 : 0) << " found=" << (ev.found ? 1 : 0) << " err=" << ev.error_code
                  << " code=" << ev.room.code << " host=" << ev.room.host_name << "\n";
        return 0;
    }
    if (cmd == "menu") {
        psynet_directory::MenuPresenceConfig mcfg;
        mcfg.server_address = server;
        mcfg.player_name = arg.empty() ? "Probe" : arg;
        mcfg.state = "idle:0";
        client.set_menu_presence_enabled(true, mcfg);
        if (!wait_for_event(client, psynet_directory::DirectoryEventKind::MenuUpdate, 4000, ev)) {
            std::cerr << "timeout\n";
            return 1;
        }
        std::cout << "ok=" << (ev.ok ? 1 : 0) << " err=" << ev.error_code << " count=" << ev.menu_players.size()
                  << "\n";
        for (const auto& p : ev.menu_players) {
            std::cout << "PLAYER " << p.name << " " << p.state << "\n";
        }
        client.set_menu_presence_enabled(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        client.shutdown();
        return 0;
    }

    std::cerr << "unknown command: " << cmd << "\n";
    return 2;
}
