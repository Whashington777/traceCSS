#include "source.hpp"
#ifndef TRACECSS_FIXTURE
#include "internal.hpp"
#endif
#include "libc_compat.hpp"
#include <atomic>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <cstdio>
#include <dlfcn.h>
#include <cstdlib>
extern "C" int __fxstat(int,int,struct stat*);

namespace tracecss {
namespace {
struct Runtime {
    Source source;
    Shared* shared{};
    VtableHook frame_hook,move_hook;
    Snapshot snapshot{};
    Config config{};
    std::uint64_t heartbeat{};
    std::atomic<bool> stopped{false};
    using RelativeFn=int(*)(int);
    RelativeFn relative=reinterpret_cast<RelativeFn>(dlsym(RTLD_DEFAULT,"SDL_SetRelativeMouseMode"));
    using RelativeGetFn=int(*)();
    RelativeGetFn get_relative=reinterpret_cast<RelativeGetFn>(dlsym(RTLD_DEFAULT,"SDL_GetRelativeMouseMode"));
    using WindowFn=void* (*)();
    WindowFn keyboard_window=reinterpret_cast<WindowFn>(dlsym(RTLD_DEFAULT,"SDL_GetKeyboardFocus"));
    using GrabFn=void(*)(void*,int);
    GrabFn grab=reinterpret_cast<GrabFn>(dlsym(RTLD_DEFAULT,"SDL_SetWindowGrab"));
    using RaiseFn=void(*)(void*);
    RaiseFn raise=reinterpret_cast<RaiseFn>(dlsym(RTLD_DEFAULT,"SDL_RaiseWindow"));
    void* game_window=nullptr;
    bool menu_was_open=false;
    int saved_relative=1,restore_attempts=0;
    void mouse_mode() {
        if(!relative)return;
        if(config.menu_open&&!menu_was_open) {
            if(!game_window&&keyboard_window)game_window=keyboard_window();
            if(game_window&&grab)grab(game_window,0);
            relative(0);restore_attempts=0;
        }
        if(!config.menu_open&&menu_was_open) {
            if(game_window&&raise)raise(game_window);
            if(game_window&&grab)grab(game_window,1);
            if(snapshot.in_game)saved_relative=1;
            restore_attempts=12;
        }
        if(!config.menu_open&&restore_attempts>0) {
            --restore_attempts;
            if(relative(saved_relative)==0&&(!get_relative||get_relative()==saved_relative))restore_attempts=0;
        }
        menu_was_open=config.menu_open;
    }
    using FrameFn=void(*)(void*,int);
    using MoveFn=bool(*)(void*,float,UserCmd*);
    using ViewFn=void(*)(void*,void*);
    void status(State state,const char* message,bool retry=true) {
        for(int i=0;i<(retry?20:1);++i) {
            if(try_lock(shared)) {
                shared->state=state;std::snprintf(shared->status,sizeof(shared->status),"%s",message);
                pthread_mutex_unlock(&shared->mutex);return;
            }
            if(retry)usleep(1000);
        }
    }
    bool controls() {
#ifndef TRACECSS_FIXTURE
        if(!internal_wants_stop())return true;
        internal_shutdown();move_hook.restore();frame_hook.restore();
        stopped.store(true,std::memory_order_release);return false;
#else
        bool stop=false;
        if(try_lock(shared)) {
            config=shared->config;heartbeat=shared->heartbeat_ns;stop=shared->stop_requested;
            pthread_mutex_unlock(&shared->mutex);
        }
        if(stop||(heartbeat&&now_ns()-heartbeat>8000000000ull)) {
            if(relative&&menu_was_open)relative(saved_relative);
            move_hook.restore();frame_hook.restore();stopped.store(true,std::memory_order_release);
            status(State::stopped,"Detached. Library stays resident; restart the game before reinjecting.",false);
            return false;
        }
        mouse_mode();
        if(!heartbeat||now_ns()-heartbeat>1500000000ull)config.active=false;
        return true;
#endif
    }
};
Runtime* runtime{};
std::atomic<bool> started{false};
void on_frame(void* self,int stage) {
    auto* r=runtime;
    r->frame_hook.original<Runtime::FrameFn>(35)(self,stage);
    if(r->stopped.load(std::memory_order_acquire))return;
    if(stage!=5&&stage!=6)return;
    if(!r->controls())return;
#ifdef TRACECSS_FIXTURE
    if(stage==5)r->source.sample(r->snapshot,r->config);
#endif
    if(stage==6) {

        auto fn=method<const Matrix*(*)(void*)>(r->source.engine,36);
        Matrix current{};
        if(fn&&safe_read(fn(r->source.engine),current))r->snapshot.projection=current;
    }
    if(try_lock(r->shared)) {r->shared->snapshot=r->snapshot;pthread_mutex_unlock(&r->shared->mutex);}

}
bool on_move(void* self,float frame_time,UserCmd* command) {
    auto* r=runtime;
    bool result=r->move_hook.original<Runtime::MoveFn>(22)(self,frame_time,command);
    if(r->stopped.load(std::memory_order_acquire)||!command||!r->controls())return result;
#ifndef TRACECSS_FIXTURE
    if(internal_menu_open()) {
        command->buttons=0;command->forward=command->side=command->up=0;
        command->mouse_dx=command->mouse_dy=0;
        if(r->snapshot.in_game) {
            command->angles=internal_menu_angles();
            auto set_angles=method<void(*)(void*,const Vec3&)>(r->source.engine,20);
            if(set_angles)set_angles(r->source.engine,command->angles);
            return true;
        }
        return result;
    }
#endif
     
    bool changed=r->source.command(*command,r->config,r->snapshot);

    if(changed&&r->config.silent_aim)return false;
    return changed?true:result;
}
void on_view(void* self,void* view) {
    auto* r=runtime;
    r->move_hook.original<Runtime::ViewFn>(17)(self,view);
    if(!r->stopped.load(std::memory_order_acquire)&&r->controls())r->source.camera(view,r->config);
}
void initialize(Runtime* r) {
    r->status(State::loading,"Resolving Source interfaces and validating RecvTables...");
    std::string error;
    bool ready=false;
    for(int i=0;i<2400;++i) {
        if(r->source.initialize(error)) {ready=true;break;}
        if(!error.starts_with("Waiting"))break;
        r->status(State::loading,error.c_str());
        usleep(50000);
    }
    if(!ready) {r->status(State::error,error.c_str());return;}
    if(!r->frame_hook.prepare(r->source.client,r->source.client_module,35,reinterpret_cast<void*>(on_frame),error)||
       !r->move_hook.prepare(r->source.mode,r->source.client_module,22,reinterpret_cast<void*>(on_move),error)) {
        r->status(State::error,error.c_str());return;
    }
    r->move_hook.replace(17,reinterpret_cast<void*>(on_view));
    r->relative=reinterpret_cast<Runtime::RelativeFn>(dlsym(RTLD_DEFAULT,"SDL_SetRelativeMouseMode"));
    r->get_relative=reinterpret_cast<Runtime::RelativeGetFn>(dlsym(RTLD_DEFAULT,"SDL_GetRelativeMouseMode"));
    r->keyboard_window=reinterpret_cast<Runtime::WindowFn>(dlsym(RTLD_DEFAULT,"SDL_GetKeyboardFocus"));
    r->grab=reinterpret_cast<Runtime::GrabFn>(dlsym(RTLD_DEFAULT,"SDL_SetWindowGrab"));
    r->raise=reinterpret_cast<Runtime::RaiseFn>(dlsym(RTLD_DEFAULT,"SDL_RaiseWindow"));
    if(r->keyboard_window)r->game_window=r->keyboard_window();
    if(r->get_relative)r->saved_relative=r->get_relative();
#ifndef TRACECSS_FIXTURE
    bool ui_ready=false;
    for(int i=0;i<2400;++i) {
        if(internal_prepare(&r->source,&r->config,&r->snapshot,error)) {ui_ready=true;break;}
        if(!error.starts_with("Waiting"))break;
        usleep(50000);
    }
    if(!ui_ready) {r->status(State::error,error.c_str());return;}
#endif
    r->move_hook.install();r->frame_hook.install();
    r->status(State::ready,"Connected: ESP / aim / recoil / bhop. Insert toggles the menu.");
}
}
}
extern "C" __attribute__((visibility("default"))) int tracecss_start(const char* name) {
    using namespace tracecss;
    if(!name||std::strncmp(name,"/tracecss-",10)!=0||std::strlen(name)>200)return EINVAL;
    bool expected=false;if(!started.compare_exchange_strong(expected,true))return EALREADY;
    int fd=shm_open(name,O_RDWR|O_CLOEXEC,0);
    if(fd<0) {started=false;return errno;}
    struct stat st{};
    if(__fxstat(1,fd,&st)||st.st_size!=sizeof(Shared)||st.st_uid!=getuid()) {close(fd);started=false;return EACCES;}
    auto* s=static_cast<Shared*>(mmap(nullptr,sizeof(Shared),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0));close(fd);
    if(s==MAP_FAILED) {started=false;return errno;}
    if(s->signature!=magic||s->version!=protocol_version||s->bytes!=sizeof(Shared)||(s->game_pid!=0&&s->game_pid!=std::uint32_t(getpid()))||s->owner_uid!=std::uint32_t(getuid())) {
        munmap(s,sizeof(Shared));started=false;return EINVAL;
    }
    if(s->game_pid==0)s->game_pid=getpid();
    runtime=new Runtime;runtime->shared=s;
    pthread_t worker;
    int rc=pthread_create(&worker,nullptr,[](void* p)->void* {initialize(static_cast<Runtime*>(p));return nullptr;},runtime);
    if(rc) {delete runtime;runtime=nullptr;munmap(s,sizeof(Shared));started=false;return rc;}
    pthread_detach(worker);
    return 0;
}

__attribute__((constructor)) static void tracecss_bootstrap() {
    const char* channel=std::getenv("TRACECSS_CHANNEL");
    if(!channel)return;
    char executable[4096]{};
    auto n=readlink("/proc/self/exe",executable,sizeof(executable)-1);
    if(n<=0)return;
    const char* base=std::strrchr(executable,'/');base=base?base+1:executable;
#ifdef TRACECSS_FIXTURE
    if(std::strcmp(base,"injection-host"))return;
#else
    if(std::strcmp(base,"cstrike_linux64"))return;
#endif
    tracecss_start(channel);
}
