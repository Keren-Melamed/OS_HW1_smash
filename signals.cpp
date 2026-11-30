#include <iostream>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <climits>
#include "signals.h"
#include "Commands.h"

using namespace std;

void ctrlCHandler(int sig_num) {
    cout << "smash: got ctrl-C" << std::endl;
    int pid = SmallShell::getInstance().getCurrentForegroundPID();
    if (pid){
        if(kill(pid, 9) == -1){
            perror("smash error: kill failed");
            return;
        }
        cout << "smash: process " << pid << " was killed" << std::endl;
    }
}

void alarmHandler(int sig_num) {
    std::cout<<"smash: got an alarm" <<std::endl;
    //find process whose deadline has passed
    //if still running, send SIGKILL, print timed out and remove from list
    //if others are still on the list, call alarm() for the next earliest deadline
    std::list<TimedJob>* timedcommands = SmallShell::getInstance().timed_commands;
    if(timedcommands == nullptr || timedcommands->empty()){
        return;
    }

    auto it = timedcommands->begin();
    int status;
    while (it != timedcommands->end()) {
        if (it->getRemainingTime() <= 0) {
            if (waitpid(it->pid, &status, WNOHANG) == 0) {
                kill(it->pid, SIGKILL);
                std::cout << "smash: " << it->raw_cmd_line << " timed out!" << std::endl;
            }
            it = timedcommands->erase(it);
        } else {
            ++it;
        }
    }
    
    if (timedcommands != nullptr && !timedcommands->empty()) {
        int min_time = INT_MAX;
        for (auto& cmd : *timedcommands) {
            int rem = cmd.getRemainingTime();
            if (rem < min_time) {
                min_time = rem;
            }
        }
        if (min_time <= 0) {
            min_time = 1;
        }
        alarm(min_time);
    }
    return;
}
