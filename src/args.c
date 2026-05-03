#include "args.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>

static int parse_positive_int(const char *text, int *out) {
    char *end = NULL;
    errno = 0;

    long value = strtol(text, &end, 10);

    // check if number is valid
    if (errno != 0 || end == text || *end != '\0' || value <= 0 || value > INT_MAX) {
        return 0;
    }

    *out = (int)value;
    return 1;
}

void print_help(void) {
    printf("Usage:\n");
    printf(" ./ipk-rdt -s -p PORT [-a ADDRESS] [-o OUTPUT] [-w TIMEOUT] [-h | --help]\n");
    printf(" ./ipk-rdt -c -a HOST -p PORT [-i INPUT] [-w TIMEOUT] [-h | --help]\n");
}

int parse_args(int argc, char **argv, ProgramArgs *args) {
    args->mode = MODE_NONE;
    args->show_help = 0;
    args->host_or_address = NULL;
    args->port = NULL;
    args->input_path = NULL;
    args->output_path = NULL;
    args->timeout_seconds = DEFAULT_TIMEOUT_SECONDS;

    if (argc == 1) {
        fprintf(stderr, "Error: no arguments provided\n");
        return 1;
    }

    for (int index = 1; index < argc; index++) {
        if (strcmp(argv[index], "-h") == 0 || strcmp(argv[index], "--help") == 0) {
            args->show_help = 1;
        }

        else if (strcmp(argv[index], "-c") == 0) {
            if (args->mode != MODE_NONE) {
                fprintf(stderr, "Error: exactly one of -c or -s must be specified\n");
                return 1;
            }
            args->mode = MODE_CLIENT;
        }

        else if (strcmp(argv[index], "-s") == 0) {
            if (args->mode != MODE_NONE) {
                fprintf(stderr, "Error: exactly one of -c or -s must be specified\n");
                return 1;
            }
            args->mode = MODE_SERVER;
        }

        else if (strcmp(argv[index], "-p") == 0) {
            if (index + 1 >= argc) {
                fprintf(stderr, "Error: missing port after -p\n");
                return 1;
            }
            args->port = argv[++index];
        }

        else if (strcmp(argv[index], "-a") == 0) {
            if (index + 1 >= argc) {
                fprintf(stderr, "Error: missing address/host after -a\n");
                return 1;
            }
            args->host_or_address = argv[++index];
        }

        else if (strcmp(argv[index], "-i") == 0) {
            if (index + 1 >= argc) {
                fprintf(stderr, "Error: missing input after -i\n");
                return 1;
            }
            args->input_path = argv[++index];
        }

        else if (strcmp(argv[index], "-o") == 0) {
            if (index + 1 >= argc) {
                fprintf(stderr, "Error: missing output after -o\n");
                return 1;
            }
            args->output_path = argv[++index];
        }

        else if (strcmp(argv[index], "-w") == 0) {
            if (index + 1 >= argc) {
                fprintf(stderr, "Error: missing timeout after -w\n");
                return 1;
            }

            if (!parse_positive_int(argv[++index], &args->timeout_seconds)) {
                fprintf(stderr, "Error: invalid timeout\n");
                return 1;
            }
        }
        else {
            fprintf(stderr, "Error: unknown argument '%s'\n", argv[index]);
            return 1;
        }
    }

    // show help skip validation
    if (args->show_help) {
        return 0;
    }

    if (args->mode == MODE_NONE) {
        fprintf(stderr, "Error: either -c or -s must be specified\n");
        return 1;
    }

    if (args->port == NULL) {
        fprintf(stderr, "Error: port must be specified with -p\n");
        return 1;
    }

    // client requires target address
    if (args->mode == MODE_CLIENT && args->host_or_address == NULL) {
        fprintf(stderr, "Error: client mode requires -a HOST\n");
        return 1;
    }

    // invalid combination of arguments
    if (args->mode == MODE_CLIENT && args->output_path != NULL) {
        fprintf(stderr, "Error: -o is only valid in server mode\n");
        return 1;
    }

    // invalid combination of arguments
    if (args->mode == MODE_SERVER && args->input_path != NULL) {
        fprintf(stderr, "Error: -i is only valid in client mode\n");
        return 1;
    }

    return 0;
}
