#pragma once
#include "protocol.hpp"
#include "recoil_return.hpp"
#include <cstddef>
#include <string>
#include <vector>
#include <optional>
#include <cstdint>
#include <sys/uio.h>
#include <unistd.h>

namespace tracecss {
template<class T> bool safe_read(const void* p,T& result) {
    iovec local{&result,sizeof(T)},remote{const_cast<void*>(p),sizeof(T)};
    return process_vm_readv(getpid(),&local,1,&remote,1,0)==ssize_t(sizeof(T));
}
template<class T> T read_at(void* base,std::ptrdiff_t offset,T fallback={}) {
    T out{}; return safe_read(static_cast<char*>(base)+offset,out)?out:fallback;
}
template<class Fn> Fn method(void* obj,std::size_t slot) {
    auto table=read_at<std::uintptr_t*>(obj,0);
    return table?read_at<Fn>(table,slot*sizeof(void*)):nullptr;
}
struct Module {
    std::uintptr_t bias{};
    std::string path,build_id;
    std::vector<std::pair<std::uintptr_t,std::uintptr_t>> executable;
    bool contains_code(std::uintptr_t p) const;
    static std::optional<Module> find(const char* suffix);
};
struct RecvTable;
struct RecvProp {
    const char* name; int type,flags,string_size; bool inside_array; char pad[3];
    void *extra,*array_prop,*array_length_proxy,*proxy,*data_proxy;
    RecvTable* child; int offset,stride,elements; int padding; const char* array_name;
};
static_assert(sizeof(RecvProp)==96 && offsetof(RecvProp,offset)==72);
struct RecvTable { RecvProp* props; int count,pad; void* decoder; const char* name; bool initialized,main_list; };
struct ClientClass { void *create,*create_event; const char* name; RecvTable* table; ClientClass* next; int id; };
struct UserCmd {
    void* vtable;
    int command_number,tick_count;
    Vec3 angles;
    float forward,side,up;
    std::uint32_t buttons;
    std::uint8_t impulse; char pad[3];
    int weapon,subtype,random_seed;
    short mouse_dx,mouse_dy;
    bool predicted; char tail[7];
};
static_assert(sizeof(UserCmd)==72 && offsetof(UserCmd,buttons)==40 && offsetof(UserCmd,angles)==16);
struct Offsets {
    int health=-1,life=-1,team=-1,origin=-1,view=-1,flags=-1,mins=-1,maxs=-1,punch=-1,water=-1,velocity=-1;
     
    int move_type=0x1e4;
};
class Source {
public:
    Module client_module,engine_module;
    void *client{},*engine{},*entities{},*traces{},*mode{};
    Offsets offsets;
    bool initialize(std::string& error);
    bool sample(Snapshot& out,const Config& cfg);
    bool command(UserCmd& cmd,const Config& cfg,Snapshot& snapshot);
    bool camera(void* view,const Config& cfg);
private:
    void* local_{};
    RecoilReturn recoil_return_;
    Vec3 previous_compensation_{};
    int recoil_command_{};
    bool recoil_tracking_{};
    bool silent_mode_{},silent_tracking_{};
    int silent_target_{};
    Vec3 silent_view_{},silent_input_{};
    std::uint64_t commands_{};
    bool visible(Vec3 eye,Vec3 point,void* target);
    bool trigger(const UserCmd& cmd,const Config& cfg,const Snapshot& snap);
};
class VtableHook {
    void* object_{};
    std::uintptr_t* original_{};
    std::vector<std::uintptr_t> clone_;
public:
    bool prepare(void* object,const Module& module,std::size_t slot,void* replacement,std::string& error);
    void replace(std::size_t slot,void* replacement);
    void install();
    void restore();
    template<class T> T original(std::size_t slot) const { return reinterpret_cast<T>(original_[slot]); }
};
}
