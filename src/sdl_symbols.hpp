#pragma once
#include <dlfcn.h>
namespace tracecss {

inline void* sdl_symbol(const char* name) {
    if(auto* symbol=dlsym(RTLD_DEFAULT,name))return symbol;
    void* handle=dlopen("libSDL2-2.0.so.0",RTLD_NOW|RTLD_NOLOAD);
    if(!handle)return nullptr;
    void* symbol=dlsym(handle,name);
    dlclose(handle);
    return symbol;
}
}
