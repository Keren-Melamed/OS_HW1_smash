#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <iostream>
#include <vector>
#include <map>
#include <sstream>
#include <iomanip>
#include <sys/wait.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <iomanip>
#include <regex>
#include <fcntl.h>
#include <typeinfo>
#include <string>
#include <cstring>
#include <pwd.h>
#include <algorithm>
#include <cerrno>
#include "Commands.h"

//I added this to use PATH_MAX
#include <limits.h>


//for disk usage command
struct linux_dirent64 {
    unsigned long  d_ino;
    unsigned long  d_off;
    unsigned short d_reclen;
    unsigned char  d_type;
    char           d_name[];
};

using namespace std;

const std::string WHITESPACE = " \n\r\t\f\v";

extern char** environ;

#if 0
#define FUNC_ENTRY()  \
  cout << __PRETTY_FUNCTION__ << " --> " << endl;

#define FUNC_EXIT()  \
  cout << __PRETTY_FUNCTION__ << " <-- " << endl;
#else
#define FUNC_ENTRY()
#define FUNC_EXIT()
#endif

string _ltrim(const std::string &s) {
    size_t start = s.find_first_not_of(WHITESPACE);
    return (start == std::string::npos) ? "" : s.substr(start);
}

string _rtrim(const std::string &s) {
    size_t end = s.find_last_not_of(WHITESPACE);
    return (end == std::string::npos) ? "" : s.substr(0, end + 1);
}

string _trim(const std::string &s) {
    return _rtrim(_ltrim(s));
}

int _parseCommandLine(const char *cmd_line, char **args) {
    FUNC_ENTRY()
    int i = 0;
    std::istringstream iss(_trim(string(cmd_line)).c_str());
    for (std::string s; iss >> s;) {
        args[i] = (char *) malloc(s.length() + 1);
        memset(args[i], 0, s.length() + 1);
        strcpy(args[i], s.c_str());
        args[++i] = NULL;
    }
    return i;
    FUNC_EXIT()
}

bool _isBackgroundComamnd(const char *cmd_line) {
    const string str(cmd_line);
    return str[str.find_last_not_of(WHITESPACE)] == '&';
}

void _removeBackgroundSign(char *cmd_line) {
    const string str(cmd_line);
    // find last character other than spaces
    size_t idx = str.find_last_not_of(WHITESPACE);
    // if all characters are spaces then return
    if (idx == string::npos) {
        return;
    }
    // if the command line does not end with & then return
    if (cmd_line[idx] != '&') {
        return;
    }
    // replace the & (background sign) with space and then remove all tailing spaces.
    cmd_line[idx] = ' ';
    // truncate the command line string up to the last non-space character
    cmd_line[str.find_last_not_of(WHITESPACE, idx) + 1] = 0;
}

// TODO: Add your implementation for classes in Commands.h 

Command::Command(const char* cmd_line) {
    this->cmdLine = strdup(cmd_line);
    this->originalCmdLine = strdup(SmallShell::getInstance().getOrigCmdLine());
    char* cmdLineCopy = strdup(cmd_line);

    this->arguments = (char**)malloc((COMMAND_MAX_ARGS + 1) * sizeof(char*));
    memset(this->arguments, 0, (COMMAND_MAX_ARGS + 1) * sizeof(char*));

    if (cmdLineCopy[0] != '\0') {
        _removeBackgroundSign(cmdLineCopy);
        this->numOfArguments = _parseCommandLine(cmdLineCopy, this->arguments);
    } else {
        this->numOfArguments = 0;
    }

    free(cmdLineCopy);
}

Command::~Command(){
    for (int i = 0; i < this->numOfArguments; i++){
        free(this->arguments[i]);
    }
    free(this->arguments);
    free((void*)this->cmdLine);
}

pid_t Command::getSmashPid() const {
    //getpid is always successful
    return getpid();
}

const char* Command::getCmdLine(){
    return this->cmdLine;
}

ChangePromptCommand::ChangePromptCommand(const char* cmd_line): BuiltInCommand(cmd_line) {}

void ChangePromptCommand::execute(){
    std::string newPrompt;
    if (this->numOfArguments == 1){
        newPrompt = "smash";
    }
    else{
        newPrompt = std::string(this->arguments[1]);
    }
    SmallShell::getInstance().setPromptMessage(newPrompt);
}

PipeCommand::PipeCommand(const char* cmd_line) : Command(cmd_line){
    int pipePos = string(cmd_line).find("|");
    string firstCmdLine = string(cmd_line).substr(0, pipePos);
    int secondCmdLinePos = pipePos + 1;
    if (cmd_line[pipePos + 1] == '&'){
        this->isStdErr = true;
        secondCmdLinePos += 1;
    }
    string secondCmdLine = string(cmd_line).substr(secondCmdLinePos);
    this->firstCmd = SmallShell::getInstance().CreateCommand(firstCmdLine.c_str());
    this->secondCmd = SmallShell::getInstance().CreateCommand(secondCmdLine.c_str());
}

PipeCommand::~PipeCommand(){
    delete this->firstCmd;
    delete this->secondCmd;
}

void PipeCommand::execute(){
    int cmdPipe[2];
    if (pipe(cmdPipe) == -1){
        perror("smash error: pipe failed");
        return;
    }
    cout << flush;
    pid_t pid1 = fork();
    if (pid1 < 0){
        perror("smash error: fork failed");
        close(cmdPipe[0]);
        close(cmdPipe[1]);
        return;
    }
    if (pid1 == 0){ //First child reads (second command)
        setpgrp();
        close(cmdPipe[1]);
        if(dup2(cmdPipe[0], 0) == -1){
            perror("smash error: dup2 failed");
            exit(1);
        }
        close(cmdPipe[0]);
        //maybe execvp here?
        this->secondCmd->execute();
        exit(0);
    }
    else {
        cout << flush;
        pid_t pid2 = fork();
        if (pid2 < 0) {
            perror("smash error: fork failed");
            close(cmdPipe[0]);
            close(cmdPipe[1]);
            return;
        }
        if (pid2 == 0){ //Second child writes
            setpgrp();
            close(cmdPipe[0]);
            int writeFd = this->isStdErr ? 2 : 1;
            if(dup2(cmdPipe[1], writeFd) == -1){
                perror("smash error: dup2 failed");
                close(cmdPipe[1]);
                exit(1);
            }
            close(cmdPipe[1]);
            this->firstCmd->execute();
            exit(0);
        }
        else{
            close(cmdPipe[0]);
            close(cmdPipe[1]);
            if(waitpid(pid2, NULL, 0) == -1){
                perror("smash error: waitpid failed");
                return;
            }
            if(waitpid(pid1, NULL, 0) == -1){
                perror("smash error: waitpid failed");
                return;
            }
        }
    }
}

ExternalCommand::ExternalCommand(const char* cmd_line) : Command(cmd_line){
    this->isBackground = _isBackgroundComamnd(this->cmdLine);
}

void ExternalCommand::execute(){

    JobsList* jobs = SmallShell::getInstance().getJobsListPointer();
    size_t pos_wildcard1 = string(this->cmdLine).find('*');
    size_t pos_wildcard2 = string(this->cmdLine).find('?');
    pid_t pid = fork();
    if (pid < 0){
        perror("smash error: fork failed");
        return;
    }
    if (pid == 0){
        setpgrp();
        if (pos_wildcard1 == string::npos && pos_wildcard2 == string::npos){
            if(execvp(this->arguments[0], this->arguments)==-1){
                perror("smash error: execvp failed");
                _exit(1);
            }

        }
        else{
            char* cmdLineCopy = strdup(this->cmdLine);
            _removeBackgroundSign(cmdLineCopy);
            if(execl("/bin/bash", "bash", "-c", cmdLineCopy, (char*)nullptr)==-1){
                perror("smash error: execl failed");
                _exit(1);
            }

        }
    }
    else{
        TimedJob curr = SmallShell::getInstance().curr_timeout;
        if (curr.inner_command != "") {
            curr.pid = pid;
            SmallShell::getInstance().addTimedCommand(curr);
        }

        if (this->isBackground){
            if (jobs != nullptr) {
                Command* copy = new ExternalCommand(this->cmdLine);
                jobs->addJob(copy, pid);
            }
        }
        else{
            SmallShell::getInstance().setCurrentForegroundPID(pid);

            int status;
            if (waitpid(pid, &status, WUNTRACED) < 0) {
                perror("smash error: waitpid failed");
                SmallShell::getInstance().setCurrentForegroundPID(0);
                return;
            }

            if (WIFSTOPPED(status)) {
                if (jobs != nullptr) {
                    Command* copy = new ExternalCommand(this->cmdLine);
                    jobs->addJob(copy, pid);

                    int last_id = jobs->getLastJob()->jobID;
                    JobsList::JobEntry* entry = jobs->getJobById(last_id);
                    if (entry != nullptr) {
                        entry->isStopped = true;
                    }
                }
            }
            else{
                SmallShell::getInstance().RemoveTimedCommand(pid);
            }
            SmallShell::getInstance().setCurrentForegroundPID(0);
        }
    }
}

int Command::isNumber(string arg){
    bool isNumber = !arg.empty(); 

    for (char c : arg) {
        if (!std::isdigit(c)) {
            isNumber = false;
            break;
        }
    }

    if (isNumber) {
        return std::stoi(arg);
    }

    else{
        return -1;
    }
}

char** Command::removeAmpersandFromArguments() {
    if (this->cmdLine == nullptr) {
        char** empty_args = (char**) malloc(sizeof(char*));
        empty_args[0] = nullptr;
        this->numOfArguments = 0; // Explicitly set to 0 safely
        return empty_args;
    }
    
    char writable_cmd[COMMAND_MAX_LENGTH];
    std::strncpy(writable_cmd, this->cmdLine, sizeof(writable_cmd) - 1);
    writable_cmd[sizeof(writable_cmd) - 1] = '\0';

    const std::string str(writable_cmd);
    if ((str.find(" &") != std::string::npos)) {
        this->numOfArguments--;
    }
    unsigned int idx = str.find_last_not_of(WHITESPACE);

    if (idx != std::string::npos && writable_cmd[idx] == '&') {
        writable_cmd[idx] = ' ';
        writable_cmd[str.find_last_not_of(WHITESPACE, idx) + 1] = 0;
    }
    char **clean_args = (char **) malloc(COMMAND_MAX_ARGS * sizeof(char *));
    std::memset(clean_args, 0, COMMAND_MAX_ARGS * sizeof(char *));

    this->numOfArguments = _parseCommandLine(writable_cmd, clean_args);
    return clean_args;
}

char** Command::getArguments(){
    return this->arguments;
}

void Command::SetAsTimeout(){
    this->timeout=true;
}

bool Command::getTimeout(){
    return this->timeout;
}

std::string Command::printableCommand() {
    return std::string(this->originalCmdLine);
}

EmptyCommand::EmptyCommand(const char *cmd_line) : Command(cmd_line) {}

void EmptyCommand::execute() {}

ShowPidCommand::ShowPidCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}

void ShowPidCommand::execute() {
    //getpid is always successful
    std::cout << "smash pid is " << getSmashPid() << std::endl;
}

GetCurrDirCommand::GetCurrDirCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}

void GetCurrDirCommand::execute(){
    char buffer[PATH_MAX];
    if(getcwd(buffer, sizeof(buffer))== nullptr){
        perror("smash error: getcwd failed");
        return;
    };
    std::cout << buffer << std::endl;
}

ChangeDirCommand::ChangeDirCommand(const char *cmd_line, char **plastPwd) :
BuiltInCommand(cmd_line), previousPWD(plastPwd) {}

void ChangeDirCommand::execute() {
    //No arguments - no effect
    if (this->numOfArguments == 1) {
        return;
    } else if (this->numOfArguments == 2) {
        //Not NULL for sure
        char* arg = this->arguments[1];
        //Backup the current directory
        char currentPath[PATH_MAX];
        //getcwd returns NULL if fails.
        if (!(getcwd(currentPath, PATH_MAX))) {
            perror("smash error: getcwd failed");
            return;
        }
        char* currentPathPointer = strdup(currentPath);
        if (strcmp(arg, "-") == 0) {
            //The previous directory exists (not null)
            if (*this->previousPWD) {
                //Change directory to the previous directory
                //If chdir fails, -1 is returned.
                if (chdir(*this->previousPWD) == -1) {
                    perror("smash error: chdir failed");
                    return;
                }
            } else {
                //no previous PWD! ERROR!
                std::cerr << "smash error: cd: OLDPWD not set" << std::endl;
                return;
            }
        } else {
            //Change directory to the new given one
            //If chdir fails, -1 is returned.
            if (chdir(arg) == -1) {
                perror("smash error: chdir failed");
                return;
            }
        }
        //Set the previous directory as the directory we were in before executing
        free(*this->previousPWD);
        *this->previousPWD = currentPathPointer;
    } else {
        //too many arguments (more than 1)
        std::cerr << "smash error: cd: too many arguments" << std::endl;
        return;
    }
}

JobsCommand::JobsCommand(const char *cmd_line) : BuiltInCommand(cmd_line){
    this->jobs = SmallShell::getInstance().getJobsListPointer();
}

void JobsCommand::execute(){
    this->jobs->printJobsList();
}

AliasCommand::AliasCommand(const char *cmd_line) : BuiltInCommand(cmd_line){}

void AliasCommand::execute(){
    if (this->numOfArguments == 1){
        SmallShell::getInstance().printAliases();
    }
    else{
        std::regex arg_pattern("^alias [a-zA-Z0-9_]+='[^']*'$");
        if (!std::regex_match(this->cmdLine, arg_pattern)){ //check is in correct format
            std::cerr << "smash error: alias: invalid alias format" << endl;
            return;
        }
        int pos = std::string(this->arguments[1]).find('=');
        std::string alias = std::string(this->arguments[1]).substr(0, pos);
        Command* tmp=SmallShell::getInstance().CreateCommand(alias.c_str());
        if(dynamic_cast<ExternalCommand*>(tmp) == nullptr || SmallShell::getInstance().isAlias(alias)){ //check isn't builtin
            std::cerr << "smash error: alias: " << alias << " already exists or is a reserved command" << endl;
            delete tmp;
            return;
        } 
        else{
            pos = std::string(this->cmdLine).find('=');
            std::string aliasCmdLine = std::string(this->cmdLine).substr(pos + 1);
            aliasCmdLine.erase(std::remove(aliasCmdLine.begin(), aliasCmdLine.end(), '\''), aliasCmdLine.end());
            Command* cmd = SmallShell::getInstance().CreateCommand(aliasCmdLine.c_str());
            SmallShell::getInstance().addAlias(alias, cmd);
            delete tmp;
            delete cmd;
        }
    }
}

UnSetEnvCommand::UnSetEnvCommand(const char *cmd_line) : BuiltInCommand(cmd_line) {}

void UnSetEnvCommand::execute(){
    if (this->numOfArguments == 1){
        cerr << "smash error: unsetenv: not enough arguments" << std::endl;
        return;
    }
    std::string smashPid = std::to_string(this->getSmashPid());
    std::string envPath = "/proc/" + smashPid + "/environ";
    int fd = open(envPath.c_str(), O_RDONLY);
    if (fd == -1){
        perror("smash error: open failed");
        return;
    }
    string content;
    char buffer[4096];
    ssize_t len = 0;
    while((len = read(fd, buffer, sizeof(buffer))) > 0){
        content.append(buffer, len);
    }
    if (len == -1){
        perror("smash error: read failed");
        close(fd);
        return;
    }
    close(fd);
    std::vector<std::string> envVars;
    istringstream ss(content);
    std::string envVar;
    //Get environment variables
    while(getline(ss, envVar, '\0')){
        size_t pos = envVar.find('=');
        if (pos != string::npos){
            envVars.push_back(envVar.substr(0, pos));
        }
    }
    for(int i = 1; i < this->numOfArguments; i++){
        if(std::find(envVars.begin(), envVars.end(), this->arguments[i]) == envVars.end()){
            std::cerr << "smash error: unsetenv: " << this->arguments[i] << " does not exist" << std::endl;
            return;
        }
        int varLen = strlen(this->arguments[i]);
        for(int j = 0; environ[j] != nullptr; j++){
            if(strncmp(environ[j], this->arguments[i], varLen) == 0 && environ[j][varLen] == '='){
                for(int k = j; environ[k] != nullptr; k++){
                    environ[k] = environ[k+1];
                }
                break;
            }
        }
    }
}

UnAliasCommand::UnAliasCommand(const char *cmd_line) : BuiltInCommand(cmd_line){}

void UnAliasCommand::execute(){

    if(numOfArguments == 1){
        std::cerr << "smash error: unalias: not enough arguments" << std::endl;
        return;
    }

    for(int i = 1; arguments[i] != nullptr; i++){

        string arg(arguments[i]);

        if(SmallShell::getInstance().isAlias(arg)){
            SmallShell::getInstance().removeAlias(arg);
        }
        else{
            std::cerr << "smash error: unalias: " << arg << " alias does not exist" << std::endl;
            return;
        }
    }
    return;
}

WhoAmICommand::WhoAmICommand(const char* cmd_line) : Command(cmd_line){}

void WhoAmICommand::execute(){
    uid_t uid = geteuid();
    int fd = open("/etc/passwd", O_RDONLY);
    if (fd == -1){
        perror("smash error: open failed");
        return;
    }
    string content;
    char buffer[4096];
    ssize_t sizeRead = 0;
    while((sizeRead = read(fd, buffer, sizeof(buffer))) > 0){
        content.append(buffer, sizeRead);
    }
    if (sizeRead == -1){
        perror("smash error: read failed");
        close(fd);
        return;
    }
    close(fd);
    istringstream file_stream(content);
    string line;
    while(getline(file_stream, line)){
        istringstream lineStream(line);
        string field;
        vector<string> fields;
        while (getline(lineStream, field, ':')){
            fields.push_back(field);
        }
        if (fields.size() >= 6 && fields[2] == to_string(uid)){
            cout << fields[0] << endl << fields[2] << endl << fields[3] << endl << fields[5] << endl;
            return;
        }
    }
}

JobsList::JobEntry::JobEntry(int jobID, Command *job_command, pid_t pid){
    this->jobID = jobID;
    this->job_command = job_command;
    this->pid = pid;
}

void JobsList::JobEntry::printJobEntry(){
    if(this->job_command == nullptr){
        return;
    }

    string cmd = this->job_command->printableCommand();

    std::cout<< "[" << this->jobID <<"] " << cmd << endl;
}

JobsList::JobsList(){
    this->jobs_list = new std::list<JobEntry>();
    numOfJobs = 0;
}

JobsList::~JobsList() {
    if (this->jobs_list != nullptr) {
        for (auto& entry : *(this->jobs_list)) {
            if (entry.job_command != nullptr) {
                delete entry.job_command;
                entry.job_command = nullptr;
            }
        }
        delete this->jobs_list;
        this->jobs_list = nullptr;
    }
}

void JobsList::addJob(Command *cmd, pid_t processID, bool isStopped){
    if(this->jobs_list == nullptr){
        return;
    }

    this->removeFinishedJobs();
    this->numOfJobs = this->jobs_list->size();

    if(this->jobs_list->empty()){
        JobEntry entry(1, cmd, processID);
        entry.isStopped = isStopped;
        this->jobs_list->push_back(entry);
        this->numOfJobs = 1;
    }
    else{
        JobEntry entry(this->getLastJob()->jobID + 1, cmd, processID);
        entry.isStopped = isStopped;
        this->jobs_list->push_back(entry);
        this->numOfJobs++;
    }
}

void JobsList::printJobsList(){
    if(this->jobs_list == nullptr){
        return;
    }

    this->removeFinishedJobs();

    for(auto& entry : *(this->jobs_list)){
        if(entry.job_command != nullptr){
            entry.printJobEntry();
        }
    }
    return;
}

JobsList::JobEntry* JobsList::getJobById(int jobId){
    for(auto& entry : *(this->jobs_list)){
        if(entry.jobID == jobId){
            return &entry;
        }
    }
    return nullptr;
}

void JobsList::removeJobById(int jobId){
    if (this->jobs_list == nullptr || this->jobs_list->empty()) {
        return;
    }
    auto it = this->jobs_list->begin();
    while (it != this->jobs_list->end()) {
        if (it->jobID == jobId) {
            if (it->job_command != nullptr) {
                delete it->job_command;
                it->job_command = nullptr;
            }

            it = this->jobs_list->erase(it);
            this->numOfJobs--;

            return;
        }
        else {
            ++it;
        }
    }
}

JobsList::JobEntry* JobsList::getLastJob(){
    if (this->jobs_list == nullptr || this->jobs_list->empty()) {
        return nullptr;
    }
    return &(this->jobs_list->back());
}

void JobsList::killAllJobs(){
    if(this->jobs_list == nullptr){
        return;
    }

    for(auto& entry : *(this->jobs_list)){
        if(kill(entry.pid, SIGKILL) == -1){
            perror("smash error: kill failed");
            return;
        }
        std::cout << entry.pid << ": " << entry.job_command->printableCommand() << endl;
    }
    return;

}

void JobsList::removeFinishedJobs() {
    if (this->jobs_list == nullptr || this->jobs_list->empty()) {
        return;
    }

    auto it = this->jobs_list->begin();

    while (it != this->jobs_list->end()) {
        int status;

        // Non-blocking check on the job's PID.
        // WNOHANG: Returns 0 immediately if the child has no new state updates.
        // WUNTRACED: Reports if a child process was paused (e.g., Ctrl+Z or SIGSTOP).
        // WCONTINUED: Reports if a paused child was resumed (e.g., SIGCONT).
        pid_t result = waitpid(it->pid, &status, WNOHANG);

        if (result == 0) {
            ++it;
        }
        else if (result == it->pid) {
            if (WIFEXITED(status) || WIFSIGNALED(status)) { //exit or SIGKILLed
                SmallShell::getInstance().RemoveTimedCommand(it->pid);
                if (it->job_command != nullptr) {
                    delete it->job_command;
                    it->job_command = nullptr;
                }
                it = this->jobs_list->erase(it);
                this->numOfJobs--;

            }

            else {
                ++it;
            }
        }

        else if (result == -1) { //process doesnt exist
            if (errno == ECHILD) {
                ++it;
                continue;
            }
            SmallShell::getInstance().RemoveTimedCommand(it->pid);
            if (it->job_command != nullptr) {
                delete it->job_command;
                it->job_command = nullptr;
            }
            it = this->jobs_list->erase(it);
            this->numOfJobs--;
        }
    }
}

ForegroundCommand::ForegroundCommand(const char *cmd_line) : BuiltInCommand(cmd_line){}

void ForegroundCommand::execute(){
    JobsList::JobEntry* job = nullptr;
    JobsList* jobs = SmallShell::getInstance().getJobsListPointer();

    if(arguments == nullptr || this->numOfArguments > 2){
        std::cerr << "smash error: fg: invalid arguments" <<endl;
        return;
    }

    else if(arguments[1] == nullptr){
        if(jobs == nullptr || jobs->numOfJobs == 0){
            std::cerr << "smash error: fg: jobs list is empty" <<endl;
            return;
        }
        job = jobs->getLastJob();
    }


    else{
        int value = this->isNumber(arguments[1]);

        if(value == -1){
            std::cerr << "smash error: fg: invalid arguments" <<endl;
            return;
        }

        job = jobs->getJobById(value);
        if(job == nullptr){
            std::cerr << "smash error: fg: job-id " << value << " does not exist" << endl;
            return;
        }

    }

    if(job != nullptr){
        std::cout << job->job_command->printableCommand()<< " " << job->pid << endl;

        if(kill(job->pid, SIGCONT) < 0){
            perror("smash error: kill failed");
            return;
        }

        SmallShell::getInstance().setCurrentForegroundPID(job->pid);
        int status;

        if(waitpid(job->pid, &status, WUNTRACED) < 0) {
            perror("smash error: waitpid failed");
        }

        if(WIFSTOPPED(status)){
            job->isStopped = true;
        }

        else{
            SmallShell::getInstance().RemoveTimedCommand(job->pid);
            jobs->removeJobById(job->jobID);
        }

        SmallShell::getInstance().setCurrentForegroundPID(0);
    }

}

KillCommand::KillCommand(const char *cmd_line) : BuiltInCommand(cmd_line){}

void KillCommand::execute() {

    if (arguments[1] == nullptr || arguments[2] == nullptr || arguments[3] != nullptr) {
        std::cerr << "smash error: kill: invalid arguments" << std::endl;
        return;
    }

    std::string sig_str(arguments[1]);
    if (sig_str.empty() || sig_str[0] != '-') {
        std::cerr << "smash error: kill: invalid arguments" << std::endl;
        return;
    }

    std::string sig_num = sig_str.substr(1);
    std::string job_id(arguments[2]);

    if (sig_num.empty() || this->isNumber(sig_num) == -1 || this->isNumber(job_id) == -1) {
        std::cerr << "smash error: kill: invalid arguments" << std::endl;
        return;
    }

    int signum = this->isNumber(sig_num);
    int jobID = this->isNumber(job_id);

    JobsList::JobEntry* job = SmallShell::getInstance().getJobsListPointer()->getJobById(jobID);

    if(job == nullptr){
        std::cerr << "smash error: kill: job-id "<< jobID <<" does not exist" << endl;
        return;
    }

    pid_t pid = job->pid;
    if(kill(pid, signum) == -1){
        perror("smash error: kill failed");
        return;
    }

    if (signum == SIGSTOP || signum == SIGTSTP) {
        job->isStopped = true;
    }
    else if (signum == SIGCONT) {
        job->isStopped = false; // It has resumed running!
    }

    std::cout << "signal number " << signum << " was sent to pid " << pid <<endl;

}

QuitCommand::QuitCommand(const char* cmd_line, JobsList* jobs): BuiltInCommand(cmd_line){
    this->jobs = jobs;
}

void QuitCommand::execute(){
    if (this->numOfArguments > 1){
        if (string(this->arguments[1]) == "kill"){
            this->jobs->removeFinishedJobs();
            std::cout << "smash: sending SIGKILL signal to " << this->jobs->jobs_list->size() << " jobs:" << std::endl;
            this->jobs->killAllJobs();
        }
    }
    SmallShell::getInstance().setIsActive(false);
}

GetFileTypeCommand::GetFileTypeCommand(const char *cmd_line) : BuiltInCommand(cmd_line){}

void GetFileTypeCommand::execute(){

    if (this->numOfArguments != 2) {
        std::cerr <<"smash error: getfiletype: invalid arguments"<<endl;
        return;
    }

    const char* path = this->arguments[1];
    struct stat sb;
    if(lstat(path, &sb) ==-1){
        perror("smash error: lstat failed");
        return;
    }

    std::string type;
    if(S_ISREG(sb.st_mode)){
        type = "regular file";
    }

    else if(S_ISDIR(sb.st_mode)){
        type = "directory";
    }

    else if(S_ISCHR(sb.st_mode)){
        type = "character device";
    }

    else if(S_ISBLK(sb.st_mode)){
        type = "block device";
    }

    else if(S_ISFIFO(sb.st_mode)){
        type = "FIFO";
    }

    else if(S_ISLNK(sb.st_mode)){
        type = "symbolic link";
    }

    else if(S_ISSOCK(sb.st_mode)){
        type = "socket";
    }
    else{
        std::cerr <<"smash error: getfiletype: invalid arguments"<<endl;
        return;
    }

    long long size = sb.st_size;

    std::cout<<path<<"'s type is \""<< type <<"\" and takes up " << size << " bytes"<<endl;
    return;
}

DiskUsageCommand::DiskUsageCommand(const char *cmd_line) : Command(cmd_line), inBackground(false) {
    std::string last_arg(arguments[this->numOfArguments-1]);
    if(!last_arg.empty()){
        //Case 1 - spaces around &, so it is saved as an argument. Change num of arguments.
        if (last_arg == "&") {
            this->inBackground = true;
            free(this->arguments[numOfArguments-1]);
            this->numOfArguments--;
        //Case 2 - /home/student&. Remove the & so the path will be valid.
        } else if (last_arg.back() == '&') {
            this->inBackground = true;
            int index = this->numOfArguments - 1;
            size_t length = strlen(this->arguments[index]);
            this->arguments[index][length-1] = '\0';
        }
    }
}

unsigned long DiskUsageCommand::calculateDiskSpace(const std::string &path) { ////CHANGED NOW
    //We will use this struct to get information about the path
    struct stat stFile;
    //With lstat we fill the stFile stat struct
    if (lstat(path.c_str(), &stFile) == -1) {
        perror("smash error: lstat failed");
        return 0;
    }
    //We will sum the number of blocks (blocks are the actual space the file takes on the disk
    //If the current file is a directory, we should traverse and sum it's blocks.
    if (!S_ISDIR(stFile.st_mode)) {
        return stFile.st_blocks;
    }
    //Else, the file is a directory, we need to calculate the disk space of the directory as well
    unsigned long blocksSum = stFile.st_blocks;
    //Make sure we open a directory
    int directoryFD = open(path.c_str(), O_RDONLY | O_DIRECTORY);
    if (directoryFD == -1) {
        perror("smash error: open failed");
        return blocksSum;
    }
    //Buffer to save information from the directory
    char buffer[4096];
    //Keep going until we go over all of the files
    while (true) {
        //With getdents system call we can get information about the file.
        //It does not have a system call format like fork, so we use syscall.
        long bytesRead = syscall(SYS_getdents64, directoryFD, buffer, sizeof(buffer));
        if (bytesRead == -1) {
            perror("smash error: getdents64 failed");
            close(directoryFD);
            return blocksSum;
        }
        //We are done reading everything! so we read 0 bytes with getdents.
        if (bytesRead == 0) {
            break;
        }
        //Save the current position - on the buffer all the files' paths are saved
        long currentPosition = 0;
        while (currentPosition < bytesRead) {
            struct linux_dirent64* currentFile = (struct linux_dirent64*) (buffer + currentPosition);
            std::string currentFileName = currentFile->d_name;
            //Skip checking . or .. and avoid calculating every file on the computer!
            if (currentFileName == "." || currentFileName == "..") {
                //Move to the next file. reclen is the length of the current file.
                currentPosition += currentFile->d_reclen;
                continue;
            }
            std::string currentFilePath = path + "/" + currentFileName;
            //Call recursively
            blocksSum += calculateDiskSpace(currentFilePath);
            //Go to the next file
            currentPosition += currentFile->d_reclen;
        }
    }
    if (close(directoryFD) == -1) {
        perror("smash error: close failed");
        return blocksSum;
    }
    return blocksSum;
}

void DiskUsageCommand::execute() {
    if (numOfArguments > 2) {
        std::cerr << "smash error: du: too many arguments" << std::endl;
        return;
    }
    //Will hold the path we need to calculate.
    //We got no arguments, so calculate for the current folder
    if (numOfArguments == 1) {
        pathToDU = '.';
    }
    //We got an argument!
    else {
        pathToDU = arguments[1];
    }
    //If we need to run this in the bg
    if (this->inBackground) {
        pid_t sonPid = fork();
        if (sonPid == -1) {
            perror("smash error: fork failed");
            return;
        }
        //We are the son
        else if (sonPid == 0) {
            setpgrp();
            unsigned long blocksTotal = calculateDiskSpace(pathToDU);
            //Round up the result as required
            unsigned long result = (blocksTotal + 1) / 2;
            std::cout << "Total disk usage: " << result << " KB" << std::endl;
            exit(0);
        
        //Father. Add job to job list!
        } else {
            TimedJob curr = SmallShell::getInstance().curr_timeout;
            if (curr.inner_command != "") {
                curr.pid = sonPid;
                SmallShell::getInstance().addTimedCommand(curr);
            }
            Command *copy = new DiskUsageCommand(this->cmdLine);
            SmallShell::getInstance().getJobsListPointer()->addJob(copy, sonPid);
            return;
        }
    //The command should run in the foreground
    } else {
        unsigned long blocksTotal = calculateDiskSpace(pathToDU);
        //Round up the result as required
        unsigned long result = (blocksTotal + 1) / 2;
        std::cout << "Total disk usage: " << result << " KB" << std::endl;
    }
}

RedirectionCommand::RedirectionCommand(const char *cmd_line, bool isAppend) :
Command(cmd_line), append(isAppend) {
    string line(cmd_line);
    //rd = redirection ==== >>
    size_t rdIndex = line.find('>');
    string firstHalf = line.substr(0, rdIndex);
    string commandToExecute = _trim(firstHalf);
    this->commandUntilRedirection = commandToExecute;
    //for > we add 1 to go over that character
    rdIndex++;
    //If we have >>, the second half will begin 2 places after rdIndex
    if (this->append) {
        rdIndex++;
    }
    string secondHalf = line.substr(rdIndex);
    string newOutput = _trim(secondHalf);
    //If we have &, we should ignore it. So remove it.
    if (!newOutput.empty() && newOutput.back() == '&') {
        newOutput.pop_back();
        newOutput = _trim(newOutput);
    }
    this->newOutputChannel = newOutput;
}

void RedirectionCommand::execute() {///CHANGED NOW
    //Backup cout. cout will always be index 1 on the FDT!
    int stdCOutFDSafe = dup(1);
    if (stdCOutFDSafe == -1) {
        perror("smash error: dup failed");
        return;
    }
    int newOutputFD;
    if (this->append) {
        //We use open with append settings. 0666 means writing and reading permissions for everyone
        newOutputFD = open(this->newOutputChannel.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0666);
    }
    else {
        //TRUNC is for override.
        newOutputFD = open(this->newOutputChannel.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    }
    if (newOutputFD == -1) {
        perror("smash error: open failed");
        if (close(stdCOutFDSafe) == -1) {
            perror("smash error: close failed");
        }
        return;
    }
    //We now define the cout to be the new output file.
    //After this line, FDT[1] will be the new output FD!
    cout << flush;
    int replacementResult = dup2(newOutputFD, 1);
    if (replacementResult == -1) {
        perror("smash error: dup2 failed");
        //If dup2 failed, we should close the other FDs we created!
        if (close(stdCOutFDSafe) == -1) {
            perror("smash error: close failed");
        }
        if (close(newOutputFD) == -1) {
            perror("smash error: close failed");
        }
        return;
    }
    //Close newOutputFD. We already have a copy on FDT[1]...
    if (close(newOutputFD) == -1) {
        perror("smash error: close failed");
        return;
    }
    //Execute the command. We pass it the part until < or <<
    SmallShell::getInstance().executeCommand(this->commandUntilRedirection.c_str());
    //We put cout back on FDT[1].
    cout << flush;
    if (dup2(stdCOutFDSafe, 1) == -1) {
        perror("smash error: dup2 failed");
        return;
    }
    //Close the cout copy fd!
    if (close(stdCOutFDSafe) == -1) {
        perror("smash error: close failed");
        return;
    }
}


TimeoutCommand::TimeoutCommand(const char *cmd_line) : Command(cmd_line){
    this->timeout = true;
}

void TimeoutCommand::execute(){
    if(this->numOfArguments < 3){
        std::cerr << "smash error: timeout: invalid arguments" << std::endl;
        return;
    }

    int dur = isNumber(this->arguments[1]);
    if (dur <= 0){
        std::cerr << "smash error: timeout: invalid arguments" << std::endl;
        return;
    }

    std::string raw = _trim(std::string(this->cmdLine)); // strip leading spaces before "timeout"
    std::string s= raw;

    //Skip "timeout"
    size_t pos = s.find_first_of(WHITESPACE);
    if (pos != std::string::npos) {
        s = _ltrim(s.substr(pos)); // now starts at <duration>
    }

    //Skip <duration>
    std::string inner_cmd;
    pos = s.find_first_of(WHITESPACE);
    if (pos != std::string::npos) {
        inner_cmd = _ltrim(s.substr(pos)); // everything after <duration>, left-trimmed
    } 

    if (inner_cmd.empty() || inner_cmd == "&"){
        std::cerr << "smash error: timeout: invalid arguments" << std::endl;
        return;
    }

    TimedJob job;
    job.raw_cmd_line = raw;
    job.inner_command = inner_cmd;
    job.duration = dur;
    job.start_time = time(nullptr);

    TimedJob prev_timeout = SmallShell::getInstance().curr_timeout;
    SmallShell::getInstance().curr_timeout =job;
    SmallShell::getInstance().executeCommand(inner_cmd.c_str());
    SmallShell::getInstance().curr_timeout = prev_timeout;
}


SmallShell::SmallShell() {
    this->jobs = new JobsList();
    this->timed_commands = new std::list<TimedJob>();
}

SmallShell::~SmallShell() {
    // TODO: add your implementation
    delete this->OLDPWD;
    delete this->jobs;
    delete this->timed_commands;
}


/**
* Creates and returns a pointer to Command class which matches the given command line (cmd_line)
*/
Command *SmallShell::CreateCommand(const char *cmd_line) { ///CHANEGED NOW
    
    if (this->curr_timeout.raw_cmd_line.empty()) {
        this->currOrigCmdLIne = strdup(cmd_line);
    }
    const string DELIMS = WHITESPACE + "><|&";
    string cmd_s = _trim(string(cmd_line));
    string firstWord = cmd_s.substr(0, cmd_s.find_first_of(DELIMS));

    if ((firstWord.compare("alias") == 0 || firstWord.compare("alias&") == 0) && cmd_s.find('=') != std::string::npos) {
        return new AliasCommand(cmd_line);
    }
    string expanded_cmd_str ="";

    if (!this->aliases.empty() && firstWord.compare("alias") != 0) {
        if(isAlias(firstWord)){
            string alias_value = getAliasCmdByName(firstWord);
            string rest_of_line = "";

            size_t first_space_pos = cmd_s.find_first_of(DELIMS);
            if(first_space_pos != string::npos){
                rest_of_line = cmd_s.substr(first_space_pos);
            }

            expanded_cmd_str = alias_value + rest_of_line;
            cmd_line = expanded_cmd_str.c_str();
            cmd_s = _trim(expanded_cmd_str);
            firstWord = cmd_s.substr(0, cmd_s.find_first_of(DELIMS));
        }
    }

    if (cmd_s.empty()) {
        return new EmptyCommand(cmd_line);
    }
    
    //We found < so we have either < or <<. Either way, it's I/O redirection.
    if (cmd_s.find(">>") != std::string::npos) {
        return new RedirectionCommand(cmd_line, true);
    }
    else if (cmd_s.find('>') != std::string::npos) {
        return new RedirectionCommand(cmd_line, false);
    }
    
    
    //We found | so we have either | or |&. Either way, it's Pipe command.
    if (cmd_s.find("|&") != std::string::npos) {
        return new PipeCommand(cmd_line);
    }
    else if (cmd_s.find('|') != std::string::npos) {
        return new PipeCommand(cmd_line);
    }
    
    if (firstWord.compare("chprompt") == 0 || firstWord.compare("chprompt&") == 0 || firstWord.compare("chprompt &") == 0){
        return new ChangePromptCommand(cmd_line);
    }
    else if(firstWord.compare("alias") == 0 || firstWord.compare("alias&") == 0 || firstWord.compare("alias &") == 0){
        return new AliasCommand(cmd_line);
    }
    
    else if (firstWord.compare("showpid") == 0 || firstWord.compare("showpid&") == 0 || firstWord.compare("showpid &") == 0){
        return new ShowPidCommand(cmd_line);
    }
    else if (firstWord.compare("pwd") == 0 || firstWord.compare("pwd&") == 0) {
        return new GetCurrDirCommand(cmd_line);
    }
    //& can come after the last argument (if there are any)
    else if (firstWord.compare("cd") == 0 || firstWord.compare("cd&") == 0) {
      return new ChangeDirCommand(cmd_line, this->oldPwdPointer());
    }
    else if (firstWord.compare("unsetenv") == 0 || firstWord.compare("unsetenv&") == 0) {
        return new UnSetEnvCommand(cmd_line);
    }

    else if (firstWord.compare("unalias") == 0) {
        return new UnAliasCommand(cmd_line);
    }
    else if (firstWord.compare("jobs") == 0 || firstWord.compare("jobs&") == 0) {
        return new JobsCommand(cmd_line);
    }
    else if (firstWord.compare("kill") == 0) {
        return new KillCommand(cmd_line);
    }
    else if (firstWord.compare("quit") == 0 || firstWord.compare("quit&") == 0) {
        return new QuitCommand(cmd_line, this->jobs);
    }
    else if (firstWord.compare("fg") == 0) {
        return new ForegroundCommand(cmd_line);
    }
    else if (firstWord.compare("du") == 0 || firstWord.compare("du&") == 0) {
        return new DiskUsageCommand(cmd_line);
    }
    
    else if (firstWord.compare("whoami") == 0 || firstWord.compare("whoami&") == 0) {
        return new WhoAmICommand(cmd_line);
    }
    
    else if (firstWord.compare("getfiletype") == 0 || firstWord.compare("getfiletype&") == 0) {
        return new GetFileTypeCommand(cmd_line);
    }
    else if (firstWord.compare("timeout") == 0 || firstWord.compare("timeout&") == 0) {
        return new TimeoutCommand(cmd_line);
    }

    else {
        return new ExternalCommand(cmd_line);
    }

    return nullptr;
}


void SmallShell::executeCommand(const char *cmd_line) {
    this->jobs->removeFinishedJobs();
    Command* cmd = CreateCommand(cmd_line);
    if(cmd != nullptr){
        cmd->execute();
        delete cmd;
    }
}

bool SmallShell::getIsActive(){
    return this->isActive;
}

void SmallShell::setIsActive(bool isActive){
    this->isActive = isActive;
}

std::string SmallShell::getPromptMessage(){
    return this->prompt;
}

void SmallShell::setPromptMessage(std::string newPrompt){
    this->prompt = newPrompt;
}

std::vector<std::pair<std::string, std::string>>* SmallShell::getExistingAliases(){
    return &this->aliases;
}

JobsList* SmallShell::getJobsListPointer(){
    return this->jobs;
}

void SmallShell::setCurrentForegroundPID(int pid){
    this->foregroundPID = pid;
}

int SmallShell::getCurrentForegroundPID(){
    return this->foregroundPID;
}

char** SmallShell::oldPwdPointer() {
    return &(this->OLDPWD);
}

void SmallShell::printAliases(){
    vector<pair<string, string>>* aliases = SmallShell::getInstance().getExistingAliases();

    if(aliases == nullptr){
        return;
    }

    for(auto i = aliases->begin(); i != aliases->end(); ++i){
        std::cout << i->first << "='" << i->second << "'\n";

    }
}


bool SmallShell::isAlias(std::string name){
    if(aliases.empty()){
        return false;
    }

    for(const auto& pair :this->aliases){
        if(name == pair.first){
            return true;
        }
    }
    return false;
}

void SmallShell::removeAlias(const std::string& key_to_remove) {
    if (this->aliases.empty()) {
        return;
    }

    auto it = this->aliases.begin();

    while (it != this->aliases.end()) {
        if (it->first == key_to_remove) {
            it = this->aliases.erase(it);
            break;
        }
        else {
            ++it;
        }
    }
}

string SmallShell::getAliasCmdByName(string name){
    if (this->aliases.empty()) {
        return "";
    }

    for(auto i = this->aliases.begin(); i != this->aliases.end(); ++i){
        if(i->first.compare(name) == 0){
            return i->second;
        }

    }
    return "";
}

const char* SmallShell::getOrigCmdLine(){
    return this->currOrigCmdLIne;
}

void SmallShell::addAlias(std::string alias, Command* cmd){
    this->aliases.push_back(make_pair(alias, cmd->getCmdLine()));
}

void SmallShell::addTimedCommand(TimedJob command) {
    sigset_t mask, old_mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGALRM);
    sigprocmask(SIG_BLOCK, &mask, &old_mask);

    this->timed_commands->push_back(command);
    int min_time = INT_MAX;
    for (auto& cmd : *this->timed_commands) {
        int rem = cmd.getRemainingTime();
        if (rem < min_time) {
            min_time = rem;
        }
    }
    if (min_time <= 0) {
        min_time = 1;
    }
    alarm(min_time);

    sigprocmask(SIG_SETMASK, &old_mask, nullptr);
}

void SmallShell::RemoveTimedCommand(pid_t pid) {
    if (timed_commands == nullptr || timed_commands->empty()) {
        return;
    }

    sigset_t mask, old_mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGALRM);
    sigprocmask(SIG_BLOCK, &mask, &old_mask);

    auto it = timed_commands->begin();
    while (it != timed_commands->end()) {
        if (it->pid == pid) {
            it = this->timed_commands->erase(it);
            break;
        } else {
            ++it;
        }
    }

    sigprocmask(SIG_SETMASK, &old_mask, nullptr);
}
