#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <sys/mman.h>
#include <unistd.h>
namespace tracecss {

class CodeHook {
    void* target_{};void* trampoline_{};std::array<unsigned char,15> original_{};
    static void jump(unsigned char* out,void* dest) {
        out[0]=0xff;out[1]=0x25;std::memset(out+2,0,4);std::memcpy(out+6,&dest,8);out[14]=0x90;
    }
public:
    bool installed()const{return target_!=nullptr;}
    bool install(void* target,void* replacement,const std::array<unsigned char,15>& expected) {
        if(target_)return target_==target;
        if(std::memcmp(target,expected.data(),15))return false;
        long page=sysconf(_SC_PAGESIZE);if(page<=0)return false;
        void* memory=mmap(nullptr,page,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
        if(memory==MAP_FAILED)return false;
        std::memcpy(memory,target,15);jump(static_cast<unsigned char*>(memory)+15,static_cast<char*>(target)+15);
        if(mprotect(memory,page,PROT_READ|PROT_EXEC)){munmap(memory,page);return false;}
        auto base=reinterpret_cast<std::uintptr_t>(target)&~(std::uintptr_t(page)-1);
        auto bytes=((reinterpret_cast<std::uintptr_t>(target)+15-base+page-1)/page)*page;
        if(mprotect(reinterpret_cast<void*>(base),bytes,PROT_READ|PROT_WRITE|PROT_EXEC)){munmap(memory,page);return false;}
        original_=expected;trampoline_=memory;target_=target;
        jump(static_cast<unsigned char*>(target),replacement);
        mprotect(reinterpret_cast<void*>(base),bytes,PROT_READ|PROT_EXEC);
        return true;
    }
    template<class T>T original()const{return reinterpret_cast<T>(trampoline_);}

};
}
