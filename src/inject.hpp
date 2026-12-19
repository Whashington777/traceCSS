#pragma once
#include "protocol.hpp"
#include <string>
#include <vector>
#include <sys/types.h>
namespace tracecss {
struct Process {pid_t pid{};std::string path;};
std::vector<Process> find_games();
bool valid_target(pid_t pid,std::string& error,bool fixture=false);
struct Channel {
    Shared* shared{};
    std::string name;
    bool create(pid_t pid,std::string& error);
    void stop();
    void release();
    ~Channel();
    Channel()=default;
    Channel(const Channel&)=delete;
    Channel& operator=(const Channel&)=delete;
};
struct InjectResult {bool loaded{};std::string message,details;};
InjectResult inject(pid_t pid,const std::string& library,const std::string& channel,bool elevate,bool fixture=false);
}
