#include <iostream>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include "Commands.h"
#include "signals.h"

int main(int argc, char *argv[]) {
    struct sigaction sa_int;
    sa_int.sa_handler = ctrlCHandler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = SA_RESTART;
    if (sigaction(SIGINT, &sa_int, nullptr) == -1) {
        perror("smash error: sigaction failed");
    }

    struct sigaction sa;
    sa.sa_handler = alarmHandler; // Tie it to our function
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;     // Tells system calls to resume after being interrupted

    // Register our handler for SIGTSTP (Ctrl+Z)
    if (sigaction(SIGALRM, &sa, nullptr) < 0) {
        perror("smash error: sigaction failed");
        return 1;
    }

    //TODO: setup sig alarm handler (timeout bonus)


    SmallShell &smash = SmallShell::getInstance();
    while (smash.getIsActive()) {
        std::cout << smash.getPromptMessage() << "> " << std::flush;
        std::string cmd_line;
        while (!std::getline(std::cin, cmd_line)) {
            if (std::cin.eof()) {
                return 0;
            }
            std::cin.clear();
        }
        smash.executeCommand(cmd_line.c_str());
    }
    return 0;
}