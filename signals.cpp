#include <iostream>
#include <signal.h>
#include "signals.h"
#include "Commands.h"

using namespace std;

void ctrlCHandler(int sig_num) {
    cout << "smash: got ctrl-C" << endl;
    int pid = SmallShell::getInstance().getCurrentForegroundPID();
    if (pid){
        if(kill(pid, 9) == -1){
            perror("smash error: kill failed");
            return;
        }
        cout << "smash: process " << pid << " was killed" << endl;
    }
}

void alarmHandler(int sig_num) {
    // TODO: Add your implementation **BONUS: timeout command**
}
