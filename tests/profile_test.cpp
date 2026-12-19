#include "inject.hpp"
#include <filesystem>
#include <dlfcn.h>
#include <thread>
#include <chrono>
#include <cstdio>
#include <unistd.h>
int main() {
    using namespace tracecss;namespace fs=std::filesystem;
    auto bin=fs::read_symlink("/proc/self/exe").parent_path();
    auto c=dlopen((bin/"profile-fixture/cstrike/bin/linux64/client.so").c_str(),RTLD_NOW|RTLD_LOCAL);
    auto e=dlopen((bin/"profile-fixture/bin/linux64/engine.so").c_str(),RTLD_NOW|RTLD_LOCAL);
    auto r=dlopen((bin/"libtracecss_runtime.so").c_str(),RTLD_NOW|RTLD_LOCAL);
    if(!c||!e||!r) {std::fprintf(stderr,"dlopen: %s\n",dlerror());return 1;}
    auto get=reinterpret_cast<void*(*)(const char*,int*)>(dlsym(c,"CreateInterface"));
    void* client=get("VClient017",nullptr);void* original=*static_cast<void**>(client);
    Channel channel;std::string error;if(!channel.create(getpid(),error))return 1;
    auto start=reinterpret_cast<int(*)(const char*)>(dlsym(r,"tracecss_start"));
    if(!start||start(channel.name.c_str()))return 1;
    for(int i=0;i<200;++i) {
        if(try_lock(channel.shared)) {
            bool rejected=channel.shared->state==State::error&&std::strstr(channel.shared->status,"installed binaries are not supported");
            pthread_mutex_unlock(&channel.shared->mutex);
            if(rejected&&*static_cast<void**>(client)==original) {std::puts("PASS: production rejects mismatched game binaries before changing vtables");return 0;}
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::fprintf(stderr,"Production runtime did not reject mismatched binary fingerprints\n");return 1;
}
