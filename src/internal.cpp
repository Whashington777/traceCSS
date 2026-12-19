#include "internal.hpp"
#include "training.hpp"
#include "sdl_symbols.hpp"
#include "libc_compat.hpp"
#include "imgui.h"
#include "app/gui.h"
#include "helpers/widgets.h"
#include "helpers/fonts.h"
#include "helpers/screenshot.h"
#include "pages/visuals_page.h"
#include "pages/aim_page.h"
#include "pages/misc_page.h"
#include <dlfcn.h>
#include <array>
#include "clip.hpp"
#include <cstring>
#include <cstdio>

namespace tracecss {
namespace {
Source* source{};Config* config{};Snapshot* snapshot{};
void *surface{},*panel{};Module surface_module,panel_module;
VtableHook paint_hook,lock_hook;
ImGuiContext* context{};
bool menu=true,stop=false,initialized=false;
std::uintptr_t target_panel{};
std::uint64_t last_frame=0;
int font_texture=0;bool insert_previous=false;
unsigned uploaded_atlas_revision=0;
int projected_boxes=0;

using PaintFn=void(*)(void*,std::uintptr_t,bool,bool);
using LockFn=void(*)(void*);
using MouseFn=unsigned(*)(int*,int*);
using KeysFn=const unsigned char*(*)(int*);
using RelativeFn=int(*)(int);
MouseFn mouse{};KeysFn keys{};RelativeFn relative{};
Vec3 frozen_angles{};
using Vertex=SurfaceVertex;
void* get_interface(const Module& m,const char* name) {
    auto h=dlopen(m.path.c_str(),RTLD_NOW|RTLD_NOLOAD);
    auto factory=h?reinterpret_cast<void*(*)(const char*,int*)>(dlsym(h,"CreateInterface")):nullptr;
    return factory?factory(name,nullptr):nullptr;
}
void menu_mode(bool open) {
    if(open&&snapshot)frozen_angles=snapshot->angles;
    menu=open;config->menu_open=open;

    if(open) {
        if(relative)relative(0);
        method<void(*)(void*)>(surface,61)(surface);
    }
}
void on_lock(void* self) {
    if(menu)method<void(*)(void*)>(self,61)(self);
    else lock_hook.original<LockFn>(62)(self);
}

void render(ImDrawData* data) {
    auto setcolor=method<void(*)(void*,int,int,int,int)>(surface,10);
    auto settexture=method<void(*)(void*,int)>(surface,32);
    auto polygon=method<void(*)(void*,int,Vertex*,bool)>(surface,102);
    for(auto* list:data->CmdLists)for(const auto& cmd:list->CmdBuffer) {
        if(cmd.UserCallback) {if(cmd.UserCallback!=ImDrawCallback_ResetRenderState)cmd.UserCallback(list,&cmd);continue;}
        settexture(surface,int(cmd.GetTexID()));
        for(unsigned i=0;i+2<cmd.ElemCount;i+=3) {
            const ImDrawVert* v[3];
            for(int k=0;k<3;++k)v[k]=&list->VtxBuffer[list->IdxBuffer[cmd.IdxOffset+i+k]+cmd.VtxOffset];
            unsigned c=v[0]->col;

            int alpha=int(((v[0]->col>>24)+(v[1]->col>>24)+(v[2]->col>>24))/3);
            if(!alpha)continue;
            setcolor(surface,c&255,(c>>8)&255,(c>>16)&255,alpha);
            std::array<Vertex,3> triangle;
            for(int k=0;k<3;++k)triangle[k]={v[k]->pos.x,v[k]->pos.y,v[k]->uv.x,v[k]->uv.y};
            auto verts=clip_triangle(triangle,cmd.ClipRect.x,cmd.ClipRect.y,cmd.ClipRect.z,cmd.ClipRect.w);
            if(verts.count>=3)polygon(surface,verts.count,verts.vertices.data(),true);
        }
    }
}
void draw_esp() {
    projected_boxes=0;
    const auto& visual=gui::visual_settings();
    if(!snapshot->in_game||!visual.esp_enabled)return;
    auto* draw=ImGui::GetBackgroundDrawList();auto size=ImGui::GetIO().DisplaySize;
    ImU32 color=ImGui::ColorConvertFloat4ToU32(visual.box_color);
    for(int i=0;i<snapshot->count;++i) {
        const auto& p=snapshot->players[i];
        if((visual.team_check&&p.team==snapshot->local_team)||(visual.visible_only&&!p.visible))continue;
        float l=1e8f,t=1e8f,r=-1e8f,b=-1e8f;int corners=0;
        for(int k=0;k<8;++k) {
            auto point=p.origin+Vec3{k&1?p.maxs.x:p.mins.x,k&2?p.maxs.y:p.mins.y,k&4?p.maxs.z:p.mins.z};
            float x,y;if(!project(snapshot->projection,point,size.x,size.y,x,y))continue;
            ++corners;l=std::min(l,x);r=std::max(r,x);t=std::min(t,y);b=std::max(b,y);
        }
        if(corners<2||r<0||l>size.x||b<0||t>size.y||r-l>size.x*2||b-t>size.y*2)continue;
        ++projected_boxes;
        if(visual.box_esp)draw->AddRect({l,t},{r,b},color);
        if(visual.health_bar) {
            draw->AddRectFilled({l-6,t},{l-3,b},IM_COL32(20,20,20,255));
            draw->AddRectFilled({l-6,b-(b-t)*std::clamp(p.health/100.f,0.f,1.f)},{l-3,b},IM_COL32(90,230,130,255));
            char hp[16];std::snprintf(hp,sizeof(hp),"%d",p.health);draw->AddText({r+4,t},IM_COL32_WHITE,hp);
        }
        if(visual.name_esp)draw->AddText({l,t-17},IM_COL32_WHITE,p.name);
    }
}
void draw_menu() {
    gui::render(nullptr,false);
    if(gui::consume_close_request())menu_mode(false);
    auto& aim=gui::aim_settings();auto& misc=gui::misc_settings();
    config->aim=aim.enabled;config->trigger=aim.trigger;config->silent_aim=aim.silent_aim;config->no_visual_recoil=aim.no_visual_recoil;config->no_spread=aim.no_spread;config->recoil=aim.recoil_enabled;config->recoil_return=aim.recoil_return;config->bhop=misc.bhop_enabled;config->quick_stop=misc.quick_stop;
    config->aim_fov=aim.fov;config->smoothing=aim.smoothing;config->recoil_percent=aim.recoil_control;config->recoil_smoothing=aim.recoil_smoothing;
    config->visible_only=aim.visible_only;config->ignore_team=aim.ignore_team;
    config->aim_point=aim.aimbone;config->max_distance_m=aim.max_distance;
}
void upload_fonts() {
    unsigned char* pixels;int w,h;auto& io=ImGui::GetIO();
    io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    if(!font_texture)font_texture=method<int(*)(void*,bool)>(surface,37)(surface,true);
    method<void(*)(void*,int,const unsigned char*,int,int,int,bool)>(surface,31)(surface,font_texture,pixels,w,h,1,true);
    io.Fonts->SetTexID(ImTextureID(font_texture));
    uploaded_atlas_revision=fonts::atlas_revision();
    std::fprintf(stderr,"[tracecss] font atlas revision=%u size=%dx%d texture=%d\n",uploaded_atlas_revision,w,h,font_texture);
}

void paint() {
    if(stop)return;
    auto* previous=ImGui::GetCurrentContext();
    if(!initialized) {
        context=ImGui::CreateContext();ImGui::SetCurrentContext(context);
        auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;
        io.BackendRendererName="tracecss_vgui_surface030";
        gui::initialize();widgets::set_basic_mode(false);upload_fonts();
        initialized=true;menu_mode(true);
    }
    ImGui::SetCurrentContext(context);auto& io=ImGui::GetIO();
    int w,h;method<void(*)(void*,int&,int&)>(surface,38)(surface,w,h);
    if(w<1||h<1) {ImGui::SetCurrentContext(previous);return;}
    io.DisplaySize={float(w),float(h)};
    auto now=now_ns();io.DeltaTime=last_frame?std::clamp(float(now-last_frame)/1e9f,.001f,.1f):1.f/60;last_frame=now;
    int count=0;const unsigned char* keyboard=keys?keys(&count):nullptr;
    auto down=[&](int code){return keyboard&&code<count&&keyboard[code];};
    bool insert=down(73);if(insert&&!insert_previous)menu_mode(!menu);insert_previous=insert;
    int x=0,y=0;unsigned buttons=mouse?mouse(&x,&y):0;
    io.AddMousePosEvent(float(x),float(y));
    io.AddMouseButtonEvent(0,menu&&(buttons&1));io.AddMouseButtonEvent(1,menu&&(buttons&4));
    io.AddKeyEvent(ImGuiKey_Escape,menu&&down(41));
    io.AddKeyEvent(ImGuiKey_Tab,menu&&down(43));io.AddKeyEvent(ImGuiKey_Enter,menu&&down(40));
    io.AddKeyEvent(ImGuiKey_LeftArrow,menu&&down(80));io.AddKeyEvent(ImGuiKey_RightArrow,menu&&down(79));
    io.AddKeyEvent(ImGuiKey_UpArrow,menu&&down(82));io.AddKeyEvent(ImGuiKey_DownArrow,menu&&down(81));
    io.MouseDrawCursor=menu;
     
    source->sample(*snapshot,*config);
    screenshot::begin_frame();gui::prepare_frame();
    if(!io.Fonts->TexRef.GetTexID()||uploaded_atlas_revision!=fonts::atlas_revision())upload_fonts();
    ImGui::NewFrame();draw_esp();if(menu)draw_menu();
    training_update(source,config->no_spread);
    if(menu&&config->no_spread)ImGui::GetForegroundDrawList()->AddText({16,16},IM_COL32_WHITE,training_status());
    static std::uint64_t diagnostic=0;
    if(now-diagnostic>5000000000ull) {
        diagnostic=now;
        std::fprintf(stderr,"[tracecss] paint game=%d players=%d boxes=%d sample=%llu screen=%dx%d matrix_w=%.3f %.3f %.3f %.3f\n",
            snapshot->in_game,snapshot->count,projected_boxes,(unsigned long long)snapshot->frames,w,h,
            snapshot->projection.m[3][0],snapshot->projection.m[3][1],snapshot->projection.m[3][2],snapshot->projection.m[3][3]);
    }
    if(menu&&ImGui::IsKeyPressed(ImGuiKey_Escape,false))menu_mode(false);
    ImGui::Render();render(ImGui::GetDrawData());
    ImGui::SetCurrentContext(previous);
}
void on_paint(void* self,std::uintptr_t p,bool repaint,bool allow) {
    paint_hook.original<PaintFn>(42)(self,p,repaint,allow);
    if(stop)return;
    if(!target_panel) {
        const char* name=method<const char*(*)(void*,std::uintptr_t)>(self,37)(self,p);
        char buffer[64]{};
        if(name) {iovec l{buffer,63},r{const_cast<char*>(name),63};process_vm_readv(getpid(),&l,1,&r,1,0);}
        if(!std::strcmp(buffer,"FocusOverlayPanel"))target_panel=p;
    }
    if(p!=target_panel)return;
    method<void(*)(void*,std::uintptr_t,bool)>(surface,8)(surface,p,false);
    paint();
    method<void(*)(void*,std::uintptr_t)>(surface,9)(surface,p);
}
}
bool internal_prepare(Source* s,Config* c,Snapshot* sn,std::string& error) {
    auto sm=Module::find("/bin/linux64/vguimatsurface.so"),pm=Module::find("/bin/linux64/vgui2.so");
    if(!sm||!pm) {error="Waiting for game's VGUI modules";return false;}
    if(sm->build_id!="8553a249afe5f37e0652f06fb0c7b7b20b9c6c2f"||
       pm->build_id!="b76d593286c4f0c1741f083ef6f3afefb620a297") {
        error="Unsupported VGUI module BuildID";return false;
    }
    surface_module=*sm;panel_module=*pm;
    surface=get_interface(*sm,"VGUI_Surface030");panel=get_interface(*pm,"VGUI_Panel009");
    if(!surface||!panel) {error="Missing VGUI Surface030 / Panel009";return false;}
    if(!paint_hook.prepare(panel,*pm,42,reinterpret_cast<void*>(on_paint),error)||
       !lock_hook.prepare(surface,*sm,62,reinterpret_cast<void*>(on_lock),error))return false;
    source=s;config=c;snapshot=sn;config->active=true;config->menu_open=true;
    mouse=reinterpret_cast<MouseFn>(sdl_symbol("SDL_GetMouseState"));
    keys=reinterpret_cast<KeysFn>(sdl_symbol("SDL_GetKeyboardState"));
    relative=reinterpret_cast<RelativeFn>(sdl_symbol("SDL_SetRelativeMouseMode"));
    if(!mouse||!keys||!relative) {error="SDL input APIs unavailable";return false;}
    paint_hook.install();lock_hook.install();return true;
}
void internal_shutdown() {training_disable();menu_mode(false);stop=true;paint_hook.restore();lock_hook.restore();}
bool internal_menu_open(){return menu;}
Vec3 internal_menu_angles(){return frozen_angles;}
bool internal_wants_stop(){return stop;}
}
