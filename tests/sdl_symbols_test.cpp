#include "sdl_symbols.hpp"
#include <cstdio>
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    if(tracecss::sdl_symbol("SDL_GetMouseState"))return 2;
    auto* handle=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!handle){std::puts(dlerror());return 3;}
    if(dlsym(RTLD_DEFAULT,"SDL_GetMouseState"))return 4;
    auto relative=reinterpret_cast<int(*)(int)>(tracecss::sdl_symbol("SDL_SetRelativeMouseMode"));
    auto mouse=reinterpret_cast<unsigned(*)(int*,int*)>(tracecss::sdl_symbol("SDL_GetMouseState"));
    auto keys=reinterpret_cast<const unsigned char*(*)(int*)>(tracecss::sdl_symbol("SDL_GetKeyboardState"));
    if(!relative||!mouse||!keys||relative(1)!=11)return 5;
    int x,y,n;if(mouse(&x,&y)!=1||x!=12||y!=34||!keys(&n)||n!=512)return 6;
    dlclose(handle);
    std::puts("Resolved existing RTLD_LOCAL SDL; no extra SDL instance loaded");
}
