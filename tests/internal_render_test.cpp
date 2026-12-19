 
#include "../src/internal.cpp"
#include <limits>
namespace {
int polygons=0,uploads=0,unlocks=0,locks=0,relative_mode=-1,relative_calls=0;
unsigned char keyboard[512]{};
void noop(void*) {}
void unlock(void*) {++unlocks;}
void lock(void*) {++locks;}
void color(void*,int,int,int,int) {}
void texture(void*,int) {}
int create(void*,bool) {return 7;}
void upload(void*,int id,const unsigned char* p,int w,int h,int,bool) {if(id==7&&p&&w>0&&h>0)++uploads;}
void screen(void*,int& w,int& h) {w=1280;h=720;}
void polygon(void*,int n,tracecss::SurfaceVertex* v,bool) {
    if(n<3||n>7)std::abort();
    for(int i=0;i<n;++i)if(!std::isfinite(v[i].x)||!std::isfinite(v[i].y))std::abort();
    ++polygons;
}
unsigned mouse(int* x,int* y) {*x=200;*y=200;return 0;}
const unsigned char* keys(int* n) {*n=512;return keyboard;}
int relative(int n) {++relative_calls;relative_mode=n;return 0;}
}
int main() {
    using namespace tracecss;
    std::array<std::uintptr_t,131> table{};
    for(int i=2;i<130;++i)table[i]=reinterpret_cast<std::uintptr_t>(noop);
    auto set=[&](int slot,auto fn){table[slot+2]=reinterpret_cast<std::uintptr_t>(fn);};
    set(10,::color);set(31,::upload);set(32,::texture);set(37,::create);set(38,::screen);
    set(61,::unlock);set(62,::lock);set(102,::polygon);
    auto* vtable=table.data()+2;surface=&vtable;
    Module module;module.executable.push_back({1,std::numeric_limits<std::uintptr_t>::max()});
    std::string error;
    if(!lock_hook.prepare(surface,module,62,reinterpret_cast<void*>(on_lock),error))return 1;
    Source game;Config settings;Snapshot state;
    source=&game;config=&settings;snapshot=&state;
    tracecss::mouse=::mouse;tracecss::keys=::keys;tracecss::relative=::relative;
    paint();
    if(uploads!=1||polygons<50||relative_mode!=0||!settings.menu_open)return 2;
    const int calls_before_close=relative_calls;
    const int unlocks_before_close=unlocks;
    keyboard[73]=1;paint();
    if(settings.menu_open||relative_calls!=calls_before_close||locks!=0||unlocks!=unlocks_before_close)return 3;
     
    on_lock(surface);
    if(locks!=1)return 7;
    keyboard[73]=0;paint();keyboard[73]=1;paint();
    if(!settings.menu_open||relative_mode!=0||uploads!=1)return 4;
    int initial_uploads=uploads;
    gui::set_scale(150);paint();
    if(uploads<=initial_uploads||uploaded_atlas_revision!=fonts::atlas_revision())return 8;
    int scaled_uploads=uploads;paint();
    if(uploads!=scaled_uploads)return 9;
    gui::set_scale(100);paint();
    if(uploads!=scaled_uploads+1||uploaded_atlas_revision!=fonts::atlas_revision())return 10;
    state.in_game=true;state.local_team=2;state.count=1;
    state.projection.m[0][0]=.01f;state.projection.m[1][2]=.01f;state.projection.m[3][3]=1;
    state.players[0].team=3;state.players[0].health=80;
    state.players[0].mins={-16,-16,0};state.players[0].maxs={16,16,72};
    std::snprintf(state.players[0].name,64,"Fixture player");
    ImGui::SetCurrentContext(context);ImGui::GetIO().MouseDrawCursor=false;
    const int before=polygons;
    ImGui::NewFrame();draw_esp();ImGui::Render();render(ImGui::GetDrawData());
    if(polygons<=before)return 6;
    const int calls_before_shutdown=relative_calls;
    const int locks_before_shutdown=locks;
    internal_shutdown();
    if(relative_calls!=calls_before_shutdown||locks!=locks_before_shutdown)return 5;
    std::printf("Internal menu: %d recorded polygons, one font upload, Insert and game-owned cursor closing passed\n",polygons);
}
