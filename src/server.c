#include "server.h"
#include "socket_utils.h"
#include "packet.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>


int run_server(const ProgramArgs *args) {
    int socket_fd = create_server_socket(args->host_or_address, args->port);
    if (socket_fd < 0) {
        fprintf(stderr, "Error: failed to create server socket\n");
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Server listening on port %s\n", args->port);

    Packet packet;
    struct sockaddr_storage sender_addr;
    socklen_t sender_len = sizeof(sender_addr);

    if (!receive_packet(socket_fd, &packet, &sender_addr, &sender_len)) {
        close(socket_fd);
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Received packet: %s\n", packet_type_to_string((PacketType)packet.header.packet_type));

    if (packet.header.packet_type == PKT_INIT) {
        fprintf(stderr, "Received INIT, sending INIT_CONFIRM\n");

        Packet response;

        if (!packet_init(&response, PKT_INIT_CONFIRM, packet.header.session_id, 0, 0, NULL, 0, 0)) {
            close(socket_fd);
            return EXIT_FAILURE;
        }

        if (!send_packet(socket_fd, &response, (struct sockaddr *)&sender_addr, sender_len)) {
            close(socket_fd);
            return EXIT_FAILURE;
        }

        uint32_t expected_segment_id = 0;

        while (1) {
            Packet data_packet;
            sender_len = sizeof(sender_addr);

            if (!receive_packet(socket_fd, &data_packet, &sender_addr, &sender_len)) {
                close(socket_fd);
                return EXIT_FAILURE;
            }

            fprintf(stderr, "Received packet: %s\n", packet_type_to_string((PacketType)data_packet.header.packet_type));

            if (data_packet.header.packet_type == PKT_DATA) {
                uint32_t received_id = data_packet.header.segment_id;

                if (received_id == expected_segment_id) {
                    // correct packet
                    fwrite(data_packet.data, 1, data_packet.header.data_length, stdout);
                    fflush(stdout);

                    expected_segment_id++;

                    //send DATA_CONFIRM for received data
                    Packet acknowledgement;
                    if (!packet_init(&acknowledgement, PKT_DATA_CONFIRM, data_packet.header.session_id, data_packet.header.segment_id, 0, NULL, 0, 0)) {
                        close(socket_fd);
                        return EXIT_FAILURE;
                    }

                    if (!send_packet(socket_fd, &acknowledgement, (struct sockaddr *)&sender_addr, sender_len)) {
                        close(socket_fd);
                        return EXIT_FAILURE;
                    }

                } else {
                    //out of order

                    uint32_t last_correct = (expected_segment_id == 0) ? 0 : expected_segment_id - 1;

                    Packet acknowledgement;
                    if (!packet_init(&acknowledgement, PKT_DATA_CONFIRM, data_packet.header.session_id, last_correct, 0, NULL, 0, 0)) {
                        close(socket_fd);
                        return EXIT_FAILURE;
                    }

                    if (!send_packet(socket_fd, &acknowledgement, (struct sockaddr *)&sender_addr, sender_len)) {
                        close(socket_fd);
                        return EXIT_FAILURE;
                    }

                    fprintf(stderr, "Out-of-order segment %u, expected %u\n", received_id, expected_segment_id);
                }

            }


            if (data_packet.header.packet_type == PKT_END) {
                fprintf(stderr, "Received END, sending END_CONFIRM\n");

                Packet response;
                if (!packet_init(&response, PKT_END_CONFIRM, data_packet.header.session_id, 0, 0, NULL, 0, 0)) {
                    close(socket_fd);
                    return EXIT_FAILURE;
                }

                if (!send_packet(socket_fd, &response, (struct sockaddr *)&sender_addr, sender_len)) {
                    close(socket_fd);
                    return EXIT_FAILURE;
                }

                break;
            }
        }
    }

    close(socket_fd);
    return EXIT_SUCCESS;
}