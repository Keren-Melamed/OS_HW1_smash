#include <iostream>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include "Commands.h"
#include "signals.h"

int main(int argc, char *argv[]) {
    if (signal(SIGINT, ctrlCHandler) == SIG_ERR) {
        perror("smash error: failed to set ctrl-C handler");
    }

    struct sigaction sa;
    sa.sa_handler = alarmHandler; // Tie it to our function
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;     // Tells system calls to resume after being interrupted

    // Register our handler for SIGTSTP (Ctrl+Z)
    if (sigaction(SIGALRM, &sa, nullptr) < 0) {
        perror("smash error: failed to set alarm handler");
        return 1;
    }

    //TODO: setup sig alarm handler (timeout bonus)


    SmallShell &smash = SmallShell::getInstance();
    while (smash.getIsActive()) {
        std::string prompt = smash.getPromptMessage() + "> ";
        std::cout << prompt << std::flush;
        std::string cmd_line;
        if (!std::getline(std::cin, cmd_line)) { break; }
        smash.executeCommand(cmd_line.c_str());
    }
    return 0;
}