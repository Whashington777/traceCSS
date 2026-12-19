#include "../src/training.cpp"
#include <limits>
#include <cstdio>
namespace {
bool loop=true;int who=0,seed_seen=0;float accuracy_seen=-1,spread_seen=-1,sound_seen=-1;
std::uintptr_t engine_table[80]{},channel_table[8]{};
struct Object{std::uintptr_t* table;} engine{engine_table},channel{channel_table};
void* get_channel(void*){return &channel;}
bool is_loopback(void*){return loop;}
int local_index(void*){return 1;}
void record(int player,const tracecss::Vec3*,const tracecss::Vec3*,int,int,int seed,float accuracy,float spread,float sound){
    who=player;seed_seen=seed;accuracy_seen=accuracy;spread_seen=spread;sound_seen=sound;
}
void* fixture(const std::array<unsigned char,15>& prologue,bool server) {
    auto* p=static_cast<unsigned char*>(mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0));
    if(p==MAP_FAILED)return nullptr;std::memcpy(p,prologue.data(),15);
    const unsigned char client_tail[]={0x41,0x5d,0x41,0x5e,0x41,0x5f,0x5d};
    const unsigned char server_tail[]={0x41,0x5c,0x41,0x5d,0x41,0x5e,0x41,0x5f,0x5d};
    auto* tail=server?server_tail:client_tail;int length=server?sizeof(server_tail):sizeof(client_tail);
    std::memcpy(p+15,tail,length);
    unsigned char jump[]={0xff,0x25,0,0,0,0,0,0,0,0,0,0,0,0};
    auto fn=reinterpret_cast<void*>(record);std::memcpy(jump+6,&fn,8);std::memcpy(p+15+length,jump,14);
    mprotect(p,4096,PROT_READ|PROT_EXEC);return p;
}
}
int main(){
    using namespace tracecss;
    Source game;game.engine=&::engine;game.engine_module.executable.push_back({1,std::numeric_limits<std::uintptr_t>::max()});source=&game;
    engine_table[72]=reinterpret_cast<std::uintptr_t>(get_channel);engine_table[12]=reinterpret_cast<std::uintptr_t>(local_index);
    channel_table[6]=reinterpret_cast<std::uintptr_t>(is_loopback);
    auto* client=fixture(client_bytes,false);auto* server=fixture(server_bytes,true);
    if(!client||!server)return 1;
    if(!client_hook.install(client,reinterpret_cast<void*>(client_shot),client_bytes)||
       !server_hook.install(server,reinterpret_cast<void*>(server_shot),server_bytes))return 2;
    auto call=[&](void* target,int player){reinterpret_cast<Shot>(target)(player,nullptr,nullptr,28,0,123,.2f,.3f,.7f);};
    enabled=true;call(client,1);
    if(who!=1||seed_seen!=123||accuracy_seen!=0||spread_seen!=0||sound_seen!=.7f)return 3;
    call(server,1);if(accuracy_seen!=0||spread_seen!=0||seed_seen!=123)return 4;
    call(server,2);if(accuracy_seen!=.2f||spread_seen!=.3f)return 5;
    loop=false;call(server,1);if(accuracy_seen!=.2f||spread_seen!=.3f)return 6;
    loop=true;training_disable();call(client,1);if(accuracy_seen!=.2f||spread_seen!=.3f)return 7;
    std::puts("Local shooter only, both shot hooks, remote rejection, seed forwarding, disable passed");
}
