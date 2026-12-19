#include "source.hpp"
#include <array>
#include <cstring>
using namespace tracecss;
namespace {
void noop(){}
std::array<std::uintptr_t,67> engine_table{},trace_table{};
struct Object {std::uintptr_t* vtable{};} engine,trace;
void* trace_hit{};bool trace_solid{};
Matrix projection;
Matrix view;
bool in_game(void*) {return true;}
int local(void*) {return 1;}
int maxclients(void*) {return 2;}
void size(void*,int& w,int& h) {w=1280;h=720;}
void angles(void*,Vec3& a) {a={};}
const Matrix* matrix(void*) {return &projection;}
const Matrix* view_matrix(void*) {return &view;}
bool info(void*,int i,void* buffer) {std::memset(buffer,0,0x84);std::strcpy(static_cast<char*>(buffer),i==2?"Fixture enemy":"Fixture local");return true;}
void ray(void*,const void*,unsigned,void*,void* result) {std::memset(result,0,104);float f=trace_hit?.5f:1;std::memcpy(static_cast<char*>(result)+44,&f,4);
std::memcpy(static_cast<char*>(result)+88,&trace_hit,8);std::memcpy(static_cast<char*>(result)+54,&trace_solid,1);}
struct Init {
    Init() {
        for(int i=2;i<66;++i)engine_table[i]=trace_table[i]=reinterpret_cast<std::uintptr_t>(noop);
        engine.vtable=engine_table.data()+2;trace.vtable=trace_table.data()+2;
        engine.vtable[26]=reinterpret_cast<std::uintptr_t>(in_game);engine.vtable[12]=reinterpret_cast<std::uintptr_t>(local);
        engine.vtable[21]=reinterpret_cast<std::uintptr_t>(maxclients);engine.vtable[5]=reinterpret_cast<std::uintptr_t>(size);
        engine.vtable[19]=reinterpret_cast<std::uintptr_t>(angles);engine.vtable[36]=reinterpret_cast<std::uintptr_t>(matrix);
        engine.vtable[37]=reinterpret_cast<std::uintptr_t>(view_matrix);
        engine.vtable[8]=reinterpret_cast<std::uintptr_t>(info);trace.vtable[4]=reinterpret_cast<std::uintptr_t>(ray);
        view.m[0][0]=view.m[1][1]=view.m[2][2]=view.m[3][3]=1;
        projection.m[0][1]=.002f;projection.m[1][2]=.02f;projection.m[3][0]=.001f;
    }
} init;
}
extern "C" void* CreateInterface(const char* name,int*) {
    if(!std::strcmp(name,"VEngineClient014"))return &engine;
    if(!std::strcmp(name,"EngineTraceClient003"))return &trace;
    return nullptr;
}

extern "C" void fixture_trace_hit(void* hit,bool solid){trace_hit=hit;trace_solid=solid;}
