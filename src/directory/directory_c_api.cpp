#include "psynet_directory/directory_c_api.h"

#include "psynet_directory/directory.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>

struct psynet_dir_client {
    std::unique_ptr<psynet_directory::DirectoryClient> client;
    std::mutex queue_mu;
    std::deque<psynet_directory::DirectoryEvent> queue;
};

namespace {

void copy_str(char* dst, std::size_t cap, const std::string& src) {
    if (!dst || cap == 0u) return;
    const std::size_t n = std::min(src.size(), cap - 1u);
    if (n > 0u) std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

void fill_lobby(psynet_dir_lobby& out, const psynet_directory::ParsedLobby& in) {
    copy_str(out.code, sizeof(out.code), in.code);
    copy_str(out.mode, sizeof(out.mode), in.mode);
    copy_str(out.level, sizeof(out.level), in.level);
    copy_str(out.host_name, sizeof(out.host_name), in.host_name);
    copy_str(out.server_name, sizeof(out.server_name), in.server_name);
    out.version = in.version;
    out.players = in.players;
    out.max_players = in.max_players;
    out.has_password = in.has_password ? 1 : 0;
    out.ping_ms = in.ping_ms;
}

void fill_room(psynet_dir_lobby& out, const psynet_directory::ParsedRoom& in) {
    copy_str(out.code, sizeof(out.code), in.code);
    copy_str(out.mode, sizeof(out.mode), in.mode);
    copy_str(out.level, sizeof(out.level), in.level);
    copy_str(out.host_name, sizeof(out.host_name), in.host_name);
    copy_str(out.server_name, sizeof(out.server_name), in.server_name);
    out.version = in.version;
    out.players = in.players;
    out.max_players = in.max_players;
    out.has_password = in.has_password ? 1 : 0;
    out.ping_ms = in.host_ping_ms;
}

} // namespace

extern "C" {

PSYNET_DIR_API psynet_dir_client* psynet_dir_create(const psynet_dir_config* config) {
    if (!config || !config->game_id || config->game_id[0] == '\0') return nullptr;
    try {
        psynet_directory::DirectoryConfig cfg;
        cfg.game_id = config->game_id;
        cfg.protocol_version = config->protocol_version > 0u ? config->protocol_version : 1u;
        if (config->timeout_ms > 0) cfg.timeout_ms = config->timeout_ms;
        if (config->challenge_timeout_ms > 0) cfg.challenge_timeout_ms = config->challenge_timeout_ms;
        if (config->max_retries >= 0) cfg.max_retries = config->max_retries;
        if (config->background_poll_interval_ms > 0) {
            cfg.background_poll_interval_ms = config->background_poll_interval_ms;
        }
        if (config->menu_interval_ms > 0) cfg.menu_interval_ms = config->menu_interval_ms;

        auto* handle = new psynet_dir_client();
        try {
            handle->client = std::make_unique<psynet_directory::DirectoryClient>(std::move(cfg));
        } catch (...) {
            delete handle;
            return nullptr;
        }
        return handle;
    } catch (...) {
        return nullptr;
    }
}

PSYNET_DIR_API void psynet_dir_destroy(psynet_dir_client* client) {
    if (!client) return;
    try {
        if (client->client) client->client->shutdown();
    } catch (...) {
    }
    delete client;
}

PSYNET_DIR_API void psynet_dir_set_join_panel_open(psynet_dir_client* client, int32_t open) {
    if (!client || !client->client) return;
    try {
        client->client->set_join_panel_open(open != 0);
    } catch (...) {
    }
}

PSYNET_DIR_API void psynet_dir_set_background_polling(psynet_dir_client* client, int32_t enabled,
                                                      const char* server_address) {
    if (!client || !client->client) return;
    try {
        client->client->set_background_polling_enabled(enabled != 0, server_address ? server_address : "");
    } catch (...) {
    }
}

PSYNET_DIR_API void psynet_dir_set_menu_presence(psynet_dir_client* client, int32_t enabled,
                                                 const char* server_address, const char* player_name,
                                                 const char* state) {
    if (!client || !client->client) return;
    try {
        psynet_directory::MenuPresenceConfig cfg;
        cfg.server_address = server_address ? server_address : "";
        cfg.player_name = player_name ? player_name : "";
        cfg.state = state ? state : "";
        client->client->set_menu_presence_enabled(enabled != 0, cfg);
    } catch (...) {
    }
}

PSYNET_DIR_API uint64_t psynet_dir_request_list(psynet_dir_client* client, const char* server_address, int32_t force) {
    if (!client || !client->client || !server_address) return 0u;
    try {
        return client->client->request_list(server_address, force != 0);
    } catch (...) {
        return 0u;
    }
}

PSYNET_DIR_API uint64_t psynet_dir_request_lookup(psynet_dir_client* client, const char* server_address,
                                                  const char* room_code) {
    if (!client || !client->client || !server_address || !room_code) return 0u;
    try {
        return client->client->request_lookup(server_address, room_code);
    } catch (...) {
        return 0u;
    }
}

PSYNET_DIR_API uint64_t psynet_dir_request_ping(psynet_dir_client* client, const char* server_address) {
    if (!client || !client->client || !server_address) return 0u;
    try {
        return client->client->request_ping(server_address);
    } catch (...) {
        return 0u;
    }
}

PSYNET_DIR_API void psynet_dir_cancel_all(psynet_dir_client* client) {
    if (!client || !client->client) return;
    try {
        client->client->cancel_all();
    } catch (...) {
    }
}

PSYNET_DIR_API int32_t psynet_dir_poll_event(psynet_dir_client* client, psynet_dir_event* out_event) {
    if (!client || !client->client || !out_event) return 0;
    try {
        psynet_directory::DirectoryEvent ev;
        {
            std::lock_guard<std::mutex> lock(client->queue_mu);
            auto drained = client->client->poll_results();
            for (auto& d : drained) {
                client->queue.push_back(std::move(d));
            }
            if (client->queue.empty()) return 0;
            ev = std::move(client->queue.front());
            client->queue.pop_front();
        }

        std::memset(out_event, 0, sizeof(*out_event));
        out_event->kind = static_cast<int32_t>(ev.kind);
        out_event->request_id = ev.request_id;
        out_event->ok = ev.ok ? 1 : 0;
        out_event->found = ev.found ? 1 : 0;
        out_event->error_kind = static_cast<int32_t>(ev.error);
        out_event->rtt_ms = ev.rtt_ms;
        out_event->expected_count = ev.expected_count;
        out_event->public_rooms = ev.pong.public_rooms;
        out_event->total_rooms = ev.pong.total_rooms;
        copy_str(out_event->error_code, sizeof(out_event->error_code), ev.error_code);
        copy_str(out_event->min_version, sizeof(out_event->min_version), ev.min_version);
        copy_str(out_event->server_address, sizeof(out_event->server_address), ev.server_address);
        copy_str(out_event->query_code, sizeof(out_event->query_code), ev.query_code);

        const std::size_t n_lobbies = std::min<std::size_t>(ev.lobbies.size(), 64u);
        out_event->lobby_count = static_cast<int32_t>(n_lobbies);
        for (std::size_t i = 0u; i < n_lobbies; ++i) {
            fill_lobby(out_event->lobbies[i], ev.lobbies[i]);
        }
        fill_room(out_event->room, ev.room);

        const std::size_t n_menu = std::min<std::size_t>(ev.menu_players.size(), 8u);
        out_event->menu_player_count = static_cast<int32_t>(n_menu);
        for (std::size_t i = 0u; i < n_menu; ++i) {
            copy_str(out_event->menu_players[i].id, sizeof(out_event->menu_players[i].id), ev.menu_players[i].id);
            copy_str(out_event->menu_players[i].name, sizeof(out_event->menu_players[i].name), ev.menu_players[i].name);
            copy_str(out_event->menu_players[i].state, sizeof(out_event->menu_players[i].state), ev.menu_players[i].state);
        }
        return 1;
    } catch (...) {
        return 0;
    }
}

PSYNET_DIR_API uint64_t psynet_dir_queued_count(const psynet_dir_client* client) {
    if (!client || !client->client) return 0u;
    try {
        return client->client->queued_request_count();
    } catch (...) {
        return 0u;
    }
}

} // extern "C"
