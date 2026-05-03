#include "args.h"
#include "client.h"
#include "server.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

volatile sig_atomic_t stop_requested = 0;           // global flag set by signal handler

static void handle_signal(int signal_number) {      // handle termination signals
    (void)signal_number;
    stop_requested = 1;
}

static void install_signal_handler(void) {
    signal(SIGINT, handle_signal);  
    signal(SIGTERM, handle_signal);
}

int main(int argc, char **argv) {
    ProgramArgs args;

    install_signal_handler();

    if (parse_args(argc, argv, &args) != 0) {
        return EXIT_FAILURE;
    }

    if (args.show_help) {
        print_help();
        return EXIT_SUCCESS;
    }
    if (args.mode == MODE_CLIENT) {                 // run client mode
        return run_client(&args);
    }
    if (args.mode == MODE_SERVER) {                 // run server mode
        return run_server(&args);
    }

    fprintf(stderr, "Error: invalid program mode\n");
    return EXIT_FAILURE;
}
