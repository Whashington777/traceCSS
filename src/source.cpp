#include "source.hpp"
#include "libc_compat.hpp"
#include <link.h>
#include <elf.h>
#include <dlfcn.h>
#include <atomic>
#include <cstdio>
#include <functional>
#include <array>

namespace tracecss {
namespace {
std::string text(const char* p,std::size_t max=256) {
    std::string s;
    for(std::size_t i=0;p&&i<max;++i) {char c; if(!safe_read(p+i,c)||!c)break;s+=c;}
    return s;
}
int find_prop(RecvTable* t,const char* wanted,int base=0,int depth=0) {
    RecvTable table{};
    if(depth>20||!t||!safe_read(t,table)||table.count<0||table.count>4096)return -1;
    for(int i=0;i<table.count;++i) {
        RecvProp p{};if(!safe_read(table.props+i,p)||p.offset<0||p.offset>0x100000)continue;
        if(text(p.name)==wanted)return base+p.offset;
        if(p.child) {int n=find_prop(p.child,wanted,base+p.offset,depth+1);if(n>=0)return n;}
    }
    return -1;
}
void* interface(const Module& m,const char* name) {
    void* handle=dlopen(m.path.c_str(),RTLD_NOW|RTLD_NOLOAD);
    if(!handle)return nullptr;
    auto fn=reinterpret_cast<void*(*)(const char*,int*)>(dlsym(handle,"CreateInterface"));
    return fn?fn(name,nullptr):nullptr;
}
struct alignas(16) AlignedVec {float x{},y{},z{},w{};};
struct alignas(16) Ray {
    AlignedVec start,delta,start_offset,extents;
    bool is_ray=true,is_swept=true;
};
static_assert(offsetof(Ray,is_ray)==64 && sizeof(Ray)==80);
struct TraceFilter {
    void* skip;
    explicit TraceFilter(void* s):skip(s){}
    virtual bool ShouldHitEntity(void* entity,int) {return entity!=skip;}
    virtual int GetTraceType() const {return 0;}
};
}
bool Module::contains_code(std::uintptr_t p) const {
    for(auto [a,b]:executable)if(p>=a&&p<b)return true;
    return false;
}
std::optional<Module> Module::find(const char* suffix) {
    struct Search {const char* suffix;std::optional<Module> result;} search{suffix,{}};
    dl_iterate_phdr([](dl_phdr_info* info,std::size_t,void* arg){
        auto& s=*static_cast<Search*>(arg);
        std::string path=info->dlpi_name?info->dlpi_name:"";
        if(!path.ends_with(s.suffix))return 0;
        Module m; m.path=path;m.bias=info->dlpi_addr;
        for(int i=0;i<info->dlpi_phnum;++i) {
            const auto& p=info->dlpi_phdr[i];
            if(p.p_type==PT_LOAD&&(p.p_flags&PF_X))m.executable.emplace_back(m.bias+p.p_vaddr,m.bias+p.p_vaddr+p.p_memsz);
            if(p.p_type!=PT_NOTE||p.p_memsz>65536)continue;
            auto cur=m.bias+p.p_vaddr,end=cur+p.p_memsz;
            while(cur+sizeof(ElfW(Nhdr))<=end) {
                ElfW(Nhdr) note{};if(!safe_read(reinterpret_cast<void*>(cur),note))break;
                auto name=cur+sizeof(note),desc=name+((note.n_namesz+3)&~3u);
                auto next=desc+((note.n_descsz+3)&~3u);
                if(next<=cur||next>end)break;
                if(note.n_type==NT_GNU_BUILD_ID&&note.n_descsz<=64&&text(reinterpret_cast<char*>(name),4)=="GNU") {
                    for(unsigned k=0;k<note.n_descsz;++k) {unsigned char c{};safe_read(reinterpret_cast<void*>(desc+k),c);char h[3];std::snprintf(h,sizeof(h),"%02x",c);m.build_id+=h;}
                }
                cur=next;
            }
        }
        s.result=std::move(m);return 1;
    },&search);
    return search.result;
}
bool Source::initialize(std::string& error) {
#ifdef TRACECSS_FIXTURE
    auto c=Module::find("tracecss_fixture_client.so"),e=Module::find("tracecss_fixture_engine.so");
#else
    auto c=Module::find("/cstrike/bin/linux64/client.so"),e=Module::find("/bin/linux64/engine.so");
#endif
    if(!c||!e) {error="Waiting for CS:S x64 client.so and engine.so";return false;}
    client_module=*c;engine_module=*e;
#ifndef TRACECSS_FIXTURE
    if(c->build_id!="841df5427fa31646b9d6bdfbf0cec34ff1551f0c"||e->build_id!="a897e8fd69fff915bd84769509436d61cdd528c7") {
        error="CS:S updated: installed binaries are not supported. Runtime hooks were not installed.";
        std::fprintf(stderr,"[tracecss] Unsupported profile: client=%s engine=%s; expected client=841df5427fa31646b9d6bdfbf0cec34ff1551f0c engine=a897e8fd69fff915bd84769509436d61cdd528c7\n",c->build_id.c_str(),e->build_id.c_str());
        return false;
    }
#endif
    client=interface(*c,"VClient017");engine=interface(*e,"VEngineClient014");
    entities=interface(*c,"VClientEntityList003");traces=interface(*e,"EngineTraceClient003");
    if(!client||!engine||!entities||!traces) {error="Required Source interfaces are unavailable";return false;}
    auto getclasses=method<ClientClass*(*)(void*)>(client,8);
    if(!getclasses) {error="GetAllClasses is unavailable";return false;}
    RecvTable* player=nullptr;
    ClientClass* head=getclasses(client);
    for(int i=0;head&&i<4096;++i) {
        ClientClass k{};if(!safe_read(head,k))break;
        RecvTable table{};
        if(k.table&&safe_read(k.table,table)&&text(table.name)=="DT_CSPlayer") {player=k.table;break;}
        head=k.next;
    }
    if(!player) {error="Waiting for DT_CSPlayer";return false;}
    auto field=[&](const char* n){return find_prop(player,n);};
    offsets={field("m_iHealth"),field("m_lifeState"),field("m_iTeamNum"),field("m_vecOrigin"),
        field("m_vecViewOffset[0]"),field("m_fFlags"),field("m_vecMins"),field("m_vecMaxs"),field("m_vecPunchAngle"),field("m_nWaterLevel"),field("m_vecVelocity[0]")};
    if(offsets.health!=0xc0||offsets.life!=0xbf||offsets.team!=0xc8||offsets.origin!=0x418||offsets.view!=0x12c||
       offsets.flags!=0x430||offsets.mins!=0x238||offsets.maxs!=0x244||offsets.punch!=0x1274||offsets.velocity!=0x138) {
        error="RecvTable validation failed: player layout does not match this profile";return false;
    }
#ifdef TRACECSS_FIXTURE
    auto h=dlopen(c->path.c_str(),RTLD_NOW|RTLD_NOLOAD);
    auto addr=dlsym(h,"tracecss_fixture_mode");mode=addr?read_at<void*>(addr,0):nullptr;
#else
    mode=read_at<void*>(reinterpret_cast<void*>(c->bias+0x1048380),0);
#endif
    if(!mode) {error="Waiting for ClientMode";return false;}
    return true;
}
bool Source::visible(Vec3 eye,Vec3 point,void* target) {
    if(!eye.finite()||!point.finite())return false;
    Ray ray{};Vec3 d=point-eye;
    ray.start={eye.x,eye.y,eye.z,0};ray.delta={d.x,d.y,d.z,0};ray.is_swept=d.length()>.001f;
    TraceFilter filter(local_);
    alignas(16) std::array<std::byte,256> result{};
    auto fn=method<void(*)(void*,const Ray&,unsigned,TraceFilter*,void*)>(traces,4);
    if(!fn)return false;
    fn(traces,ray,0x4600400bu,&filter,result.data());
    float fraction{};void* hit{};bool allsolid{};
    std::memcpy(&fraction,result.data()+44,4);std::memcpy(&allsolid,result.data()+54,1);std::memcpy(&hit,result.data()+88,8);
    return !allsolid&&std::isfinite(fraction)&&(fraction>.97f||hit==target);
}
bool Source::trigger(const UserCmd& cmd,const Config& cfg,const Snapshot& snap) {
    if(!cfg.trigger||!cmd.angles.finite()||!snap.eye.finite())return false;
    Vec3 punch=read_at<Vec3>(local_,offsets.punch);
    if(!punch.finite())return false;
    Vec3 angles=cmd.angles+punch*2.f;
    constexpr float rad=.017453292519943295f;
    float pitch=angles.x*rad,yaw=angles.y*rad;
    Vec3 direction{std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),-std::sin(pitch)};
    Ray ray{};ray.start={snap.eye.x,snap.eye.y,snap.eye.z,0};
    direction=direction*8192.f;ray.delta={direction.x,direction.y,direction.z,0};ray.is_swept=true;
    TraceFilter filter(local_);alignas(16) std::array<std::byte,256> result{};
    auto trace=method<void(*)(void*,const Ray&,unsigned,TraceFilter*,void*)>(traces,4);
    auto entity=method<void*(*)(void*,int)>(entities,3);
    if(!trace||!entity)return false;
    trace(traces,ray,0x4600400bu,&filter,result.data());
    bool solid{};void* hit{};float fraction{};
    std::memcpy(&solid,result.data()+54,1);std::memcpy(&fraction,result.data()+44,4);
    std::memcpy(&hit,result.data()+88,8);
    if(solid||!hit||!std::isfinite(fraction)||fraction<0||fraction>=1)return false;
    for(int i=0;i<snap.count;++i) {
        const auto& player=snap.players[i];
        if(player.health<=0||player.team<2||player.team==snap.local_team)continue;
        if(entity(entities,player.index)==hit)return true;
    }
    return false;
}
bool Source::sample(Snapshot& out,const Config& cfg) {
    auto frames=out.frames+1;
    out={};out.frames=frames;out.commands=commands_;out.timestamp_ns=now_ns();local_=nullptr;
    auto ingame=method<bool(*)(void*)>(engine,26);
    if(!ingame||!ingame(engine))return false;
    int local_index=method<int(*)(void*)>(engine,12)(engine);
    auto entity=method<void*(*)(void*,int)>(entities,3);
    if(local_index<1||local_index>max_players||!entity)return false;
    local_=entity(entities,local_index);
    if(!local_)return false;
    Vec3 origin=read_at<Vec3>(local_,offsets.origin),view=read_at<Vec3>(local_,offsets.view);
    out.eye=origin+view;out.local_team=read_at<int>(local_,offsets.team);
    if(!out.eye.finite()) {local_=nullptr;return false;}
    method<void(*)(void*,Vec3&)>(engine,19)(engine,out.angles);
    method<void(*)(void*,int&,int&)>(engine,5)(engine,out.width,out.height);
    auto matrix=method<const Matrix*(*)(void*)>(engine,36)(engine);
    if(!matrix||!safe_read(matrix,out.projection)||out.width<1||out.height<1)return false;
    out.in_game=true;
    int limit=std::clamp(method<int(*)(void*)>(engine,21)(engine),1,max_players);
    for(int i=1;i<=limit&&out.count<max_players;++i) {
        if(i==local_index)continue;
        void* ent=entity(entities,i);if(!ent)continue;
        int hp=read_at<int>(ent,offsets.health);
        if(hp<=0||hp>1000||read_at<std::uint8_t>(ent,offsets.life)!=0)continue;
        auto netfn=method<void*(*)(void*)>(ent,5);
        if(!netfn||!client_module.contains_code(reinterpret_cast<std::uintptr_t>(netfn)))continue;
        void* net=netfn(ent);if(!net)continue;
        auto dormant=method<bool(*)(void*)>(net,8);
        if(!dormant||!client_module.contains_code(reinterpret_cast<std::uintptr_t>(dormant))||dormant(net))continue;
        Player p{};p.index=i;p.health=hp;p.team=read_at<int>(ent,offsets.team);
        p.origin=read_at<Vec3>(ent,offsets.origin);
#ifndef TRACECSS_FIXTURE
        auto absolute=reinterpret_cast<const Vec3*(*)(void*)>(client_module.bias+0x6e3950);
        Vec3 abs{};if(safe_read(absolute(ent),abs)&&abs.finite())p.origin=abs;
#endif
        p.mins=read_at<Vec3>(ent,offsets.mins);p.maxs=read_at<Vec3>(ent,offsets.maxs);
        if(!p.origin.finite()||!p.mins.finite()||!p.maxs.finite()||p.maxs.z-p.mins.z<8.f||p.maxs.z-p.mins.z>180.f)continue;
        float ratio=cfg.aim_point==0?.90f:cfg.aim_point==1?.80f:cfg.aim_point==2?.65f:.48f;
        p.aim_point=p.origin+Vec3{(p.mins.x+p.maxs.x)*.5f,(p.mins.y+p.maxs.y)*.5f,p.mins.z+(p.maxs.z-p.mins.z)*ratio};
        p.visible=visible(out.eye,p.aim_point,ent);
        alignas(8) std::array<char,0x84> info{};
        if(method<bool(*)(void*,int,void*)>(engine,8)(engine,i,info.data())) {
            std::memcpy(p.name,info.data(),31);p.name[31]=0;
        }
        if(!p.name[0])std::snprintf(p.name,sizeof(p.name),"Player %d",i);
        out.players[out.count++]=p;
    }
    return true;
}
bool Source::command(UserCmd& cmd,const Config& cfg,Snapshot& snap) {
    ++commands_;snap.target_index=0;
    if(!cfg.active||cfg.menu_open||!snap.in_game||!local_||cmd.command_number<=0||
       read_at<int>(local_,offsets.health)<=0||read_at<std::uint8_t>(local_,offsets.life)!=0) {silent_tracking_=false;recoil_return_.reset();previous_compensation_={};recoil_tracking_=false;recoil_command_=0;return false;}
    if(silent_mode_!=cfg.silent_aim) {
        silent_mode_=cfg.silent_aim;silent_tracking_=false;
        previous_compensation_={};recoil_tracking_=false;recoil_return_.reset();
    }
    if(cmd.command_number!=recoil_command_+1)silent_tracking_=false;
    if(cfg.bhop&&(cmd.buttons&2u)) {
        int flags=read_at<int>(local_,offsets.flags);
        int water=offsets.water>=0?read_at<std::uint8_t>(local_,offsets.water):0;
        if(!(flags&1)&&water<2)cmd.buttons&=~2u;
    }
    bool triggered=trigger(cmd,cfg,snap);
    if(triggered)cmd.buttons|=1u;
    bool braking=false;
    if(cfg.quick_stop&&std::abs(cmd.forward)<.01f&&std::abs(cmd.side)<.01f&&
       !(cmd.buttons&(2u|8u|16u|512u|1024u))&&
       (read_at<int>(local_,offsets.flags)&1)&&
       read_at<std::uint8_t>(local_,offsets.move_type)==2&&
       (offsets.water<0||read_at<std::uint8_t>(local_,offsets.water)<2)) {
        Vec3 velocity=read_at<Vec3>(local_,offsets.velocity);
        float speed=std::hypot(velocity.x,velocity.y);
        if(velocity.finite()&&std::isfinite(speed)&&speed>2.f&&cmd.angles.finite()) {
            float yaw=cmd.angles.y*.017453292519943295f;
            float scale=std::min(10.f,450.f/speed);
            cmd.forward=(-velocity.x*std::cos(yaw)-velocity.y*std::sin(yaw))*scale;
            cmd.side=(-velocity.x*std::sin(yaw)+velocity.y*std::cos(yaw))*scale;
            braking=true;
        }
    }
    Vec3 before=cmd.angles,punch=read_at<Vec3>(local_,offsets.punch);
    if(!before.finite()||!punch.finite()||std::abs(punch.x)>45.f||std::abs(punch.y)>45.f) {
        silent_tracking_=false;recoil_return_.reset();previous_compensation_={};recoil_tracking_=false;return braking;
    }
    float factor=std::clamp(cfg.recoil_percent,0.f,100.f)/100.f;
    bool firing=(cmd.buttons&1u)!=0;
    const bool return_step=recoil_return_.observe(!cfg.silent_aim&&cfg.recoil&&cfg.recoil_return&&factor>0.f,
        firing,before.x,cmd.command_number);
    const bool control=cfg.recoil&&firing&&factor>0.f;
    Vec3 compensation=control?Vec3{punch.x*2.f*factor,punch.y*2.f*factor,0}:Vec3{};

    if(control&&recoil_tracking_&&cmd.command_number==recoil_command_)return false;
    if(!control) {previous_compensation_={};recoil_tracking_=false;}
    if(control&&(!recoil_tracking_||cmd.command_number!=recoil_command_+1))
        previous_compensation_=compensation;
    if(control&&!cfg.silent_aim) {
        float response=1.f/(1.f+std::clamp(cfg.recoil_smoothing,0.f,100.f)*.1f);
        compensation=previous_compensation_+(compensation-previous_compensation_)*response;
    }
    Vec3 uncorrected=cfg.silent_aim?before:normalized_angles(before+previous_compensation_);
    bool aiming=cfg.aim&&(cfg.custom_aim_key?cfg.aim_key_down:firing);
    const Player* best=nullptr;
    float best_fov=std::clamp(cfg.aim_fov,.1f,90.f);
    if(aiming)for(int i=0;i<snap.count;++i) {
        const Player& p=snap.players[i];
        if((cfg.ignore_team&&p.team==snap.local_team)||(cfg.visible_only&&!p.visible)||
           (p.aim_point-snap.eye).length()*.0254f>cfg.max_distance_m)continue;
        Vec3 desired=angle_to(snap.eye,p.aim_point);

        float fov=angular_distance(control?uncorrected:before,desired);
        if(fov<best_fov) {best_fov=fov;best=&p;}
    }
    bool changed=braking||triggered;
    if(best) {
        Vec3 target=angle_to(snap.eye,best->aim_point);

        Vec3 base=control?uncorrected:before;
        if(cfg.silent_aim&&silent_tracking_&&silent_target_==best->index) {
            Vec3 mouse_delta={yaw_normalize(before.x-silent_input_.x),yaw_normalize(before.y-silent_input_.y),0};
            base=normalized_angles(silent_view_+mouse_delta);
        }
        Vec3 aim=smooth_angles(base,target,cfg.smoothing);
        if(cfg.silent_aim) {
            silent_view_=aim;silent_input_=before;silent_target_=best->index;silent_tracking_=true;
        }
        cmd.angles=normalized_angles(aim-compensation);
        snap.target_index=best->index;changed=true;
    } else if(control) {
        silent_tracking_=false;
        Vec3 delta=cfg.silent_aim?compensation:compensation-previous_compensation_;
        if(std::abs(delta.x)>.00001f||std::abs(delta.y)>.00001f) {
            cmd.angles=normalized_angles(before-delta);changed=true;
        }
    }
    if(!best)silent_tracking_=false;
    if(best)recoil_return_.pending=false;
    else if(!firing&&return_step) {
        float pitch=recoil_return_.step(before.x,cmd.mouse_dy!=0);
        if(pitch!=before.x){cmd.angles.x=pitch;changed=true;}
    }
    previous_compensation_=compensation;recoil_tracking_=control;recoil_command_=cmd.command_number;
    if(changed) {
        constexpr float rad=.017453292519943295f;
        float delta=yaw_normalize(cmd.angles.y-before.y)*rad;
        float f=cmd.forward,s=cmd.side;
        cmd.forward=std::clamp(std::cos(delta)*f-std::sin(delta)*s,-450.f,450.f);
        cmd.side=std::clamp(std::sin(delta)*f+std::cos(delta)*s,-450.f,450.f);
    }
    return changed;
}
bool Source::camera(void* view,const Config& cfg) {
    if(!cfg.active||!cfg.no_visual_recoil||!local_||!view||
       read_at<int>(local_,offsets.health)<=0||read_at<std::uint8_t>(local_,offsets.life)!=0)return false;
    Vec3 angles=read_at<Vec3>(view,0x5c),punch=read_at<Vec3>(local_,offsets.punch);
    if(!angles.finite()||!punch.finite()||std::abs(punch.x)>45||std::abs(punch.y)>45)return false;
    Vec3 corrected=angles-punch;
    std::memcpy(static_cast<char*>(view)+0x5c,&corrected,sizeof(corrected));
    return true;
}
void VtableHook::replace(std::size_t slot,void* replacement) {
    if(object_&&slot+2<clone_.size())clone_[slot+2]=reinterpret_cast<std::uintptr_t>(replacement);
}
bool VtableHook::prepare(void* object,const Module& module,std::size_t slot,void* replacement,std::string& error) {
    if(!object||!safe_read(object,original_)||!original_) {error="Invalid interface vtable";return false;}
    std::size_t count=0;
    for(;count<256;++count) {
        auto fn=read_at<std::uintptr_t>(original_,count*sizeof(void*));
        if(!module.contains_code(fn))break;
    }
    if(count<=slot||count==256) {error="Unexpected interface vtable size";return false;}
    clone_.resize(count+2);
    iovec dest{clone_.data(),clone_.size()*sizeof(void*)},src{original_-2,clone_.size()*sizeof(void*)};
    if(process_vm_readv(getpid(),&dest,1,&src,1,0)!=ssize_t(dest.iov_len)) {error="Cannot copy interface vtable";return false;}
    clone_[slot+2]=reinterpret_cast<std::uintptr_t>(replacement);object_=object;return true;
}
void VtableHook::install() {
    if(object_)std::atomic_ref<std::uintptr_t>(*static_cast<std::uintptr_t*>(object_)).store(reinterpret_cast<std::uintptr_t>(clone_.data()+2),std::memory_order_release);
}
void VtableHook::restore() {
    if(!object_)return;
    auto current=reinterpret_cast<std::uintptr_t>(clone_.data()+2);
    std::atomic_ref<std::uintptr_t>(*static_cast<std::uintptr_t*>(object_)).compare_exchange_strong(current,reinterpret_cast<std::uintptr_t>(original_),std::memory_order_acq_rel);
}
}
