#include "client.h"
#include "socket_utils.h"
#include "packet.h"
#include "sliding_window.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

// check if no protocol progress happened for too long
static bool progress_timeout_expired(time_t last_progress, int timeout_seconds) {
    return timeout_seconds > 0 && difftime(time(NULL), last_progress) >= timeout_seconds;
}

int run_client(const ProgramArgs *args)
{
    int socket_fd;
    struct sockaddr_storage server_addr;
    socklen_t server_len = 0;

    socket_fd = create_client_socket(args->host_or_address, args->port, &server_addr, &server_len);

    if (socket_fd < 0) {
        fprintf(stderr, "Error: failed to create client socket\n");
        return EXIT_FAILURE;
    }

    Packet init_packet;         // create INIT packet

    if (!packet_init(&init_packet, PKT_INIT, 12345, 0, 0, NULL, 0, 0)) {
        close(socket_fd);
        return EXIT_FAILURE;
    }

    // send INIT to server
    if (!send_packet(socket_fd, &init_packet, (struct sockaddr *)&server_addr, server_len)) {
        close(socket_fd);
        return EXIT_FAILURE;
    }

    Packet response;
    struct sockaddr_storage sender_addr;
    socklen_t sender_len = sizeof(sender_addr);

    const int progress_timeout_seconds = args->timeout_seconds;
    time_t last_progress = time(NULL);

    bool init_confirmed = false;
    const int init_timeout_ms = 100;

    // wait for INIT_CONFIRM, resend INIT on timeout
    while (!init_confirmed) {
        if (progress_timeout_expired(last_progress, progress_timeout_seconds)) {
            fprintf(stderr, "Error: no protocol progress during INIT\n");
            close(socket_fd);
            return EXIT_FAILURE;
        }

        // no response, retransmit INIT
        if (!wait_for_packet(socket_fd, init_timeout_ms)) {

            if (!send_packet(socket_fd, &init_packet, (struct sockaddr *)&server_addr, server_len)) {
                close(socket_fd);
                return EXIT_FAILURE;
            }

            continue;
        }

        sender_len = sizeof(sender_addr);

        if (!receive_packet(socket_fd, &response, &sender_addr, &sender_len)) {
            continue;
        }

        //  valid INIT_CONFIRM, connection created
        if (response.header.packet_type == PKT_INIT_CONFIRM && response.header.session_id == init_packet.header.session_id) {
            init_confirmed = true;
            last_progress = time(NULL);
        }
    }

    if (!init_confirmed) {
        fprintf(stderr, "Error: INIT was not confirmed\n");
        close(socket_fd);
        return EXIT_FAILURE;
    }

    // input handling, file or stdin
    FILE *input = stdin;

    if (args->input_path != NULL && strcmp(args->input_path, "-") != 0) {
        input = fopen(args->input_path, "rb");
        if (input == NULL) {
            perror("fopen");
            close(socket_fd);
            return EXIT_FAILURE;
        }
    }

    uint8_t data[MAX_DATA_SIZE];
    size_t bytes_read;

    SlidingWindow window;           // sliding window for unacknowledged packets
    sliding_window_init(&window);

    bool input_finished = false;
    const int retransmit_timeout_in_ms = 200;

    // send data until input ends and all packets are acknowledged
    while (!input_finished || !sliding_window_is_empty(&window)) {

        if (progress_timeout_expired(last_progress, progress_timeout_seconds)) {
            fprintf(stderr, "Error: no protocol progress during data transfer\n");
            if (input != stdin) {
                fclose(input);
            }
            close(socket_fd);
            return EXIT_FAILURE;
        }

        // fill window with new DATA packets
        while (!input_finished && sliding_window_has_space(&window)) {
            bytes_read = fread(data, 1, sizeof(data), input);       // read next chunk from input

            if (bytes_read == 0) {
                input_finished = true;
                break;
            }

            Packet data_packet;         // create DATA packet with next segment id 

            if (!packet_init(&data_packet, PKT_DATA, 12345, window.next_segment_to_send_id, 0, data, (uint16_t)bytes_read, 0)) {
                if (input != stdin) {
                    fclose(input);
                }
                close(socket_fd);
                return EXIT_FAILURE;
            }

            if (!send_packet(socket_fd, &data_packet, (struct sockaddr *)&server_addr, server_len)) {
                if (input != stdin) {
                    fclose(input);
                }
                close(socket_fd);
                return EXIT_FAILURE;
            }

            // store packet in window for possible retransmiss
            if (!sliding_window_add(&window, &data_packet)) {
                if (input != stdin) {
                    fclose(input);
                }
                close(socket_fd);
                return EXIT_FAILURE;
            }

        }

        if (sliding_window_is_empty(&window)) {
            continue;
        }

        // timeout - retransmit all unacknowledged packets
        if (!wait_for_packet(socket_fd, retransmit_timeout_in_ms)) {

            for (uint32_t segment = window.first_unacked_segment_id; segment < window.next_segment_to_send_id; segment++) {
                const Packet *packet_to_resend = sliding_window_get_packet(&window, segment);

                if (packet_to_resend != NULL) {
                    if (!send_packet(socket_fd, packet_to_resend, (struct sockaddr *)&server_addr, server_len)) {
                        if (input != stdin) {
                            fclose(input);
                         }

                        close(socket_fd);
                        return EXIT_FAILURE;
                    }
                }
            }
            continue;
        }

        Packet ack_packet;
        sender_len = sizeof(sender_addr);

        if (!receive_packet(socket_fd, &ack_packet, &sender_addr, &sender_len)) {
            continue;
        }

        // process DATA_CONFIRM packet
        if (ack_packet.header.packet_type == PKT_DATA_CONFIRM && ack_packet.header.session_id == init_packet.header.session_id) {

            uint32_t ack_id = ack_packet.header.segment_id;

            // accept only acks for packets in current window
            if (ack_id >= window.first_unacked_segment_id && ack_id < window.next_segment_to_send_id) {

                sliding_window_confirm(&window, ack_id);        // move window forward
                last_progress = time(NULL);

            }
        }
    }

    if (ferror(input)) {
        perror("fread");

        if (input != stdin) {
            fclose(input);
        }

        close(socket_fd);
        return EXIT_FAILURE;
    }

    // send END to finish transfer
    Packet end_packet;

    if (!packet_init(&end_packet, PKT_END, 12345, window.next_segment_to_send_id, 0, NULL, 0, 0)) {
        if (input != stdin) {
            fclose(input);
        }

        close(socket_fd);
        return EXIT_FAILURE;
    }

    if (!send_packet(socket_fd, &end_packet, (struct sockaddr *)&server_addr, server_len)) {
        if (input != stdin) {
            fclose(input);
        }

        close(socket_fd);
        return EXIT_FAILURE;
    }

    last_progress = time(NULL);

    Packet end_response;
    bool end_confirmed = false;
 
    const int end_timeout_ms = 100;

    // wait for END_CONFIRM, resend END on timeout
    while (!end_confirmed) {
        if (progress_timeout_expired(last_progress, progress_timeout_seconds)) {
            fprintf(stderr, "Error: no protocol progress during END\n");
            if (input != stdin) {
                fclose(input);
            }

            close(socket_fd);
            return EXIT_FAILURE;
        }
        
        if (!wait_for_packet(socket_fd, end_timeout_ms)) {

            if (!send_packet(socket_fd, &end_packet, (struct sockaddr *)&server_addr, server_len)) {
                if (input != stdin){
                    fclose(input);
                }

                close(socket_fd);
                return EXIT_FAILURE;
            }

            continue;
        }

        sender_len = sizeof(sender_addr);

        if (!receive_packet(socket_fd, &end_response, &sender_addr, &sender_len)) {
            continue;
        }

        if (end_response.header.packet_type == PKT_END_CONFIRM && end_response.header.session_id == end_packet.header.session_id) {
            end_confirmed = true;
            last_progress = time(NULL);
        }
    }

    if (!end_confirmed) {
        fprintf(stderr, "Error: END was not confirmed\n");

        if (input != stdin) {
            fclose(input);
        }

        close(socket_fd);
        return EXIT_FAILURE;
    }

    if (input != stdin) {
        fclose(input);
    }

    close(socket_fd);
    return EXIT_SUCCESS;        // transfer finished successfully
}
