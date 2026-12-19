#include <sys/prctl.h>
#include <unistd.h>
#include <dlfcn.h>
#include <filesystem>
#include <thread>
#include <chrono>
#include <cstdio>
int main() {

    if(prctl(PR_SET_PTRACER,PR_SET_PTRACER_ANY,0,0,0))return 2;
    auto bin=std::filesystem::read_symlink("/proc/self/exe").parent_path();
    auto c=dlopen((bin/"libtracecss_fixture_client.so").c_str(),RTLD_NOW|RTLD_LOCAL);
    auto e=dlopen((bin/"libtracecss_fixture_engine.so").c_str(),RTLD_NOW|RTLD_LOCAL);
    if(!c||!e) {std::fprintf(stderr,"%s\n",dlerror());return 3;}
    auto frame=reinterpret_cast<void(*)()>(dlsym(c,"fixture_frame"));
    for(int i=0;i<6000;++i) {frame();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    return 0;
}
