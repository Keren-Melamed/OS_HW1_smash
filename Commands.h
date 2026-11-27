// Ver: 20-10-2026
#ifndef SMASH_COMMAND_H_
#define SMASH_COMMAND_H_

#include <vector>
#include <list>
#include <map>
#include<regex>
#include <unordered_map>
#include <utility> 
#include <list>
#include <climits>

#define COMMAND_MAX_LENGTH (200)
#define COMMAND_MAX_ARGS (20)

class Command {
protected:
    // TODO: Add your data members
    const char* cmdLine;
    char** arguments;
    int numOfArguments;
    const std::list<std::string>* reserved_commands;
    bool timeout=false;//default

    // TODO: Add your data members
public:

    Command(const char *cmd_line);

    virtual ~Command();

    virtual void execute() = 0;

    virtual pid_t getSmashPid() const;

    std::string printableCommand();

    int isNumber(std::string arg); //returns the number if arg is a number, -1 otherwise

    void SetAsTimeout();
    bool getTimeout();

    char** removeAmpersandFromArguments(); //removes "&"" from last argument (or as the last argument) if exists and returns the modified arguments array. Replacing removeAmpersand
    char** getArguments();
    //virtual void prepare();
    //virtual void cleanup();
    // TODO: Add your extra methods if needed
    virtual const char* getCmdLine();
};

class BuiltInCommand : public Command {
public:
    BuiltInCommand(const char *cmd_line) : Command(cmd_line) {};

    virtual ~BuiltInCommand() {
    }
};

class EmptyCommand : public Command {
public:
    EmptyCommand(const char *cmd_line);

    virtual ~EmptyCommand()=default;

    void execute() override;
};

class EmptyCommand : public Command {
public:
    EmptyCommand(const char *cmd_line);

    virtual ~EmptyCommand()=default;

    void execute() override;
};

// class JobsList {
// public:
//     class JobEntry {
//         public:
//             int jobID;
//             Command* job_command;
//             pid_t pid;
//             bool isStopped;

//             JobEntry(int jobID, Command *job_command, pid_t pid);
//             virtual ~JobEntry(){}
//             void printJobEntry();
//     };

//     std::list<JobEntry>* jobs_list;
//     int numOfJobs;

// public:

//     JobsList();

//     ~JobsList(){}

//     void addJob(Command *cmd, pid_t processID, bool isStopped = false);//done

//     void printJobsList();//done

//     void killAllJobs();

//     void removeFinishedJobs();

//     JobEntry *getJobById(int jobId); //done

//     void removeJobById(int jobId); //done

//     JobEntry *getLastJob(); //done

//     JobEntry *getLastStoppedJob(int *jobId);

//     // TODO: Add extra methods or modify existing ones as needed
// };

class ExternalCommand : public Command {
private:
    bool isBackground;
public:
    bool background;
    
    ExternalCommand(const char *cmd_line);

    virtual ~ExternalCommand() {}

    void freeArray(char** arr);

    void execute() override;
};

class PipeCommand : public Command {
private:
    Command* firstCmd;
    Command* secondCmd;
    bool isStdErr = false;
public:
    PipeCommand(const char *cmd_line);

    virtual ~PipeCommand();

    void execute() override;
};

class WhoAmICommand : public Command {
public:
    WhoAmICommand(const char *cmd_line);

    virtual ~WhoAmICommand() {
    }

    void execute() override;
};

class TimeoutCommand : public Command {
public:
    std::string raw_cmd_line;
    std::string inner_command;
    pid_t pid;
    int duration;
    int start_time;
    //cmd_line from Command class


    TimeoutCommand();
    TimeoutCommand(const char *cmd_line);

    int getRemainingTime();

    virtual ~TimeoutCommand() {}

    void execute() override;
};

class ChangePromptCommand : public BuiltInCommand{
public:
    ChangePromptCommand(const char* cmd_line);
    virtual ~ChangePromptCommand(){}
    void execute() override;
};

class ChangeDirCommand : public BuiltInCommand {
private:
    char** previousPWD;
    // TODO: Add your data members public:
public:
    ChangeDirCommand(const char *cmd_line, char **plastPwd);
    virtual ~ChangeDirCommand() {}
    void execute() override;
};

class GetCurrDirCommand : public BuiltInCommand {
public:
    GetCurrDirCommand(const char *cmd_line);
    virtual ~GetCurrDirCommand() {}
    void execute() override;
};

class ShowPidCommand : public BuiltInCommand {
public:
    ShowPidCommand(const char *cmd_line);

    virtual ~ShowPidCommand() {
    }

    void execute() override;
};

class QuitCommand : public BuiltInCommand {
private:
    JobsList* jobs;
public:
    QuitCommand(const char *cmd_line, JobsList *jobs);
    virtual ~QuitCommand() {}
    void execute() override;
};

class JobsList {
public:
    class JobEntry {
        // TODO: Add your data members
        public:
            int jobID;
            Command* job_command;
            pid_t pid;
            bool isStopped;

            JobEntry(int jobID, Command *job_command, pid_t pid);
            virtual ~JobEntry(){}
            void printJobEntry();
    };

    // TODO: Add your data members
    std::list<JobEntry>* jobs_list;
    int numOfJobs;
public:
    JobsList();

    ~JobsList();

    void addJob(Command *cmd, pid_t processID, bool isStopped = false);//done

    void printJobsList();

    void killAllJobs();

    void removeFinishedJobs();

    JobEntry *getJobById(int jobId);

    void removeJobById(int jobId);

    JobEntry *getLastJob();

    JobEntry *getLastStoppedJob(int *jobId);

    // TODO: Add extra methods or modify exisitng ones as needed
};


class QuitCommand : public BuiltInCommand {
    // TODO: Add your data members public:
private:
    JobsList* jobs;
public:
    QuitCommand(const char *cmd_line, JobsList *jobs);
    virtual ~QuitCommand() {}
    void execute() override;
};

class JobsCommand : public BuiltInCommand {
private:
    JobsList* jobs;
public:
    JobsCommand(const char *cmd_line, JobsList *jobs);
    virtual ~JobsCommand() {}
    void execute() override;
};

class KillCommand : public BuiltInCommand {
    // TODO: Add your data members
public:
    KillCommand(const char *cmd_line, JobsList *jobs);
    virtual ~KillCommand() {}
    void execute() override;
};

class ForegroundCommand : public BuiltInCommand {
    // TODO: Add your data members
public:
    ForegroundCommand(const char *cmd_line);
    virtual ~ForegroundCommand() {}
    void execute() override;
};

class AliasCommand : public BuiltInCommand {
private:
    std::string aliasName;
    std::string aliasCmd;
public:
    AliasCommand(const char *cmd_line);
    virtual ~AliasCommand(){}
    void execute() override;
    void printExistingAliases();
    bool nameReservedOrExists();
    bool nameArgumentLegal();
    
};

class UnAliasCommand : public BuiltInCommand {
public:
    UnAliasCommand(const char *cmd_line);
    virtual ~UnAliasCommand(){}
    void execute() override;
};

class UnSetEnvCommand : public BuiltInCommand {
public:
    UnSetEnvCommand(const char *cmd_line);
    virtual ~UnSetEnvCommand() {}
    void execute() override;
};

class GetFileTypeCommand : public BuiltInCommand {
private:

public:
    GetFileTypeCommand(const char *cmd_line);

    virtual ~GetFileTypeCommand() {}

    void execute() override;
};

class DiskUsageCommand : public Command {
private:
    std::string pathToDU;
    bool inBackground;
public:
    DiskUsageCommand(const char *cmd_line);

    virtual ~DiskUsageCommand() {
    }

    void execute() override;
    unsigned long calculateDiskSpace(const std::string& path);
};

class RedirectionCommand : public Command {
    // TODO: Add your data members
    //It true, then we got <<, else we got <
    bool append;
    std::string newOutputChannel;
    std::string commandUntilRedirection;
public:
    explicit RedirectionCommand(const char *cmd_line, bool isAppend);

    virtual ~RedirectionCommand() {
    }

    void execute() override;
};

class SmallShell {
private:
    // TODO: Add your data members
    std::string prompt = "smash";
    JobsList jobs;
    std::vector<std::pair<std::string, Command*>> aliases;
    bool isActive = true;
    char* OLDPWD = nullptr;
    char* promptMessage;
    int foregroundPID = 0;
    SmallShell();

public:
    std::list<std::pair<std::string, std::string>>* existing_aliases; //aliases are the keys
    JobsList* jobs; //HERE
    std::list<TimeoutCommand>* timed_commands;
    TimeoutCommand curr_timeout;

    Command *CreateCommand(const char *cmd_line);

    SmallShell(SmallShell const &) = delete; // disable copy ctor
    void operator=(SmallShell const &) = delete; // disable = operator
    static SmallShell &getInstance() // make SmallShell singleton
    {
        static SmallShell instance; // Guaranteed to be destroyed.
        // Instantiated on first use.
        return instance;
    }

    ~SmallShell();

    void executeCommand(const char *cmd_line);
    char** oldPwdPointer();
    std::list<std::pair<std::string, std::string>>* getExistingAliases();
    std::string getPromptMessage();
    void setPromptMessage(char* newPrompt);

    void setCurrentForegroundPID(int pid);
    int getCurrentForegroundPID();
    JobsList* getJobsListPointer();
    bool isAlias(std::string name);
    void removeAlias(const std::string& key_to_remove);
    std::string getAliasCmdByName(std::string name);

    // TODO: add extra methods as needed

    void printAliases();

    void addAlias(std::string alias, Command* cmd);

    bool getIsActive();

    void setIsActive(bool isActive);

    void addTimedCommand(TimeoutCommand command);
    void RemoveTimedCommand(pid_t pid);

};

#endif //SMASH_COMMAND_H_
