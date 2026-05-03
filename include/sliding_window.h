#ifndef SLIDING_WINDOW_H
#define SLIDING_WINDOW_H

#include "packet.h"

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define WINDOW_SIZE 32

typedef struct {
    Packet packet;
    bool active;
} WindowEntry;

typedef struct {
    WindowEntry entries[WINDOW_SIZE];
    uint32_t first_unacked_segment_id;
    uint32_t next_segment_to_send_id;
} SlidingWindow;

void sliding_window_init(SlidingWindow *window);

bool sliding_window_has_space(const SlidingWindow *window);

bool sliding_window_add(SlidingWindow *window, const Packet *packet);

void sliding_window_confirm(SlidingWindow *window, uint32_t confirmed_segment_id);

bool sliding_window_is_empty(const SlidingWindow *window);

const Packet *sliding_window_get_packet(const SlidingWindow *window, uint32_t segment_id);

#endif
