#include "inject.hpp"
#include "source.hpp"
#include <filesystem>
#include <dlfcn.h>
#include <thread>
#include <chrono>
#include <cstdio>
#include <array>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main() {
    using namespace tracecss;
    auto bin=std::filesystem::read_symlink("/proc/self/exe").parent_path();
    auto c=dlopen((bin/"libtracecss_fixture_client.so").c_str(),RTLD_NOW|RTLD_LOCAL);CHECK(c);
    auto e=dlopen((bin/"libtracecss_fixture_engine.so").c_str(),RTLD_NOW|RTLD_LOCAL);CHECK(e);
    auto r=dlopen((bin/"libtracecss_runtime_fixture.so").c_str(),RTLD_NOW|RTLD_LOCAL);CHECK(r);
    auto frame=reinterpret_cast<void(*)()>(dlsym(c,"fixture_frame"));
    auto move=reinterpret_cast<bool(*)(UserCmd*)>(dlsym(c,"fixture_move"));
    auto iface=reinterpret_cast<void*(*)(const char*,int*)>(dlsym(c,"CreateInterface"));
    auto client=iface("VClient017",nullptr);auto original=*static_cast<void**>(client);
    Channel channel;std::string error;CHECK(channel.create(getpid(),error));
    auto start=reinterpret_cast<int(*)(const char*)>(dlsym(r,"tracecss_start"));CHECK(start&&start(channel.name.c_str())==0);
    bool ready=false;
    for(int i=0;i<200&&!ready;++i) {
        if(try_lock(channel.shared)) {ready=channel.shared->state==State::ready;channel.shared->heartbeat_ns=now_ns();
            if(channel.shared->state==State::error)std::fprintf(stderr,"runtime: %s\n",channel.shared->status);
            pthread_mutex_unlock(&channel.shared->mutex);}
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(ready);CHECK(*static_cast<void**>(client)!=original);
    CHECK(try_lock(channel.shared));auto& cfg=channel.shared->config;
    cfg.recoil_smoothing=0;cfg.recoil_return=false;cfg.active=true;cfg.menu_open=false;cfg.bhop=true;cfg.aim=true;cfg.smoothing=0;cfg.aim_fov=45;
    pthread_mutex_unlock(&channel.shared->mutex);
    frame();
    CHECK(try_lock(channel.shared));auto snapshot=channel.shared->snapshot;pthread_mutex_unlock(&channel.shared->mutex);
    CHECK(snapshot.in_game&&snapshot.count==1&&snapshot.players[0].health==100);
    CHECK(!std::strcmp(snapshot.players[0].name,"Fixture enemy"));
    CHECK(std::abs(snapshot.projection.m[3][0]-.001f)<.000001f);
    CHECK(snapshot.projection.m[3][3]==0.f);  
    UserCmd command{};command.command_number=1;command.buttons=3;command.forward=100;CHECK(move(&command));
    CHECK((command.buttons&2)==0);CHECK(command.angles.y>.5f&&command.angles.y<2.f);
    float yaw=command.angles.y*.0174532925f;
    CHECK(std::abs(command.forward*std::cos(yaw)+command.side*std::sin(yaw)-100.f)<.01f);
    CHECK(std::abs(command.forward*std::sin(yaw)-command.side*std::cos(yaw))<.01f);
    reinterpret_cast<void(*)(bool)>(dlsym(c,"fixture_ground"))(true);
    command={};command.command_number=2;command.buttons=3;move(&command);CHECK((command.buttons&2)!=0);
    CHECK(try_lock(channel.shared));channel.shared->config.aim=false;channel.shared->config.recoil=true;pthread_mutex_unlock(&channel.shared->mutex);
    auto punch=reinterpret_cast<void(*)(Vec3)>(dlsym(c,"fixture_punch"));
    punch({});command={};command.command_number=3;command.buttons=1;move(&command);
     
    for(int n=4;n<104;++n) {
        float p=(n-3)*.05f;punch({p,p*.3f,0});
        command.command_number=n;command.buttons=1;move(&command);
        CHECK(std::abs(command.angles.x+2*p)<.001f);
        CHECK(std::abs(command.angles.y+.6f*p)<.001f);
    }
    Vec3 held=command.angles;
    command.command_number=104;move(&command);
    CHECK(angular_distance(command.angles,held)<.001f);  
    move(&command);CHECK(angular_distance(command.angles,held)<.001f);  
    command.command_number=105;command.buttons=0;move(&command);
    CHECK(angular_distance(command.angles,held)<.001f);  
    punch({3,-1,0});command.command_number=106;command.buttons=1;move(&command);
    CHECK(angular_distance(command.angles,held)<.001f);  
    punch({3.1f,-1.2f,0});command.command_number=107;move(&command);
    CHECK(std::abs(command.angles.x-held.x+.2f)<.001f);
    CHECK(std::abs(command.angles.y-held.y-.4f)<.001f);
    CHECK(try_lock(channel.shared));channel.shared->config.recoil=false;pthread_mutex_unlock(&channel.shared->mutex);
    held=command.angles;punch({4,2,0});command.command_number=108;move(&command);
    CHECK(angular_distance(command.angles,held)<.001f);  
    CHECK(try_lock(channel.shared));
    channel.shared->config.aim=true;channel.shared->config.recoil=true;
    channel.shared->config.smoothing=50;channel.shared->config.aim_fov=90;
    pthread_mutex_unlock(&channel.shared->mutex);
    punch({1,.5f,0});
    for(int n=109;n<409;++n) {command.command_number=n;command.buttons=1;move(&command);}
    Vec3 target=angle_to(snapshot.eye,snapshot.players[0].aim_point);
    CHECK(angular_distance(normalized_angles(command.angles+Vec3{2,1,0}),target)<.02f);
     
    held=command.angles;
    for(int n=409;n<459;++n) {command.command_number=n;move(&command);}
    CHECK(angular_distance(command.angles,held)<.001f);
    CHECK(try_lock(channel.shared));channel.shared->config.aim=false;
    channel.shared->config.recoil_return=true;pthread_mutex_unlock(&channel.shared->mutex);
     
    command.command_number=459;command.buttons=0;move(&command);
    punch({});command={};command.command_number=460;command.buttons=1;command.angles={20,7,0};move(&command);
    punch({3,0,0});command.command_number=461;move(&command);CHECK(command.angles.x<20);
    float low=command.angles.x;
    command.buttons=0;command.command_number=462;move(&command);
    CHECK(command.angles.x>low&&command.angles.x<20&&command.angles.y==7);
    for(int n=463;n<490;++n){command.command_number=n;move(&command);}
    CHECK(std::abs(command.angles.x-20)<.02f&&command.angles.y==7);
     
    punch({});command.command_number=490;command.buttons=1;command.angles.x=10;move(&command);
    punch({3,0,0});command.command_number=491;move(&command);low=command.angles.x;
    command.command_number=492;command.buttons=0;command.mouse_dy=1;move(&command);
    CHECK(command.angles.x==low);
    command.command_number=493;command.mouse_dy=0;move(&command);CHECK(command.angles.x==low);
     
    Source combined;std::string combined_error;CHECK(combined.initialize(combined_error));
    Config combined_cfg;combined_cfg.aim=true;combined_cfg.recoil=true;
    combined_cfg.recoil_smoothing=0;combined_cfg.recoil_return=false;combined_cfg.aim_fov=5;combined_cfg.smoothing=50;
    Snapshot combined_snap;punch({});CHECK(combined.sample(combined_snap,combined_cfg));
    Vec3 aim_target=angle_to(combined_snap.eye,combined_snap.players[0].aim_point);
    UserCmd burst{};burst.command_number=1;burst.buttons=1;burst.angles=aim_target+Vec3{1,1,0};
    CHECK(combined.command(burst,combined_cfg,combined_snap));CHECK(combined_snap.target_index==2);
    for(int n=2;n<102;++n) {
        Vec3 kick={n%2?-8.f:-6.f,n%2?-2.f:2.f,0};
        punch(kick);burst.command_number=n;combined.command(burst,combined_cfg,combined_snap);
        CHECK(combined_snap.target_index==2);
        CHECK(angular_distance(normalized_angles(burst.angles+kick*2.f),aim_target)<2.f);
    }

    combined_cfg.recoil_smoothing=40;punch({-6,2,0});
    for(int n=102;n<152;++n) {
        burst.command_number=n;combined.command(burst,combined_cfg,combined_snap);
        CHECK(combined_snap.target_index==2);
    }
    CHECK(angular_distance(normalized_angles(burst.angles+Vec3{-12,4,0}),aim_target)<.05f);
    Source soft;std::string soft_error;CHECK(soft.initialize(soft_error));
    Config soft_cfg;soft_cfg.recoil=true;soft_cfg.recoil_return=false;soft_cfg.recoil_smoothing=40;
    Snapshot soft_snap;punch({});CHECK(soft.sample(soft_snap,soft_cfg));
    UserCmd soft_cmd{};soft_cmd.buttons=1;soft_cmd.command_number=1;soft.command(soft_cmd,soft_cfg,soft_snap);
    punch({-4,1,0});soft_cmd.command_number=2;soft.command(soft_cmd,soft_cfg,soft_snap);
    CHECK(soft_cmd.angles.x>0&&soft_cmd.angles.x<8);
    float previous_pitch=soft_cmd.angles.x;
    float previous_step=previous_pitch;
    for(int n=3;n<62;++n) {
        soft_cmd.command_number=n;soft.command(soft_cmd,soft_cfg,soft_snap);
        float step=soft_cmd.angles.x-previous_pitch;
        CHECK(step>=-.00001f&&step<=previous_step+.00001f&&soft_cmd.angles.x<=8.00001f);
        previous_pitch=soft_cmd.angles.x;previous_step=step;
    }
    CHECK(std::abs(soft_cmd.angles.x-8)<.001f&&std::abs(soft_cmd.angles.y+2)<.001f);
    auto velocity=reinterpret_cast<void(*)(Vec3)>(dlsym(c,"fixture_velocity"));
    auto move_type=reinterpret_cast<void(*)(std::uint8_t)>(dlsym(c,"fixture_move_type"));
    auto water=reinterpret_cast<void(*)(std::uint8_t)>(dlsym(c,"fixture_water"));
    auto ground=reinterpret_cast<void(*)(bool)>(dlsym(c,"fixture_ground"));
    CHECK(velocity&&move_type&&water&&ground);
    soft_cfg.recoil=false;soft_cfg.quick_stop=true;ground(true);velocity({200,0,0});
    auto stop_cmd=[&](int number,float yaw=0.f){UserCmd cmd{};cmd.command_number=number;cmd.angles.y=yaw;return cmd;};
    auto stop=stop_cmd(62);CHECK(soft.command(stop,soft_cfg,soft_snap));
    CHECK(stop.forward==-450.f&&std::abs(stop.side)<.001f);
    stop=stop_cmd(63,90);soft.command(stop,soft_cfg,soft_snap);
    CHECK(std::abs(stop.forward)<.001f&&std::abs(stop.side+450)<.001f);
    stop=stop_cmd(64);stop.forward=100;soft.command(stop,soft_cfg,soft_snap);CHECK(stop.forward==100);
    ground(false);stop=stop_cmd(65);soft.command(stop,soft_cfg,soft_snap);CHECK(stop.forward==0&&stop.side==0);
    ground(true);stop=stop_cmd(66);stop.buttons=2;soft.command(stop,soft_cfg,soft_snap);CHECK(stop.forward==0);
    move_type(9);stop=stop_cmd(67);soft.command(stop,soft_cfg,soft_snap);CHECK(stop.forward==0);
    move_type(2);water(2);stop=stop_cmd(68);soft.command(stop,soft_cfg,soft_snap);CHECK(stop.forward==0);
    water(0);velocity({.5f,0,0});stop=stop_cmd(69);soft.command(stop,soft_cfg,soft_snap);CHECK(stop.forward==0);
    velocity({200,0,0});soft_cfg.quick_stop=false;stop=stop_cmd(70);soft.command(stop,soft_cfg,soft_snap);CHECK(stop.forward==0);
    Source silent;std::string silent_error;CHECK(silent.initialize(silent_error));
    Config silent_cfg;silent_cfg.aim=true;silent_cfg.silent_aim=true;silent_cfg.recoil=true;
    silent_cfg.aim_fov=5;silent_cfg.smoothing=50;silent_cfg.recoil_smoothing=100;
    Snapshot silent_snap;punch({});CHECK(silent.sample(silent_snap,silent_cfg));
    Vec3 shot_target=angle_to(silent_snap.eye,silent_snap.players[0].aim_point);
    const Vec3 camera=shot_target+Vec3{1,1,0};
    UserCmd shot{};
    for(int n=1;n<101;++n) {
        Vec3 kick={n%2?-8.f:-6.f,n%2?-2.f:2.f,0};punch(kick);
        shot={};shot.command_number=n;shot.buttons=1;shot.angles=camera;  
        silent.command(shot,silent_cfg,silent_snap);
        CHECK(silent_snap.target_index==2);
        CHECK(angular_distance(normalized_angles(shot.angles+kick*2.f),shot_target)<2.f);
    }
    CHECK(angular_distance(normalized_angles(shot.angles+Vec3{-12,4,0}),shot_target)<.02f);
    CHECK(angular_distance(camera,shot_target)>1.f);  
     
    CHECK(try_lock(channel.shared));channel.shared->config.silent_aim=true;
    channel.shared->config.aim=true;channel.shared->config.recoil=true;
    channel.shared->config.smoothing=0;channel.shared->config.aim_fov=45;
    pthread_mutex_unlock(&channel.shared->mutex);
    punch({1,.5f,0});command={};command.command_number=494;command.buttons=1;command.angles=camera;
    CHECK(!move(&command));
    CHECK(angular_distance(normalized_angles(command.angles+Vec3{2,1,0}),shot_target)<.02f);
    std::array<std::byte,256> camera_view{};
    Vec3 view_angles={10,20,1};punch({2,-1,.5f});
    std::memcpy(camera_view.data()+0x5c,&view_angles,sizeof(view_angles));
    silent_cfg.no_visual_recoil=true;CHECK(silent.camera(camera_view.data(),silent_cfg));
    Vec3 camera_result=read_at<Vec3>(camera_view.data(),0x5c);
    CHECK(camera_result.x==8&&camera_result.y==21&&camera_result.z==.5f);
    silent_cfg.no_visual_recoil=false;
    CHECK(!silent.camera(camera_view.data(),silent_cfg));
    CHECK(read_at<Vec3>(camera_view.data(),0x5c).x==8);
    auto trace_hit=reinterpret_cast<void(*)(void*,bool)>(dlsym(e,"fixture_trace_hit"));CHECK(trace_hit);
    Config trigger_cfg;trigger_cfg.trigger=true;Snapshot trigger_snap;
    punch({});CHECK(soft.sample(trigger_snap,trigger_cfg));
    auto get_entity=method<void*(*)(void*,int)>(soft.entities,3);
    trace_hit(get_entity(soft.entities,2),false);
    UserCmd trigger_cmd{};trigger_cmd.command_number=71;
    soft.command(trigger_cmd,trigger_cfg,trigger_snap);CHECK(trigger_cmd.buttons&1);
    trace_hit(nullptr,false);trigger_cmd={};trigger_cmd.command_number=72;
    soft.command(trigger_cmd,trigger_cfg,trigger_snap);CHECK(!(trigger_cmd.buttons&1));
    trace_hit(get_entity(soft.entities,2),true);trigger_cmd={};trigger_cmd.command_number=73;
    soft.command(trigger_cmd,trigger_cfg,trigger_snap);CHECK(!(trigger_cmd.buttons&1));
    trace_hit(get_entity(soft.entities,2),false);trigger_snap.players[0].team=trigger_snap.local_team;
    trigger_cmd={};trigger_cmd.command_number=74;soft.command(trigger_cmd,trigger_cfg,trigger_snap);CHECK(!(trigger_cmd.buttons&1));
    trigger_snap.players[0].team=3;trigger_cfg.menu_open=true;
    trigger_cmd={};trigger_cmd.command_number=75;soft.command(trigger_cmd,trigger_cfg,trigger_snap);CHECK(!(trigger_cmd.buttons&1));
    trace_hit(nullptr,false);
    channel.stop();frame();CHECK(*static_cast<void**>(client)==original);
    CHECK(try_lock(channel.shared));bool stopped=channel.shared->state==State::stopped;pthread_mutex_unlock(&channel.shared->mutex);CHECK(stopped);
    std::puts("PASS: netvars, runtime hooks, shared ESP snapshot, aim, recoil, bhop, hook restoration");
    return 0;
}
