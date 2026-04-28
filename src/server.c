#include "server.h"

#include <stdio.h>

int run_server(const ProgramArgs *args)
{
    fprintf(stderr, "Server mode\n");
    fprintf(stderr, "Address: %s\n", args->host_or_address ? args->host_or_address : "any");
    fprintf(stderr, "Port: %s\n", args->port);
    return 0;
}