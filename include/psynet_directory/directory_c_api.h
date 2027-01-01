#ifndef PSYNET_DIRECTORY_C_API_H
#define PSYNET_DIRECTORY_C_API_H

/* Stable C99 / MSVC-C ABI for the optional psynet_directory library. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(PSYNET_DIR_SHARED)
#  if defined(_WIN32)
#    if defined(PSYNET_DIR_EXPORTS)
#      define PSYNET_DIR_API __declspec(dllexport)
#    else
#      define PSYNET_DIR_API __declspec(dllimport)
#    endif
#  else
#    define PSYNET_DIR_API __attribute__((visibility("default")))
#  endif
#else
#  define PSYNET_DIR_API
#endif

typedef struct psynet_dir_client psynet_dir_client;

typedef enum psynet_dir_event_kind {
    PSYNET_DIR_EVENT_LIST = 0,
    PSYNET_DIR_EVENT_LOOKUP = 1,
    PSYNET_DIR_EVENT_PING = 2,
    PSYNET_DIR_EVENT_MENU = 3
} psynet_dir_event_kind;

typedef struct psynet_dir_config {
    const char* game_id;
    uint32_t protocol_version;
    int32_t timeout_ms;
    int32_t challenge_timeout_ms;
    int32_t max_retries;
    int32_t background_poll_interval_ms;
    int32_t menu_interval_ms;
} psynet_dir_config;

typedef struct psynet_dir_lobby {
    char code[40];
    char mode[32];
    char level[24];
    char host_name[40];
    char server_name[56];
    uint32_t version;
    int32_t players;
    int32_t max_players;
    int32_t has_password;
    int32_t ping_ms;
} psynet_dir_lobby;

typedef struct psynet_dir_menu_player {
    char id[40];
    char name[40];
    char state[104];
} psynet_dir_menu_player;

typedef struct psynet_dir_event {
    int32_t kind;
    uint64_t request_id;
    int32_t ok;
    int32_t found;
    int32_t error_kind;
    int32_t rtt_ms;
    int32_t expected_count;
    int32_t public_rooms;
    int32_t total_rooms;
    int32_t lobby_count;
    int32_t menu_player_count;
    char error_code[32];
    char min_version[32];
    char server_address[128];
    char query_code[40];
    psynet_dir_lobby lobbies[64];
    psynet_dir_lobby room;
    psynet_dir_menu_player menu_players[8];
} psynet_dir_event;

PSYNET_DIR_API psynet_dir_client* psynet_dir_create(const psynet_dir_config* config);
PSYNET_DIR_API void psynet_dir_destroy(psynet_dir_client* client);

PSYNET_DIR_API void psynet_dir_set_join_panel_open(psynet_dir_client* client, int32_t open);
PSYNET_DIR_API void psynet_dir_set_background_polling(psynet_dir_client* client, int32_t enabled,
                                                      const char* server_address);
PSYNET_DIR_API void psynet_dir_set_menu_presence(psynet_dir_client* client, int32_t enabled,
                                                 const char* server_address, const char* player_name,
                                                 const char* state);

PSYNET_DIR_API uint64_t psynet_dir_request_list(psynet_dir_client* client, const char* server_address, int32_t force);
PSYNET_DIR_API uint64_t psynet_dir_request_lookup(psynet_dir_client* client, const char* server_address,
                                                  const char* room_code);
PSYNET_DIR_API uint64_t psynet_dir_request_ping(psynet_dir_client* client, const char* server_address);

PSYNET_DIR_API void psynet_dir_cancel_all(psynet_dir_client* client);
/* Returns 1 if an event was written to out_event, 0 if queue is empty. */
PSYNET_DIR_API int32_t psynet_dir_poll_event(psynet_dir_client* client, psynet_dir_event* out_event);
PSYNET_DIR_API uint64_t psynet_dir_queued_count(const psynet_dir_client* client);

#ifdef __cplusplus
}
#endif

#endif /* PSYNET_DIRECTORY_C_API_H */
