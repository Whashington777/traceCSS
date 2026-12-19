#include "source.hpp"
#include <array>
#include <cstring>
using namespace tracecss;
namespace {
void noop(){}
std::array<std::uintptr_t,67> client_table{},mode_table{},entity_table{},net_table{},list_table{};
struct Object {std::uintptr_t* vtable{};} client,mode,list;
alignas(16) std::array<std::byte,0x2000> local{},enemy{};
int frames{},moves{};
template<class T> void put(std::array<std::byte,0x2000>& e,int off,const T& v) {std::memcpy(e.data()+off,&v,sizeof(v));}
RecvProp props[11]{};RecvTable table{};ClientClass cls{};
ClientClass* classes(void*) {return &cls;}
void frame(void*,int) {++frames;}
bool move(void*,float,UserCmd*) {++moves;return true;}
void* networkable(void* ent) {return static_cast<char*>(ent)+8;}
bool dormant(void*) {return false;}
void* getentity(void*,int i) {return i==1?local.data():i==2?enemy.data():nullptr;}
template<std::size_t N> void fill(std::array<std::uintptr_t,N>& a) {for(std::size_t i=2;i<N-1;++i)a[i]=reinterpret_cast<std::uintptr_t>(noop);}
struct Init {
    Init() {
        fill(client_table);fill(mode_table);fill(entity_table);fill(net_table);fill(list_table);
        client={client_table.data()+2};mode={mode_table.data()+2};list={list_table.data()+2};
        client_table[8+2]=reinterpret_cast<std::uintptr_t>(classes);client_table[35+2]=reinterpret_cast<std::uintptr_t>(frame);
        mode_table[22+2]=reinterpret_cast<std::uintptr_t>(move);entity_table[5+2]=reinterpret_cast<std::uintptr_t>(networkable);
        net_table[8+2]=reinterpret_cast<std::uintptr_t>(dormant);list_table[3+2]=reinterpret_cast<std::uintptr_t>(getentity);
        auto entvt=entity_table.data()+2,netvt=net_table.data()+2;
        for(auto* e:{&local,&enemy}) {
            put(*e,0,entvt);put(*e,8,netvt);put(*e,0xc0,100);put(*e,0x12c,Vec3{0,0,64});put(*e,0x238,Vec3{-16,-16,0});put(*e,0x244,Vec3{16,16,72});
        }
        put(local,0x1e4,std::uint8_t{2});
        put(local,0xc8,2);put(enemy,0xc8,3);put(enemy,0x418,Vec3{1000,20,0});
        const char* names[]={"m_iHealth","m_lifeState","m_iTeamNum","m_vecOrigin","m_vecViewOffset[0]","m_fFlags","m_vecMins","m_vecMaxs","m_vecPunchAngle","m_nWaterLevel","m_vecVelocity[0]"};
        int offsets[]={0xc0,0xbf,0xc8,0x418,0x12c,0x430,0x238,0x244,0x1274,0x1e8,0x138};
        for(int i=0;i<11;++i) {props[i].name=names[i];props[i].offset=offsets[i];}
        table.props=props;table.count=11;table.name="DT_CSPlayer";cls.name="CCSPlayer";cls.table=&table;
    }
} init;
}
extern "C" {
void* tracecss_fixture_mode=&mode;
void* CreateInterface(const char* name,int*) {
    if(!std::strcmp(name,"VClient017"))return &client;
    if(!std::strcmp(name,"VClientEntityList003"))return &list;
    return nullptr;
}
void fixture_frame() {reinterpret_cast<void(*)(void*,int)>(client.vtable[35])(&client,5);}
bool fixture_move(UserCmd* cmd) {return reinterpret_cast<bool(*)(void*,float,UserCmd*)>(mode.vtable[22])(&mode,.015f,cmd);}
void fixture_ground(bool ground) {put(local,0x430,ground?1:0);}
void fixture_punch(Vec3 value) {put(local,0x1274,value);}
void fixture_velocity(Vec3 value) {put(local,0x138,value);}
void fixture_move_type(std::uint8_t value) {put(local,0x1e4,value);}
void fixture_water(std::uint8_t value) {put(local,0x1e8,value);}
int fixture_frames() {return frames;}
int fixture_moves() {return moves;}
}
