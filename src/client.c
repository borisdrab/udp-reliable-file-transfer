#include "client.h"

#include <stdio.h>

int run_client(const ProgramArgs *args)
{
    fprintf(stderr, "Client mode\n");
    fprintf(stderr, "Host: %s\n", args->host_or_address);
    fprintf(stderr, "Port: %s\n", args->port);
    return 0;
}