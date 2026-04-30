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

    if (!receive_packet(socket_fd, &response, &sender_addr, &sender_len)) {
        close(socket_fd);
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Received packet: %s\n", packet_type_to_string((PacketType)response.header.packet_type));

    if (response.header.packet_type != PKT_INIT_CONFIRM) {
        fprintf(stderr, "Error: expected INIT_CONFIRM\n");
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




        Packet acknowledgement;
        sender_len = sizeof(sender_addr);

        if (!receive_packet(socket_fd, &acknowledgement, &sender_addr, &sender_len)) {
            if (input != stdin) {
                fclose(input);
            }
            close(socket_fd);
            return EXIT_FAILURE;
        }

        if (acknowledgement.header.packet_type != PKT_DATA_CONFIRM || acknowledgement.header.segment_id != segment_id) {
            fprintf(stderr, "Error: invalid DATA_CONFIRM\n");
            if (input != stdin) {
                fclose(input);
            }
            close(socket_fd);
            return EXIT_FAILURE;
        }

        fprintf(stderr, "Received DATA_CONFIRM for segment %u\n", segment_id);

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
    sender_len = sizeof(sender_addr);

    if (!receive_packet(socket_fd, &end_response, &sender_addr, &sender_len)) {
        if (input != stdin) {
            fclose(input);
        }
        close(socket_fd);
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Received packet: %s\n", packet_type_to_string((PacketType)end_response.header.packet_type));

    if (end_response.header.packet_type != PKT_END_CONFIRM) {
        fprintf(stderr, "Error: expected END_CONFIRM\n");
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