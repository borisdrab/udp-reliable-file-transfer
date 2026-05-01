#include "socket_utils.h"

#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <poll.h>

bool wait_for_packet(int socket_fd, int timeout_ns) {
    struct pollfd poll_fd;

    poll_fd.fd = socket_fd;
    poll_fd.events = POLLIN;    // data enable to read 
    poll_fd.revents = 0;    

    int result = poll(&poll_fd, 1, timeout_ns);

    if (result < 0) {
        perror("poll");
        return false;
    }

    if (result == 0) {
        return false;
    }

    return (poll_fd.revents & POLLIN) != 0;
}

int create_server_socket(const char *bind_address, const char *port) {
    struct addrinfo address_config;
    struct addrinfo *result = NULL;
    struct addrinfo *item = NULL;
    int socket_fd = -1;

    memset(&address_config, 0, sizeof(address_config));
    address_config.ai_family = AF_UNSPEC;
    address_config.ai_socktype = SOCK_DGRAM;
    address_config.ai_flags = AI_PASSIVE;

    int status = getaddrinfo(bind_address, port, &address_config, &result);
    if (status != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
        return -1;
    }

    for (item = result; item != NULL; item = item->ai_next) {
        socket_fd = socket(item->ai_family, item->ai_socktype, item->ai_protocol);
        if (socket_fd == -1) {
            continue;
        }

        int enabled = 1;
        setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));

        if (bind(socket_fd, item->ai_addr, item->ai_addrlen) == 0) {
            break;
        }

        close(socket_fd);
        socket_fd = -1;
    }

    freeaddrinfo(result);
    return socket_fd;
}

int create_client_socket(const char *host, const char *port, struct sockaddr_storage *server_addr, socklen_t *server_addr_len) {
    if (host == NULL || port == NULL || server_addr == NULL || server_addr_len == NULL) {
        return -1;
    }

    struct addrinfo address_config;
    struct addrinfo *result = NULL;
    struct addrinfo *item = NULL;
    int socket_fd = -1;

    memset(&address_config, 0, sizeof(address_config));
    address_config.ai_family = AF_UNSPEC;
    address_config.ai_socktype = SOCK_DGRAM;

    int status = getaddrinfo(host, port, &address_config, &result);
    if (status != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
        return -1;
    }

    for (item = result; item != NULL; item = item->ai_next) {
        socket_fd = socket(item->ai_family, item->ai_socktype, item->ai_protocol);

        if (socket_fd == -1) {
            continue;
        }

        if (item->ai_addrlen <= sizeof(struct sockaddr_storage)) {
            memcpy(server_addr, item->ai_addr, item->ai_addrlen);
            *server_addr_len = item->ai_addrlen;
            break;
        }

        close(socket_fd);
        socket_fd = -1;
    }

    freeaddrinfo(result);
    return socket_fd;
}

bool send_packet(int socket_fd, const Packet *packet, const struct sockaddr *addr, socklen_t addr_len) {
    if (packet == NULL || addr == NULL) {
        return false;
    }

    uint8_t buffer[MAX_UDP_PAYLOAD];

    size_t packet_size = packet_encode(packet, buffer, sizeof(buffer));
    if (packet_size == 0) {
        return false;
    }

    ssize_t sent_bytes = sendto(socket_fd, buffer, packet_size, 0, addr, addr_len);

    if (sent_bytes < 0 || (size_t)sent_bytes != packet_size) {
        perror("sendto");
        return false;
    }

    return true;
}

bool receive_packet(int socket_fd, Packet *packet, struct sockaddr_storage *sender_addr, socklen_t *sender_addr_len) {
    if (packet == NULL || sender_addr == NULL) {
        return false;
    }

    uint8_t buffer[MAX_UDP_PAYLOAD];

    ssize_t received_bytes = recvfrom(socket_fd, buffer, sizeof(buffer), 0, (struct sockaddr *)sender_addr, sender_addr_len);

    if (received_bytes < 0) {
        perror("recvfrom");
        return false;
    }

    if (!packet_decode(buffer, (size_t)received_bytes, packet)) {
        fprintf(stderr, "Corrupted packet ignored\n");
        return false;
    }

    return true;
}