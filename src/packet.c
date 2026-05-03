 #include "packet.h"

 #include <arpa/inet.h>
 #include <string.h>

// create packet structure in memory
bool packet_init(Packet *packet, PacketType type, uint32_t session_id, uint32_t segment_id, uint32_t confirmed_up_to, const uint8_t *data, uint16_t data_length, uint16_t window_size) {

    if (packet == NULL) {
        return false;
    }

    if (data_length > MAX_DATA_SIZE) {
        return false;
    }

    if (data_length > 0 && data == NULL) {
        return false;
    }

    memset(packet, 0, sizeof(Packet));          // clear packet before filling fields

    packet->header.protocol_id = PROTOCOL_MAGIC;    // identify packets of this protocol
    packet->header.session_id = session_id;
    packet->header.segment_id = segment_id;
    packet->header.confirmed_up_to = confirmed_up_to;
    packet->header.data_length = data_length;
    packet->header.packet_type = (uint8_t)type;
    packet->header.reserved = 0;
    packet->header.checksum = 0;
    packet->header.window_size = window_size;

    // copy payload if packet has data
    if (data_length > 0) {
        memcpy(packet->data, data, data_length);
    }

    return true;
}

// compute CRC32 checksum
uint32_t packet_checksum(const uint8_t *buffer, size_t length) {
    uint32_t crc = 0xFFFFFFFFu;

    for (size_t index = 0; index < length; index++) {
        crc ^= buffer[index];

        for (int bit = 0; bit < 8; bit++) {
            if (crc & 1u) {
                crc = (crc >> 1) ^ 0xEDB88320u;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc ^ 0xFFFFFFFFu;
}

// encode packet into byte buffer for UDP sending
size_t packet_encode(const Packet *packet, uint8_t *out_buffer, size_t out_capacity) {

    if (packet == NULL || out_buffer == NULL) {
        return 0;
    }

    if (packet->header.data_length > MAX_DATA_SIZE) {
        return 0;
    }

    size_t total_size = PACKET_HEADER_SIZE + packet->header.data_length;        // header + payload size

    if (total_size > MAX_UDP_PAYLOAD || out_capacity < total_size) {
        return 0;
    }

    size_t offset = 0;
    uint32_t value32;
    uint16_t value16;

    // write multi-byte fields in network byte order
    value32 = htonl(packet->header.protocol_id);
    memcpy(out_buffer + offset, &value32, sizeof(value32));
    offset += sizeof(value32);

    value32 = htonl(packet->header.session_id);
    memcpy(out_buffer + offset, &value32, sizeof(value32));
    offset += sizeof(value32);

    value32 = htonl(packet->header.segment_id);
    memcpy(out_buffer + offset, &value32, sizeof(value32));
    offset += sizeof(value32);

    value32 = htonl(packet->header.confirmed_up_to);
    memcpy(out_buffer + offset, &value32, sizeof(value32));
    offset += sizeof(value32);

    value16 = htons(packet->header.data_length);
    memcpy(out_buffer + offset, &value16, sizeof(value16));
    offset += sizeof(value16);

    out_buffer[offset++] = packet->header.packet_type;
    out_buffer[offset++] = packet->header.reserved;

    size_t checksum_offset = offset;

    // checksum field is zero while checksum is calculated
    value32 = htonl(0);
    memcpy(out_buffer + offset, &value32, sizeof(value32));
    offset += sizeof(value32);

    value16 = htons(packet->header.window_size);
    memcpy(out_buffer + offset, &value16, sizeof(value16));
    offset += sizeof(value16);

    value16 = htons(0);
    memcpy(out_buffer + offset, &value16, sizeof(value16));
    offset += sizeof(value16);

    // append payload after header
    if (packet->header.data_length > 0) {
        memcpy(out_buffer + offset, packet->data, packet->header.data_length);
        offset += packet->header.data_length;
    }

    if (offset != total_size) {
        return 0;
    }

    uint32_t checksum = packet_checksum(out_buffer, total_size);        // calculate checksum over header and payload
    value32 = htonl(checksum);
    memcpy(out_buffer + checksum_offset, &value32, sizeof(value32));

    return total_size;
}

// decode UDP byte buffer into packet structure
bool packet_decode(const uint8_t *buffer, size_t buffer_len, Packet *out_packet) {

    if (buffer == NULL || out_packet == NULL) {
        return false;
    }

    if (buffer_len < PACKET_HEADER_SIZE || buffer_len > MAX_UDP_PAYLOAD) {
        return false;
    }

    size_t offset = 0;
    uint32_t value32;
    uint16_t value16;

    Packet packet;
    memset(&packet, 0, sizeof(Packet));

    memcpy(&value32, buffer + offset, sizeof(value32));
    packet.header.protocol_id = ntohl(value32);         // read multi-byte fields from network byte order
    offset += sizeof(value32);

    memcpy(&value32, buffer + offset, sizeof(value32));
    packet.header.session_id = ntohl(value32);
    offset += sizeof(value32);

    memcpy(&value32, buffer + offset, sizeof(value32));
    packet.header.segment_id = ntohl(value32);
    offset += sizeof(value32);

    memcpy(&value32, buffer + offset, sizeof(value32));
    packet.header.confirmed_up_to = ntohl(value32);
    offset += sizeof(value32);

    memcpy(&value16, buffer + offset, sizeof(value16));
    packet.header.data_length = ntohs(value16);
    offset += sizeof(value16);

    packet.header.packet_type = buffer[offset++];
    packet.header.reserved = buffer[offset++];

    size_t checksum_offset = offset;

    memcpy(&value32, buffer + offset, sizeof(value32));
    packet.header.checksum = ntohl(value32);
    offset += sizeof(value32);

    memcpy(&value16, buffer + offset, sizeof(value16));
    packet.header.window_size = ntohs(value16);
    offset += sizeof(value16);

    offset += 2;

    if (packet.header.protocol_id != PROTOCOL_MAGIC) {
        return false;
    }

    // check packet type range
    if (packet.header.packet_type < PKT_INIT || packet.header.packet_type > PKT_END_CONFIRM) {
        return false;
    }

    if (packet.header.data_length > MAX_DATA_SIZE) {
        return false;
    }

    size_t expected_len = (size_t)PACKET_HEADER_SIZE + (size_t)packet.header.data_length;   // packet size must match payload length

    if (buffer_len != expected_len) {
        return false;
    }

    uint8_t checksum_buffer[MAX_UDP_PAYLOAD];
    memcpy(checksum_buffer, buffer, buffer_len);

    value32 = htonl(0);
    memcpy(checksum_buffer + checksum_offset, &value32, sizeof(value32));

    uint32_t calculated_checksum = packet_checksum(checksum_buffer, buffer_len);

    // checksum mismatch
    if (calculated_checksum != packet.header.checksum) {
        return false;
    }

    // copy payload into packet structure
    if (packet.header.data_length > 0) {
        memcpy(packet.data, buffer + PACKET_HEADER_SIZE, packet.header.data_length);
    }

    *out_packet = packet;
    return true;
    
}
