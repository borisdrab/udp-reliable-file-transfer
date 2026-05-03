#include "sliding_window.h"

#include <string.h>

// initialize window state
void sliding_window_init(SlidingWindow *window) {
    memset(window, 0, sizeof(SlidingWindow));
    window->first_unacked_segment_id = 0;
    window->next_segment_to_send_id = 0;
}

// check if window has space for new packets
bool sliding_window_has_space(const SlidingWindow *window) {
    return (window->next_segment_to_send_id - window->first_unacked_segment_id) < WINDOW_SIZE;
}

// store sent packet in window buffer
bool sliding_window_add(SlidingWindow *window, const Packet *packet) {
    if (!sliding_window_has_space(window)) {
        return false;
    }

    uint32_t index = packet->header.segment_id % WINDOW_SIZE;       // circular buffer index

    window->entries[index].packet = *packet;
    window->entries[index].active = true;

    // update next segment id
    if (packet->header.segment_id >= window->next_segment_to_send_id) {
        window->next_segment_to_send_id = packet->header.segment_id + 1;
    }

    return true;
}

void sliding_window_confirm(SlidingWindow *window, uint32_t confirmed_segment_id) {
    // ignore already confirmed packets
    if (confirmed_segment_id < window->first_unacked_segment_id) {
        return;
    }

    // slide window forward
    while (window->first_unacked_segment_id <= confirmed_segment_id) {
        uint32_t index = window->first_unacked_segment_id % WINDOW_SIZE;
        window->entries[index].active = false;
        window->first_unacked_segment_id++;
    }
}

// check if all packets are acknowledged
bool sliding_window_is_empty(const SlidingWindow *window) {
    return window->first_unacked_segment_id == window->next_segment_to_send_id;
}

// get packet for retransmission
const Packet *sliding_window_get_packet(const SlidingWindow *window, uint32_t segment_id) {
    if (segment_id < window->first_unacked_segment_id || segment_id >= window->next_segment_to_send_id) {
        return NULL;
    }

    uint32_t index = segment_id % WINDOW_SIZE;      // circular buffer lookup

    if (!window->entries[index].active) {
        return NULL;
    }

    return &window->entries[index].packet;
}
