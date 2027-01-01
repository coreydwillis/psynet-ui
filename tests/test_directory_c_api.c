#include "psynet_directory/directory_c_api.h"

#include <stdio.h>

int main(void) {
    psynet_dir_config cfg;
    psynet_dir_client* client;
    psynet_dir_event ev;
    uint64_t req;

    cfg.game_id = "demo_game";
    cfg.protocol_version = 1u;
    cfg.timeout_ms = 200;
    cfg.challenge_timeout_ms = 500;
    cfg.max_retries = 0;
    cfg.background_poll_interval_ms = 5000;
    cfg.menu_interval_ms = 250;

    client = psynet_dir_create(&cfg);
    if (!client) {
        fprintf(stderr, "psynet_dir_create returned NULL\n");
        return 1;
    }

    /* Join panel is closed by default, so non-forced list must send zero packets. */
    req = psynet_dir_request_list(client, "127.0.0.1:27779", 0);
    if (req != 0u || psynet_dir_queued_count(client) != 0u) {
        fprintf(stderr, "expected list request to be suppressed while closed\n");
        psynet_dir_destroy(client);
        return 1;
    }

    if (psynet_dir_poll_event(client, &ev) != 0) {
        fprintf(stderr, "expected empty event queue\n");
        psynet_dir_destroy(client);
        return 1;
    }

    psynet_dir_set_join_panel_open(client, 1);
    psynet_dir_cancel_all(client);
    psynet_dir_destroy(client);
    return 0;
}
