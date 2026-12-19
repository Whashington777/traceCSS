#include "protocol.hpp"
#include "inject.hpp"
#include "xwindow.hpp"
#include "imgui_impl_opengl2.h"
#include "app/gui.h"
#include "pages/aim_page.h"
#include "pages/visuals_page.h"
#include "pages/settings_page.h"
#include "pages/misc_page.h"
#include "helpers/widgets.h"
#include "helpers/screenshot.h"
#include <filesystem>
#include <fstream>
#include <future>
#include <thread>
#include <chrono>
#include <unordered_map>
#include <iostream>
#include <csignal>
#include <spawn.h>
#include <sys/wait.h>
#include <fcntl.h>
extern char** environ;
#include <cfloat>

namespace tracecss {
namespace fs=std::filesystem;
namespace {
void save_settings(const fs::path& file) {
    auto& a=gui::aim_settings();auto& v=gui::visual_settings();auto& m=gui::misc_settings();auto& s=gui::menu_settings();
    std::ofstream f(file.string()+".tmp");
    f<<"tracecss-settings 1\n";
    auto put=[&](const char* key,auto val){f<<key<<' '<<val<<'\n';};
    put("aim",a.enabled);put("fov",a.fov);put("smooth",a.smoothing);put("point",a.aimbone);put("key",a.keybind);
    put("aim_visible",a.visible_only);put("aim_team",a.ignore_team);put("aim_distance",a.max_distance);
    put("no_spread",a.no_spread);put("trigger",a.trigger);put("silent",a.silent_aim);put("no_visual_recoil",a.no_visual_recoil);put("recoil",a.recoil_enabled);put("recoil_return",a.recoil_return);put("recoil_strength",a.recoil_control);put("recoil_smoothing",a.recoil_smoothing);put("bhop",m.bhop_enabled);put("quick_stop",m.quick_stop);
    put("esp",v.esp_enabled);put("box",v.box_esp);put("corner",v.corner_box);put("name",v.name_esp);put("hp",v.health_bar);
    put("dot",v.head_dot);put("tracers",v.tracers);put("team",v.team_check);put("visible",v.visible_only);
    put("distance",v.max_distance);put("box_style",v.box_style);put("crosshair",v.crosshair);put("fov_circle",v.fov_circle);put("watermark",v.watermark);
    put("red",v.box_color.x);put("green",v.box_color.y);put("blue",v.box_color.z);put("alpha",v.box_color.w);
    put("scale",s.ui_scale);put("menu_key",s.menu_key);put("auto_save",s.auto_save);
    put("accent_r",s.accent_color.x);put("accent_g",s.accent_color.y);put("accent_b",s.accent_color.z);
    f.close();std::error_code ec;
    if(f)fs::rename(file.string()+".tmp",file,ec);else ec=std::make_error_code(std::errc::io_error);
    std::snprintf(m.status,sizeof(m.status),"%s",ec?"Cannot save settings":"Settings saved");
}
bool load_settings(const fs::path& file) {
    std::ifstream f(file);std::string label;int version{};
    if(!(f>>label>>version)||label!="tracecss-settings"||version!=1)return false;
    std::unordered_map<std::string,float> values;
    std::string key;float value{};for(int i=0;i<100&&f>>key>>value;++i)if(std::isfinite(value))values[key]=value;
    auto get=[&](const char* n,float fallback,float lo,float hi){auto i=values.find(n);return i==values.end()?fallback:std::clamp(i->second,lo,hi);};
    auto& a=gui::aim_settings();auto& v=gui::visual_settings();auto& m=gui::misc_settings();auto& s=gui::menu_settings();
#define LOAD_BOOL(k,d) d=get(k,d,0,1)>.5f
    LOAD_BOOL("aim",a.enabled);a.fov=get("fov",a.fov,1,45);a.smoothing=get("smooth",a.smoothing,0,100);
    a.aimbone=int(get("point",a.aimbone,0,4));a.keybind=int(get("key",a.keybind,0,ImGuiKey_NamedKey_END-1));
    LOAD_BOOL("aim_visible",a.visible_only);LOAD_BOOL("aim_team",a.ignore_team);a.max_distance=get("aim_distance",a.max_distance,5,500);
    LOAD_BOOL("no_spread",a.no_spread);LOAD_BOOL("trigger",a.trigger);LOAD_BOOL("silent",a.silent_aim);LOAD_BOOL("no_visual_recoil",a.no_visual_recoil);LOAD_BOOL("recoil",a.recoil_enabled);LOAD_BOOL("recoil_return",a.recoil_return);a.recoil_control=get("recoil_strength",a.recoil_control,0,100);a.recoil_smoothing=get("recoil_smoothing",a.recoil_smoothing,0,100);LOAD_BOOL("bhop",m.bhop_enabled);LOAD_BOOL("quick_stop",m.quick_stop);
    LOAD_BOOL("esp",v.esp_enabled);LOAD_BOOL("box",v.box_esp);LOAD_BOOL("corner",v.corner_box);LOAD_BOOL("name",v.name_esp);LOAD_BOOL("hp",v.health_bar);
    LOAD_BOOL("dot",v.head_dot);LOAD_BOOL("tracers",v.tracers);LOAD_BOOL("team",v.team_check);LOAD_BOOL("visible",v.visible_only);
    v.max_distance=get("distance",v.max_distance,50,2000);v.box_style=int(get("box_style",v.box_style,0,2));
    LOAD_BOOL("crosshair",v.crosshair);LOAD_BOOL("fov_circle",v.fov_circle);LOAD_BOOL("watermark",v.watermark);
    v.box_color={get("red",v.box_color.x,0,1),get("green",v.box_color.y,0,1),get("blue",v.box_color.z,0,1),get("alpha",v.box_color.w,0,1)};
    s.ui_scale=get("scale",s.ui_scale,75,150);s.menu_key=int(get("menu_key",s.menu_key,ImGuiKey_NamedKey_BEGIN,ImGuiKey_NamedKey_END-1));LOAD_BOOL("auto_save",s.auto_save);
    s.accent_color={get("accent_r",s.accent_color.x,0,1),get("accent_g",s.accent_color.y,0,1),get("accent_b",s.accent_color.z,0,1),1};
#undef LOAD_BOOL
    std::snprintf(m.status,sizeof(m.status),"Settings loaded");return true;
}
void draw_esp(const Snapshot& snap,float width,float height) {
    const auto& v=gui::visual_settings();const auto& a=gui::aim_settings();
    auto* dl=ImGui::GetBackgroundDrawList();ImVec2 center{width*.5f,height*.5f};
    ImU32 color=ImGui::ColorConvertFloat4ToU32(v.box_color);
    if(v.watermark) {
        char line[160];std::snprintf(line,sizeof(line),"traceCSS  |  %d players  |  %llu frames / %llu commands  |  Insert: menu",snap.count,
            static_cast<unsigned long long>(snap.frames),static_cast<unsigned long long>(snap.commands));
        dl->AddRectFilled({12,12},{ImGui::CalcTextSize(line).x+32,42},IM_COL32(12,14,19,215),6);
        dl->AddText({22,21},IM_COL32(230,232,245,255),line);
    }
    if(!snap.in_game)return;
    if(v.crosshair) {dl->AddLine({center.x-5,center.y},{center.x+5,center.y},color);dl->AddLine({center.x,center.y-5},{center.x,center.y+5},color);}
     
    if(v.fov_circle&&a.enabled) {
        float axis=std::sqrt(snap.projection.m[0][0]*snap.projection.m[0][0]+snap.projection.m[0][1]*snap.projection.m[0][1]+snap.projection.m[0][2]*snap.projection.m[0][2]);
        float radius=std::tan(std::clamp(a.fov,1.f,45.f)*.0174532925f)*width*.5f*axis;
        if(std::isfinite(radius)&&radius>1&&radius<width*2)dl->AddCircle(center,radius,IM_COL32(180,150,255,120),96);
    }
    if(!v.esp_enabled)return;
    int eligible=0,projected=0;
    for(int i=0;i<snap.count;++i) {
        const auto& p=snap.players[i];
        if((v.team_check&&p.team==snap.local_team)||(v.visible_only&&!p.visible)||
           (p.origin-snap.eye).length()*.0254f>v.max_distance)continue;
        ++eligible;
        ImVec2 pts[8];bool corner_ok[8]{};int visible_corners=0;float l=FLT_MAX,t=FLT_MAX,r=-FLT_MAX,b=-FLT_MAX;
        for(int k=0;k<8;++k) {
            Vec3 corner=p.origin+Vec3{k&1?p.maxs.x:p.mins.x,k&2?p.maxs.y:p.mins.y,k&4?p.maxs.z:p.mins.z};
            if(!project(snap.projection,corner,width,height,pts[k].x,pts[k].y))continue;
            corner_ok[k]=true;++visible_corners;
            l=std::min(l,pts[k].x);r=std::max(r,pts[k].x);t=std::min(t,pts[k].y);b=std::max(b,pts[k].y);
        }
        if(visible_corners<2||r-l<1||b-t<1||r<0||l>width||b<0||t>height||r-l>width*2||b-t>height*2)continue;
        ++projected;
        if(v.box_esp) {
            if(v.box_style==1) {
                for(int k=0;k<8;++k)for(int axis:{1,2,4})if(!(k&axis)&&corner_ok[k]&&corner_ok[k|axis])dl->AddLine(pts[k],pts[k|axis],color,1.5f);
            } else if(v.corner_box) {
                float a=(r-l)*.25f,c=(b-t)*.2f;
                for(float x:{l,r})for(float y:{t,b}) {
                    dl->AddLine({x,y},{x+(x==l?a:-a),y},color,1.5f);
                    dl->AddLine({x,y},{x,y+(y==t?c:-c)},color,1.5f);
                }
            } else {
                if(v.box_style==2)dl->AddRectFilled({l,t},{r,b},(color&0x00ffffffu)|0x28000000u);
                dl->AddRect({l-1,t-1},{r+1,b+1},IM_COL32(0,0,0,180),0.f,3.f);dl->AddRect({l,t},{r,b},color,0.f,1.5f);
            }
        }
        if(v.health_bar) {
            float fraction=std::clamp(p.health/100.f,0.f,1.f);
            dl->AddRectFilled({l-7,t-1},{l-3,b+1},IM_COL32(0,0,0,210));
            dl->AddRectFilled({l-6,b-(b-t)*fraction},{l-4,b},IM_COL32(100,220,140,255));
            char hp[16];std::snprintf(hp,sizeof(hp),"%d",p.health);dl->AddText({l-10-ImGui::CalcTextSize(hp).x,b-16},IM_COL32(245,245,245,255),hp);
        }
        if(v.name_esp) {
            auto size=ImGui::CalcTextSize(p.name);ImVec2 pos{(l+r-size.x)*.5f,t-size.y-4};
            dl->AddText({pos.x+1,pos.y+1},IM_COL32(0,0,0,220),p.name);dl->AddText(pos,IM_COL32(245,245,250,255),p.name);
        }
        float x,y;if(project(snap.projection,p.aim_point,width,height,x,y)) {
            if(v.head_dot)dl->AddCircleFilled({x,y},3,color);
            if(v.tracers)dl->AddLine({center.x,height-1},{x,y},color);
        }
    }
    if(eligible>0&&projected==0) {
        dl->AddText({22,48},IM_COL32(255,190,100,255),"ESP: players received, none project inside view");
    }
}
void demo_snapshot(Snapshot& snap) {
    snap.in_game=true;snap.count=2;snap.local_team=2;snap.frames=100;snap.commands=240;snap.timestamp_ns=now_ns();
    snap.projection.m[0][0]=.002f;snap.projection.m[1][2]=.018f;snap.projection.m[1][3]=-.8f;snap.projection.m[3][3]=1;
    for(int i=0;i<2;++i) {auto& p=snap.players[i];p.index=i+2;p.origin={float(i?280:-260),0,0};p.mins={-16,-16,0};p.maxs={16,16,72};p.aim_point=p.origin+Vec3{0,0,64};p.health=i?47:100;p.team=3;p.visible=true;std::snprintf(p.name,sizeof(p.name),"Preview player %d",i+1);}
}
}
}
int main(int argc,char** argv) {
    using namespace tracecss;
    bool self_test=false,preview=false;std::string screenshot_file;pid_t requested_pid{};int page=0;
    for(int i=1;i<argc;++i) {
        std::string a=argv[i];
        if(a=="--self-test") {self_test=true;if(i+1<argc&&argv[i+1][0]!='-')screenshot_file=argv[++i];}
        else if(a=="--preview")preview=true;
        else if(a=="--no-elevate"){}
        else if(a=="--pid"&&i+1<argc)requested_pid=std::strtol(argv[++i],nullptr,10);
        else if(a=="--page"&&i+1<argc)page=std::clamp(std::atoi(argv[++i]),0,3);
        else {std::cerr<<"Usage: tracecss-loader [--pid N] [--no-elevate] [--preview] [--self-test image.png]\n";return 2;}
    }
    fs::path bin=fs::read_symlink("/proc/self/exe").parent_path();
    fs::path library=bin/"libtracecss_runtime.so",settings=bin/"settings.cfg";
    XWindow window;std::string error;
    if(!window.open(error,!preview)) {std::cerr<<error<<'\n';return 1;}
    if(preview)window.resize(1000,700);
    IMGUI_CHECKVERSION();ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;
    io.BackendPlatformName="tracecss_x11";io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    if(!ImGui_ImplOpenGL2_Init()) {std::cerr<<"ImGui OpenGL2 backend failed\n";ImGui::DestroyContext();return 1;}
    gui::initialize();widgets::set_basic_mode(false);gui::aim_settings().fov=5;gui::aim_settings().ignore_team=true;
    gui::select_page(page);
    if(!self_test)load_settings(settings);
    Channel channel;std::vector<Process> processes=find_games();pid_t pid=requested_pid;
    if(!pid&&!processes.empty())pid=processes[0].pid;
    std::future<InjectResult> job;bool busy=false,loaded=false,attached=false,menu=true,hotkey_previous=false,done=false;
    bool launching=false;std::uint64_t launch_started=0,next_scan=0;pid_t steam_child=0;
    State state=State::waiting;Snapshot snapshot{};std::string message="Launch CS:S and connect with one button.",details;
    int frame=0;
    while(!done) {
        if(!window.poll(!attached||(menu&&window.focused()))) {
            if(busy)message="Finish or cancel the authorization dialog before closing.";else break;
        }
        if(busy&&job.wait_for(std::chrono::milliseconds(0))==std::future_status::ready) {
            auto result=job.get();busy=false;loaded=result.loaded;message=result.message;details=result.details;
            std::ofstream(bin/"inject-last.log")<<details;
        }
        if(steam_child>0&&waitpid(steam_child,nullptr,WNOHANG)==steam_child)steam_child=0;
        if(launching&&now_ns()>=next_scan) {
            next_scan=now_ns()+500000000ull;
            processes=find_games();
            if(!processes.empty()) {
                pid=processes.front().pid;
                std::ifstream maps_file("/proc/"+std::to_string(pid)+"/maps");
                std::string maps((std::istreambuf_iterator<char>(maps_file)),{});
                if(maps.find("/cstrike/bin/linux64/client.so")!=std::string::npos&&maps.find("/bin/linux64/engine.so")!=std::string::npos) {
                    message="Game modules loaded. Waiting for startup connection...";
                } else message="CS:S started. Waiting for game modules...";
            }
            if(launching&&now_ns()-launch_started>120000000000ull) {
                launching=false;message="Steam did not start CS:S within 2 minutes. Try Launch again.";
            }
        }
        bool foreground=true;
        if(attached) {
            bool exists=window.follow(pid,menu);foreground=exists&&window.focused();window.set_visible(foreground);
            bool key=window.key_down(static_cast<ImGuiKey>(gui::menu_key()));
            if(!widgets::capturing_key()&&foreground&&key&&!hotkey_previous)menu=!menu;
            hotkey_previous=key;
            if(!exists&&kill(pid,0)<0) {message="CS:S exited";done=true;}
        }
        auto& aim=gui::aim_settings();auto& misc=gui::misc_settings();
        bool aim_key_down=foreground&&aim.keybind!=0&&window.key_down(static_cast<ImGuiKey>(aim.keybind));
        if(channel.shared&&try_lock(channel.shared)) {
            auto* s=channel.shared;s->heartbeat_ns=now_ns();
            s->config.active=attached&&foreground;s->config.menu_open=menu;
            s->config.aim=aim.enabled;s->config.trigger=aim.trigger;s->config.no_spread=aim.no_spread;s->config.silent_aim=aim.silent_aim;s->config.no_visual_recoil=aim.no_visual_recoil;s->config.recoil=aim.recoil_enabled;s->config.recoil_return=aim.recoil_return;s->config.bhop=misc.bhop_enabled;s->config.quick_stop=misc.quick_stop;
            s->config.aim_fov=aim.fov;s->config.smoothing=aim.smoothing;s->config.recoil_percent=aim.recoil_control;s->config.recoil_smoothing=aim.recoil_smoothing;
            s->config.visible_only=aim.visible_only;s->config.ignore_team=aim.ignore_team;s->config.max_distance_m=aim.max_distance;s->config.aim_point=aim.aimbone;
            s->config.custom_aim_key=aim.keybind!=0;s->config.aim_key_down=aim_key_down;
            snapshot=s->snapshot;state=s->state;
            if(!busy&&state==State::ready) {loaded=true;launching=false;pid=s->game_pid;}
            if(loaded||state==State::error)message=s->status;
            if(state==State::error){launching=false;loaded=false;}
            pthread_mutex_unlock(&s->mutex);
        }
        if(loaded&&state==State::ready&&!attached) {channel.release();done=true;break;}
        if(self_test&&preview&&frame==2) {window.overlay(true);window.resize(1000,700);}
        screenshot::begin_frame();gui::prepare_frame();window.new_frame();
        bool show_gui=preview||attached;
        if(show_gui) {
            if(preview)demo_snapshot(snapshot);
            bool fresh=preview||(snapshot.timestamp_ns&&now_ns()-snapshot.timestamp_ns<1000000000ull);
            if(fresh)draw_esp(snapshot,float(window.width()),float(window.height()));
            if(preview||menu) {
                gui::render(nullptr,false);
                ImGui::SetNextWindowPos({12,float(window.height())-90},ImGuiCond_Always);
                ImGui::SetNextWindowBgAlpha(.9f);
                ImGui::Begin("Runtime",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoCollapse);
                ImGui::TextUnformatted(preview?"Preview: no process is attached":message.c_str());
                ImGui::Text("GUI %.0f FPS | %dx%d | game frames %llu | commands %llu",io.Framerate,window.width(),window.height(),
                    static_cast<unsigned long long>(snapshot.frames),static_cast<unsigned long long>(snapshot.commands));
                if(!preview&&!fresh)ImGui::TextColored({1,.65f,.3f,1},"Waiting for game frame updates (GUI is independent)");
                if(!preview&&ImGui::Button("Detach and close")) {channel.stop();done=true;}
                ImGui::End();
            }
            if(gui::consume_close_request())menu=false;
        } else {
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{20,18});
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{10,7});
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{10,12});
            ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(io.DisplaySize);
            ImGui::Begin("traceCSS",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
            ImGui::TextUnformatted("traceCSS");ImGui::TextDisabled("CS:S Linux x64");ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
            ImGui::BeginDisabled(busy||loaded||launching);
            ImGui::TextDisabled("Launch connection: no sudo / no debugger");
            ImGui::BeginDisabled(!fs::exists(library));
            if(ImGui::Button("Launch CS:S + connect",{-1,42})) {
                processes=find_games();
                if(processes.empty()) {
                    fs::path common=fs::path(std::getenv("HOME"))/".local/share/Steam/steamapps/common";
                    fs::path runtime_path=common/"SteamLinuxRuntime_sniper/run";
                    fs::path game=common/"Counter-Strike Source";
                    if(!fs::exists(runtime_path)||!fs::exists(game/"cstrike.sh")) {
                        message="CS:S or Steam Sniper runtime is missing";
                    } else if(channel.create(0,error)) {
                        std::vector<std::string> words={runtime_path.string(),"--","/usr/bin/env",
                            "LD_PRELOAD="+library.string(),"TRACECSS_CHANNEL="+channel.name,"SteamAppId=240","SteamGameId=240",
                            "/bin/bash",(game/"cstrike.sh").string(),"-game","cstrike","-fullscreen","-w","1920","-h","1080",
                            "-console","+con_enable","1","+bind","`","toggleconsole",
                            "+mat_queue_mode","0","+host_thread_mode","0"};
                        std::vector<char*> args;for(auto& word:words)args.push_back(word.data());args.push_back(nullptr);
                        posix_spawn_file_actions_t actions;posix_spawn_file_actions_init(&actions);
                        posix_spawn_file_actions_addchdir_np(&actions,game.c_str());
                        posix_spawn_file_actions_addopen(&actions,STDOUT_FILENO,(bin/"launch-last.log").c_str(),O_CREAT|O_WRONLY|O_TRUNC,0600);
                        posix_spawn_file_actions_adddup2(&actions,STDOUT_FILENO,STDERR_FILENO);
                        int rc=posix_spawn(&steam_child,args[0],&actions,nullptr,args.data(),environ);
                        posix_spawn_file_actions_destroy(&actions);
                        if(rc)message=std::string("Cannot launch CS:S: ")+std::strerror(rc);
                        else {launching=true;loaded=true;message="Starting CS:S with its Steam runtime...";}
                    } else message=error;
                } else message="Close CS:S first, then launch it here for password-free connection.";
                launch_started=now_ns();next_scan=0;
            }
            ImGui::EndDisabled();ImGui::EndDisabled();
            if(launching&&ImGui::Button("Cancel waiting")) {launching=false;message="Connection cancelled. The game keeps running.";}
            ImGui::Spacing();
            ImGui::TextColored(state==State::error?ImVec4(1,.45f,.4f,1):ImVec4(.78f,.8f,.9f,1),"%s",busy?"Working...":state==State::ready?"Connected":"Status");
            ImGui::PushTextWrapPos();ImGui::TextUnformatted(message.c_str());ImGui::PopTextWrapPos();
            if(!fs::exists(library))ImGui::TextColored({1,.5f,.4f,1},"Missing libtracecss_runtime.so next to the loader");
            if(!details.empty()&&ImGui::CollapsingHeader("Details")) {ImGui::BeginChild("log",{0,110});ImGui::TextUnformatted(details.c_str());ImGui::EndChild();}
            ImGui::TextDisabled("Insert: menu  |  None aim key: hold fire");
            ImGui::End();
            ImGui::PopStyleVar(3);
        }
        if(misc.save_requested) {save_settings(settings);misc.save_requested=false;}
        if(misc.load_requested) {if(!load_settings(settings))std::snprintf(misc.status,sizeof(misc.status),"No valid settings file");misc.load_requested=false;}
        if(self_test&&frame==8) {
            ImGui::Render();glViewport(0,0,window.width(),window.height());glClearColor(.045f,.05f,.065f,1);glClear(GL_COLOR_BUFFER_BIT);
            ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
            bool geometry_ok=!preview||(window.width()==1000&&window.height()==700);
            if(!geometry_ok) {std::cerr<<"FAIL: overlay drawable geometry "<<window.width()<<"x"<<window.height()<<"\n";return 1;}
            bool saved=screenshot_file.empty()||screenshot::save_png(screenshot_file.c_str(),window.width(),window.height(),{0,0},io.DisplaySize,io.DisplaySize);
            std::cout<<(saved?"PASS":"FAIL")<<": ImGui loader render, "<<IMGUI_VERSION<<", "<<sizeof(void*)*8<<"-bit\n";
            if(!saved)return 1;
            done=true;
        } else window.render(attached);
        ++frame;std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    channel.stop();if(!self_test&&gui::menu_settings().auto_save)save_settings(settings);
    gui::shutdown();ImGui_ImplOpenGL2_Shutdown();ImGui::DestroyContext();
    return 0;
}
