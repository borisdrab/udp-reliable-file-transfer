#ifndef ARGS_H
#define ARGS_H

#define DEFAULT_TIMEOUT_SECONDS 1

typedef enum {
    MODE_NONE = 0,
    MODE_CLIENT,
    MODE_SERVER
} ProgramMode;

typedef struct {
    ProgramMode mode;

    int show_help;

    const char *host_or_address;
    const char *port;
    const char *input_path;
    const char *output_path;

    int timeout_seconds;
} ProgramArgs;

int parse_args(int argc, char **argv, ProgramArgs *args);

void print_help(void);

#endif
