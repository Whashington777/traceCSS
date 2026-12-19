#include "training.hpp"
#include "libc_compat.hpp"
#include "code_hook.hpp"
#include <atomic>
namespace tracecss {
namespace {
using Shot=void(*)(int,const Vec3*,const Vec3*,int,int,int,float,float,float);
CodeHook client_hook,server_hook;
Source* source{};std::atomic<bool> enabled{false};
const char* status="No spread: disabled";
constexpr std::array<unsigned char,15> client_bytes={0x55,0x48,0x89,0xe5,0x41,0x57,0x49,0x89,0xf7,0x89,0xfe,0x41,0x56,0x41,0x55};
constexpr std::array<unsigned char,15> server_bytes={0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x89,0xce,0x41,0x55,0x41,0x54};
bool local_session() {
    if(!source||!source->engine)return false;
    auto get=method<void*(*)(void*)>(source->engine,72);
    if(!get||!source->engine_module.contains_code(reinterpret_cast<std::uintptr_t>(get)))return false;
    void* channel=get(source->engine);if(!channel)return false;
    auto loopback=method<bool(*)(void*)>(channel,6);
    return loopback&&source->engine_module.contains_code(reinterpret_cast<std::uintptr_t>(loopback))&&loopback(channel);
}
bool zero_spread(int player) {
    if(!enabled.load(std::memory_order_acquire)||!local_session())return false;
    return method<int(*)(void*)>(source->engine,12)(source->engine)==player;
}
void client_shot(int player,const Vec3* origin,const Vec3* angles,int weapon,int mode,int seed,float inaccuracy,float spread,float soundtime) {
    if(zero_spread(player))inaccuracy=spread=0;
    client_hook.original<Shot>()(player,origin,angles,weapon,mode,seed,inaccuracy,spread,soundtime);
}
void server_shot(int player,const Vec3* origin,const Vec3* angles,int weapon,int mode,int seed,float inaccuracy,float spread,float soundtime) {
    if(zero_spread(player))inaccuracy=spread=0;
    server_hook.original<Shot>()(player,origin,angles,weapon,mode,seed,inaccuracy,spread,soundtime);
}
}
void training_update(Source* s,bool requested) {
    if(!source)source=s;
    if(!requested){enabled=false;status="No spread: disabled";return;}
    if(!local_session()){enabled=false;status="No spread: local bots / loopback only";return;}
    auto server=Module::find("/cstrike/bin/linux64/server.so");
    if(!server){enabled=false;status="No spread: waiting for local server";return;}
    if(server->build_id!="87d084fa011e265ede4aa65eb02a04112499aa7c") {
        enabled=false;status="No spread: unsupported server BuildID";return;
    }
    if(!client_hook.installed()||!server_hook.installed()) {
        auto client_address=reinterpret_cast<void*>(s->client_module.bias+0x9a8180);
        auto server_address=reinterpret_cast<void*>(server->bias+0x861030);
        if(!client_hook.install(client_address,reinterpret_cast<void*>(client_shot),client_bytes)||
           !server_hook.install(server_address,reinterpret_cast<void*>(server_shot),server_bytes)) {
            enabled=false;status="No spread: shot profile mismatch";return;
        }
    }
    enabled=true;status="No spread: local player enabled";
}
void training_disable(){enabled=false;}
const char* training_status(){return status;}
}
