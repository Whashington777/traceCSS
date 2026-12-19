#include <dlfcn.h>
#include <unistd.h>
#include <cstring>
asm(".symver dlopen,dlopen@GLIBC_2.2.5");
asm(".symver dlerror,dlerror@GLIBC_2.2.5");
extern "C" [[noreturn]] void probe() {
    void* h=dlopen(TRACECSS_RUNTIME_PATH,RTLD_NOW|RTLD_LOCAL);
    if(!h) {const char* error=dlerror();if(error)write(2,error,std::strlen(error));write(2,"\n",1);_exit(1);}
    const char line[]="PASS: production runtime loads with Steam Sniper glibc / libstdc++\n";
    write(1,line,sizeof(line)-1);_exit(0);
}
asm(".global _start\n.type _start,@function\n_start:\nxor %ebp,%ebp\nand $-16,%rsp\ncall probe\n");
