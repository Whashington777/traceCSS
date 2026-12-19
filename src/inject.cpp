#include "inject.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/random.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <thread>
#include <chrono>

namespace tracecss {
namespace fs=std::filesystem;
namespace {
std::string c_string(const std::string& input) {
    std::string out="\"";
    for(unsigned char c:input) {
        if(c=='"'||c=='\\') {out+='\\';out+=char(c);}
        else if(c<32||c>=127) {char oct[5];std::snprintf(oct,sizeof(oct),"\\%03o",c);out+=oct;}
        else out+=char(c);
    }
    return out+'"';
}
}
bool valid_target(pid_t pid,std::string& error,bool fixture) {
    if(pid<=1) {error="Select a CS:S x64 process";return false;}
    struct stat st{};std::string proc="/proc/"+std::to_string(pid);
    if(stat(proc.c_str(),&st)||st.st_uid!=getuid()) {error="The process is unavailable or belongs to another user";return false;}
    std::error_code ec;auto exe=fs::read_symlink(proc+"/exe",ec);
    std::string filename=exe.filename().string();
    if(ec||(filename!="cstrike_linux64"&&!(fixture&&filename=="injection-host"))) {
        error="Select the native Linux cstrike_linux64 process";return false;
    }
    std::ifstream f(proc+"/exe",std::ios::binary);std::array<unsigned char,5> elf{};f.read(reinterpret_cast<char*>(elf.data()),elf.size());
    if(!f||elf[0]!=0x7f||elf[1]!='E'||elf[2]!='L'||elf[3]!='F'||elf[4]!=2) {error="The target must be ELF x86-64";return false;}
    return true;
}
std::vector<Process> find_games() {
    std::vector<Process> out;std::error_code ec;
    for(const auto& entry:fs::directory_iterator("/proc",ec)) {
        auto n=entry.path().filename().string();if(n.empty()||n.find_first_not_of("0123456789")!=std::string::npos)continue;
        pid_t pid=std::strtol(n.c_str(),nullptr,10);std::string error;
        if(!valid_target(pid,error))continue;
        auto p=fs::read_symlink(entry.path()/"exe",ec);if(!ec)out.push_back({pid,p.string()});
    }
    return out;
}
bool Channel::create(pid_t pid,std::string& error) {
    if(shared) {
        if(shared->game_pid==std::uint32_t(pid))return true;
        stop();munmap(shared,sizeof(Shared));shared=nullptr;shm_unlink(name.c_str());name.clear();
    }
    std::uint64_t token{};
    if(getrandom(&token,sizeof(token),0)!=sizeof(token)) {error="Cannot generate channel ID";return false;}
    name="/tracecss-"+std::to_string(getuid())+"-"+std::to_string(pid)+"-"+std::to_string(token);
    int fd=shm_open(name.c_str(),O_CREAT|O_EXCL|O_RDWR|O_CLOEXEC,0600);
    if(fd<0) {error=std::strerror(errno);return false;}
    if(ftruncate(fd,sizeof(Shared))) {error=std::strerror(errno);close(fd);shm_unlink(name.c_str());return false;}
    shared=static_cast<Shared*>(mmap(nullptr,sizeof(Shared),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0));close(fd);
    if(shared==MAP_FAILED) {shared=nullptr;shm_unlink(name.c_str());error=std::strerror(errno);return false;}
    new(shared) Shared{};
    pthread_mutexattr_t attr;pthread_mutexattr_init(&attr);
    pthread_mutexattr_setpshared(&attr,PTHREAD_PROCESS_SHARED);
    pthread_mutexattr_setrobust(&attr,PTHREAD_MUTEX_ROBUST);
    int rc=pthread_mutex_init(&shared->mutex,&attr);pthread_mutexattr_destroy(&attr);
    if(rc) {error=std::strerror(rc);munmap(shared,sizeof(Shared));shared=nullptr;shm_unlink(name.c_str());return false;}
    shared->signature=magic;shared->version=protocol_version;shared->bytes=sizeof(Shared);
    shared->game_pid=pid;shared->owner_uid=getuid();shared->heartbeat_ns=now_ns();
    std::snprintf(shared->status,sizeof(shared->status),"Ready to inject");return true;
}
void Channel::stop() {
    if(!shared)return;
    for(int i=0;i<20;++i) {
        if(try_lock(shared)) {shared->config.active=false;shared->stop_requested=true;pthread_mutex_unlock(&shared->mutex);return;}
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
void Channel::release() {
    if(shared)munmap(shared,sizeof(Shared));
    shared=nullptr;
    if(!name.empty())shm_unlink(name.c_str());
    name.clear();
}
Channel::~Channel() {
    stop();if(shared)munmap(shared,sizeof(Shared));if(!name.empty())shm_unlink(name.c_str());
}
InjectResult inject(pid_t pid,const std::string& library,const std::string& channel,bool elevate,bool fixture) {
    InjectResult out;std::string error;
    if(!valid_target(pid,error,fixture)) {out.message=error;return out;}
    if(!fs::is_regular_file(library)||library.find('\n')!=std::string::npos) {out.message="Runtime library is missing";return out;}
    std::array<char,64> temp{};std::strcpy(temp.data(),"/tmp/tracecss-inject-XXXXXX");
    char* made=mkdtemp(temp.data());if(!made) {out.message=std::strerror(errno);return out;}
    fs::path dir=made,script=dir/"inject.gdb",log=dir/"gdb.log";
    std::ostringstream commands;
    commands<<"set pagination off\nset confirm off\nset debuginfod enabled off\nset auto-load off\nset scheduler-locking off\n"
      <<"set $h = ((void*(*)(const char*,int))dlopen)("<<c_string(library)<<",4098)\n"
      <<"if $h == 0\n  printf \"TRACECSS_DLOPEN_FAILED\\n\"\n  detach\n  quit 2\nend\n"
      <<"set $entry = ((void*(*)(void*,const char*))dlsym)($h,\"tracecss_start\")\n"
      <<"if $entry == 0\n  printf \"TRACECSS_ENTRY_MISSING\\n\"\n  detach\n  quit 3\nend\n"
      <<"set $r = ((int(*)(const char*))$entry)("<<c_string(channel)<<")\n"
      <<"printf \"TRACECSS_START=%d\\n\",$r\ndetach\nif $r != 0\n  quit 4\nend\nquit 0\n";
    {std::ofstream f(script);f<<commands.str();}chmod(script.c_str(),0600);
    int fd=open(log.c_str(),O_CREAT|O_TRUNC|O_WRONLY|O_CLOEXEC,0600);
    if(fd<0) {out.message="Cannot open injection log";fs::remove_all(dir);return out;}
    std::vector<std::string> words;
    if(elevate)words={"/usr/bin/pkexec","/usr/bin/timeout","--signal=INT","--kill-after=3s","30s"};
    else words={"/usr/bin/timeout","--signal=INT","--kill-after=3s","30s"};
    words.insert(words.end(),{"/usr/bin/gdb","--nx","--batch","-p",std::to_string(pid),"-x",script.string()});
    std::vector<char*> argv;for(auto& w:words)argv.push_back(w.data());argv.push_back(nullptr);
    pid_t child=fork();
    if(child==0) {dup2(fd,STDOUT_FILENO);dup2(fd,STDERR_FILENO);close(fd);execv(argv[0],argv.data());_exit(127);}
    close(fd);int status{};
    if(child<0) {out.message=std::strerror(errno);fs::remove_all(dir);return out;}
    while(waitpid(child,&status,0)<0)if(errno!=EINTR)break;
    {std::ifstream f(log);out.details.assign(std::istreambuf_iterator<char>(f),{});}
    fs::remove_all(dir);
    out.loaded=WIFEXITED(status)&&WEXITSTATUS(status)==0&&out.details.find("TRACECSS_START=0")!=std::string::npos;
    if(out.loaded)out.message="Library loaded. Waiting for runtime validation...";
    else if(out.details.find("TRACECSS_START=114")!=std::string::npos)out.message="Already loaded. Restart CS:S before reinjecting.";
    else if(out.details.find("Operation not permitted")!=std::string::npos||out.details.find("ptrace:")!=std::string::npos)
        out.message="Attach denied. Enable the polkit option and try again.";
    else if(out.details.find("TRACECSS_DLOPEN_FAILED")!=std::string::npos)out.message="dlopen failed: check the runtime path and dependencies.";
    else out.message="Injection failed. Open Details for the GDB output.";
    return out;
}
}
