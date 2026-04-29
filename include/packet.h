#ifndef PACKET_H
#define PACKET_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define PROTOCOL_MAGIC 0x49504B32u

#define MAX_UDP_PAYLOAD 1200
#define PACKET_HEADER_SIZE 28
#define MAX_DATA_SIZE 1024

typedef enum {
    PKT_INIT = 1,
    PKT_INIT_CONFIRM = 2,
    PKT_DATA = 3,
    PKT_DATA_CONFIRM = 4,
    PKT_END = 5,
    PKT_END_CONFIRM = 6
} PacketType;

typedef struct {
    uint32_t protocol_id;
    uint32_t session_id;

    uint32_t segment_id;
    uint32_t confirmed_up_to;

    uint16_t data_length;
    uint8_t packet_type;
    uint8_t reserved;

    uint32_t checksum;

    uint16_t window_size;

} PacketHeader;

typedef struct {
    PacketHeader header;
    uint8_t data[MAX_DATA_SIZE];
} Packet;


bool packet_init(Packet *packet,
                PacketType type,
                uint32_t session_id,
                uint32_t segment_id,
                uint32_t confirmed_up_to,
                const uint8_t *data,
                uint16_t data_length,
                uint16_t window_size);

size_t packet_encode(const Packet *packet,
                    uint8_t *out_buffer,
                    size_t out_capacity);

bool packet_decode(const uint8_t *buffer,
                    size_t buffer_len,
                    Packet *out_packet);

uint32_t packet_checksum(const uint8_t *buffer, size_t length);

const char *packet_type_to_string(PacketType type);

#endif