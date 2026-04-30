#include "client.h"
#include "socket_utils.h"
#include "packet.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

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

    Packet init_packet;
    if (!packet_init(&init_packet, PKT_INIT, 12345, 0, 0, NULL, 0, 0)) {
        close(socket_fd);
        return EXIT_FAILURE;
    }

    if (!send_packet(socket_fd, &init_packet, (struct sockaddr *)&server_addr, server_len)) {
        close(socket_fd);
        return EXIT_FAILURE;
    }

    fprintf(stderr, "INIT packet send\n");

    Packet response;
    struct sockaddr_storage sender_addr;
    socklen_t sender_len = sizeof(sender_addr);

    bool init_confirmed = false;
    int init_retries = 0;
    const int max_init_retries = 10;
    const int init_timeout_ms = 200;

    while (!init_confirmed && init_retries < max_init_retries) {
        if (!wait_for_packet(socket_fd, init_timeout_ms)) {
            init_retries++;

            fprintf(stderr, "Timeout waiting for INIT_CONFIRM, retransmitting INIT\n");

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

        fprintf(stderr, "Received packet: %s\n", packet_type_to_string((PacketType)response.header.packet_type));

        if (response.header.packet_type == PKT_INIT_CONFIRM && response.header.session_id == init_packet.header.session_id) {
            init_confirmed = true;
        }
    }

    if (!init_confirmed) {
        fprintf(stderr, "Error: INIT was not confirmed\n");
        close(socket_fd);
        return EXIT_FAILURE;
    }

    // input handling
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
    uint32_t segment_id = 0;
    size_t bytes_read;

    // send input in chunks as DATA segments
    while ((bytes_read = fread(data, 1, sizeof(data), input)) > 0) {

        Packet data_packet;
        if (!packet_init(&data_packet, PKT_DATA, 12345, segment_id, 0, data, (uint16_t)bytes_read, 0)) {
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

        fprintf(stderr, " Sent DATA segment %u (%zu bytes)\n", segment_id, bytes_read);




        bool acknowledgement = false;
        int retries = 0;
        const int max_retries = 10;
        const int retransmit_timeout_in_ms = 200;

        while (!acknowledgement && retries < max_retries) {
            if (!wait_for_packet(socket_fd, retransmit_timeout_in_ms)) {
                retries++;

                fprintf(stderr, "Timeout waiting for DATA_CONFIRM, retransmitting segment %u\n", segment_id);

                if (!send_packet(socket_fd, &data_packet, (struct sockaddr *)&server_addr, server_len)) {
                    if (input != stdin) {
                        fclose(input);
                    }
                    close(socket_fd);
                    return EXIT_FAILURE;
                }

                continue;
            }

            Packet ack_packet;
            sender_len = sizeof(sender_addr);

            if (!receive_packet(socket_fd, &ack_packet, &sender_addr, &sender_len)) {
                continue;
            }

            if (ack_packet.header.packet_type == PKT_DATA_CONFIRM && ack_packet.header.segment_id == segment_id) {
                acknowledgement = true;
                fprintf(stderr, "Received DATA_CONFIRM for segment %u\n", segment_id);
            }
        }

        if (!acknowledgement) {
            fprintf(stderr, "Error: segment %u was not acknowlegded\n", segment_id);
            if (input != stdin) {
                fclose(input);
            }

            close(socket_fd);
            return EXIT_FAILURE;
        }
        segment_id++;
    }

    if (ferror(input)) {
        perror("fread");
        if (input != stdin) {
            fclose(input);
        }
        close(socket_fd);
        return EXIT_FAILURE;
    }

    // END SECTION
    Packet end_packet;

    if (!packet_init(&end_packet, PKT_END, 12345, segment_id, 0, NULL, 0, 0)) {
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

    fprintf(stderr, "Sent END\n");

    Packet end_response;
    bool end_confirmed = false;
    int end_retries = 0;
    const int max_end_retries = 10;
    const int end_timeout_ms = 200;

    while (!end_confirmed && end_retries < max_end_retries) {
        if (!wait_for_packet(socket_fd, end_timeout_ms)) {
            end_retries++;

            fprintf(stderr, "Timeout waiting for END_CONFIRM, retransmitting END\n");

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

        fprintf(stderr, "Received packet: %s\n", packet_type_to_string((PacketType)end_response.header.packet_type));

        if (end_response.header.packet_type == PKT_END_CONFIRM && end_response.header.session_id == end_packet.header.session_id) {
            end_confirmed = true;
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
    return EXIT_SUCCESS;
    
}