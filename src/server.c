#include "server.h"
#include "socket_utils.h"
#include "packet.h"

#include <time.h>

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static bool progress_timeout_expired(time_t last_progress, int timeout_seconds) {
    return timeout_seconds > 0 && difftime(time(NULL), last_progress) >= timeout_seconds;
}

extern volatile sig_atomic_t stop_requested;

int run_server(const ProgramArgs *args) {
    int socket_fd = create_server_socket(args->host_or_address, args->port);
    if (socket_fd < 0) {
        fprintf(stderr, "Error: failed to create server socket\n");
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Server listening on port %s\n", args->port);

    const int progress_timeout_seconds = args->timeout_seconds;
    time_t last_progress = time(NULL);

    Packet packet;
    struct sockaddr_storage sender_addr;
    socklen_t sender_len = sizeof(sender_addr);

    while (!stop_requested) {

        if (progress_timeout_expired(last_progress, progress_timeout_seconds)) {
            fprintf(stderr, "Error: no protocol progress before INIT\n");
            close(socket_fd);
            return EXIT_FAILURE;
        }

        sender_len = sizeof(sender_addr);

        if (!wait_for_packet(socket_fd, 100)) {
            continue;
        }

        if (!receive_packet(socket_fd, &packet, &sender_addr, &sender_len)) {
            continue;
        }

        if (packet.header.packet_type == PKT_INIT) {
            last_progress = time(NULL);
            break;

        }
    }

    if (stop_requested) {
        close(socket_fd);
        return EXIT_SUCCESS;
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

        FILE *output = stdout;

        if (args->output_path != NULL) {
            output = fopen(args->output_path, "wb");
            if (output == NULL) {
                perror("fopen");
                close(socket_fd);
                return EXIT_FAILURE;
            }
        }

        uint32_t expected_segment_id = 0;

        while (!stop_requested) {

            if (progress_timeout_expired(last_progress, progress_timeout_seconds)) {
                fprintf(stderr, "Error: no protocol progress during transfer\n");

                if (output != stdout) {
                    fclose(output);
                }

                close(socket_fd);
                return EXIT_FAILURE;
            }

            Packet data_packet;
            sender_len = sizeof(sender_addr);

            if (!wait_for_packet(socket_fd, 100)) {
                continue;
            }

            if (!receive_packet(socket_fd, &data_packet, &sender_addr, &sender_len)) {
                continue;
            }

            fprintf(stderr, "Received packet: %s\n", packet_type_to_string((PacketType)data_packet.header.packet_type));

            if (data_packet.header.session_id != packet.header.session_id) {
                continue;
            }

            if (data_packet.header.packet_type == PKT_INIT) {
                Packet init_confirm;

                if (!packet_init(&init_confirm, PKT_INIT_CONFIRM,
                    packet.header.session_id,
                     0, 0, NULL, 0, 0)) {

                    if (output != stdout) {
                        fclose(output);

                    }
                    close(socket_fd);
                    return EXIT_FAILURE;

                }

                send_packet(socket_fd, &init_confirm,(struct sockaddr *)&sender_addr, sender_len);

                continue;

            }

            if (data_packet.header.packet_type == PKT_DATA) {

                uint32_t received_id = data_packet.header.segment_id;

                if (received_id == expected_segment_id) {
                    // correct packet

                    fwrite(data_packet.data, 1, data_packet.header.data_length, output);
                    fflush(output);

                    expected_segment_id++;

                    last_progress = time(NULL);

                    //send DATA_CONFIRM for received data
                    Packet acknowledgement;
                    packet_init(&acknowledgement, PKT_DATA_CONFIRM, data_packet.header.session_id, data_packet.header.segment_id, 0, NULL, 0, 0);
                    send_packet(socket_fd, &acknowledgement, (struct sockaddr *)&sender_addr, sender_len);

                } else {
                    //out of order

                    if (expected_segment_id > 0) {
                        uint32_t last_correct = expected_segment_id - 1;
                        Packet acknowledgement;

                        packet_init(&acknowledgement, PKT_DATA_CONFIRM, data_packet.header.session_id, last_correct, 0, NULL, 0, 0);
                        send_packet(socket_fd, &acknowledgement, (struct sockaddr *)&sender_addr, sender_len);
                    }
                    fprintf(stderr, "Out-of-order segment %u, expected %u\n", received_id, expected_segment_id);
                }

            }


            if (data_packet.header.packet_type == PKT_END) {
                last_progress = time(NULL);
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

                last_progress = time(NULL);
                
                double end_wait_until = difftime(time(NULL), (time_t)0) + 2.0;

                 while (!stop_requested && difftime(time(NULL), (time_t)0) < end_wait_until) {
                    Packet maybe_end;
                    sender_len = sizeof(sender_addr);

                    if (!wait_for_packet(socket_fd, 100)) {
                        continue;
                    }

                    if (!receive_packet(socket_fd, &maybe_end, &sender_addr, &sender_len)) {
                        continue;

                    }   

                    if (maybe_end.header.packet_type == PKT_END &&
                        maybe_end.header.session_id == packet.header.session_id) {
                        send_packet(socket_fd, &response, (struct sockaddr *)&sender_addr, sender_len);

                    }

                }

                break;
            }
        }

        if (stop_requested) {
            fprintf(stderr, "Server shutting down (SIGTERM)\n");
        }

        if (output != stdout) {
            fclose(output);
        }
    }
    close(socket_fd);
    return EXIT_SUCCESS;
}