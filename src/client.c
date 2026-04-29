#include "client.h"
#include "socket_utils.h"
#include "packet.h"

#include <stdio.h>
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

    close(socket_fd);
    return EXIT_SUCCESS;
}