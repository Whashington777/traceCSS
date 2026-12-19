#include "inject.hpp"
#include <filesystem>
#include <fstream>
#include <thread>
#include <chrono>
#include <sys/wait.h>
#include <unistd.h>
#include <csignal>
#include <cstdio>
int main() {
    using namespace tracecss;
    auto bin=std::filesystem::read_symlink("/proc/self/exe").parent_path();
    std::string host=(bin/"injection-host").string();pid_t child=fork();
    if(child==0) {execl(host.c_str(),host.c_str(),nullptr);_exit(127);}
    if(child<0)return 1;
    struct Cleanup {pid_t pid;~Cleanup(){kill(pid,SIGTERM);waitpid(pid,nullptr,0);}} cleanup{child};
    bool running=false;
    for(int i=0;i<100&&!running;++i) {
        std::ifstream f("/proc/"+std::to_string(child)+"/maps");std::string maps((std::istreambuf_iterator<char>(f)),{});
        running=maps.find("libtracecss_fixture_engine.so")!=std::string::npos;
        if(!running)std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if(!running) {std::fprintf(stderr,"Synthetic injection host failed to start\n");return 1;}
    Channel channel;std::string error;
    if(!channel.create(child,error)) {std::fprintf(stderr,"Channel: %s\n",error.c_str());return 1;}
    auto result=inject(child,(bin/"libtracecss_runtime_fixture.so").string(),channel.name,false,true);
    if(!result.loaded) {std::fprintf(stderr,"%s\n%s\n",result.message.c_str(),result.details.c_str());return 1;}
    bool ready=false;
    for(int i=0;i<300&&!ready;++i) {
        if(try_lock(channel.shared)) {
            channel.shared->heartbeat_ns=now_ns();ready=channel.shared->state==State::ready&&channel.shared->snapshot.count==1;
            pthread_mutex_unlock(&channel.shared->mutex);
        }
        if(!ready)std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if(!ready) {std::fprintf(stderr,"Injected runtime did not produce a player snapshot\n%s\n",result.details.c_str());return 1;}
    std::puts("PASS: GDB dlopen/start/detach into our own test host, runtime snapshot received");
    return 0;
}
