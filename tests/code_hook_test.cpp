#include "code_hook.hpp"
#include <cmath>
#include <cstdio>
#include <sys/mman.h>
namespace {
tracecss::CodeHook hook;
using Fn=float(*)(int,const void*,const void*,int,int,int,float,float,float);
bool zero=false;
float replacement(int a,const void* b,const void* c,int d,int e,int f,float x,float y,float z) {
    if(zero)x=y=0;
    return hook.original<Fn>()(a,b,c,d,e,f,x,y,z);
}
}
int main() {
    constexpr std::array<unsigned char,15> prologue={0x55,0x48,0x89,0xe5,0x41,0x57,0x49,0x89,0xf7,0x89,0xfe,0x41,0x56,0x41,0x55};
    unsigned char code[32]{};std::memcpy(code,prologue.data(),15);
     
    const unsigned char tail[]={0xf3,0x0f,0x58,0xc1,0xf3,0x0f,0x58,0xc2,0x41,0x5d,0x41,0x5e,0x41,0x5f,0x5d,0xc3};
    std::memcpy(code+15,tail,sizeof(tail));
    void* memory=mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(memory==MAP_FAILED)return 1;
    std::memcpy(memory,code,sizeof(code));mprotect(memory,4096,PROT_READ|PROT_EXEC);
    auto target=reinterpret_cast<Fn>(memory);
    if(target(1,nullptr,nullptr,2,3,4,.2f,.3f,.7f)!=1.2f)return 2;
    auto wrong=prologue;wrong[0]=0x90;
    if(hook.install(memory,reinterpret_cast<void*>(replacement),wrong))return 3;
    if(!hook.install(memory,reinterpret_cast<void*>(replacement),prologue))return 4;
    if(std::abs(target(1,nullptr,nullptr,2,3,4,.2f,.3f,.7f)-1.2f)>.0001f)return 5;
    zero=true;
    if(target(1,nullptr,nullptr,2,3,4,.2f,.3f,.7f)!=.7f)return 6;
    zero=false;
    if(std::abs(target(1,nullptr,nullptr,2,3,4,.2f,.3f,.7f)-1.2f)>.0001f)return 7;
    std::puts("Exact-prologue detour, SysV float arguments, zero-spread forwarding and disable passed");
}
