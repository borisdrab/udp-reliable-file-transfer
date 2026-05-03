#ifndef SOCKET_UTILS_H
#define SOCKET_UTILS_H

#include "packet.h"

#include <stdbool.h>
#include <stddef.h>
#include <sys/socket.h>

int create_server_socket(const char *bind_address, const char *port);

int create_client_socket(const char *host, const char *port, struct sockaddr_storage *server_addr, socklen_t *server_addr_len);

bool send_packet(int socket_fd, const Packet *packet, const struct sockaddr *addr, socklen_t addr_len);

bool receive_packet(int socket_fd, Packet *packet, struct sockaddr_storage *sender_addr, socklen_t *sender_addr_len);

bool wait_for_packet(int socket_fd, int timeout_ms);

#endif
