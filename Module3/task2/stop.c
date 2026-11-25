#include "stop.h"
#include <signal.h>
#include <time.h>

static volatile sig_atomic_t stopping;

static void handle_sigint(int signal_number)
{
    (void)signal_number;
    stopping = 1;
}

int install_stop_handler(void)
{
    struct sigaction action = {0};
    action.sa_handler = handle_sigint;
    sigemptyset(&action.sa_mask);
    return sigaction(SIGINT, &action, NULL);
}

bool stop_requested(void)
{
    return stopping != 0;
}
