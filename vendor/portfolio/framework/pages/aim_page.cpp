#include "aim_page.h"
#include "helpers/settings_panel.h"
#include "helpers/widgets.h"
#include "theme/layout.h"
namespace {
template<class F> float panel(ImVec2 p,float w,const char* title,int rows,F build) {
    auto* dl=ImGui::GetWindowDrawList();settings_panel::draw_header(dl,p,title);
    auto box=settings_panel::draw_box(dl,{p.x,p.y+settings_panel::header_block_h(title)},w,rows);
    build(dl,box);return p.y+settings_panel::panel_block_h(title,rows);
}
}
namespace aim_page {
void draw(state& s,bool& drag) {
    auto p=settings_panel::content_origin();float l=settings_panel::column_left_width(),r=settings_panel::column_right_width();
    float bottom=panel(p,l,"Aimbot",7,[&](ImDrawList*,const ImRect& b){
        static const char* points[]={"Head (bounds)","Neck","Chest","Stomach","Pelvis"};
        widgets::checkbox_row("aim_enabled","Enable aimbot",&s.enabled,settings_panel::row_rect(b,0),drag);
        widgets::slider_row("aim_smooth","Smoothing",&s.smoothing,0,100,settings_panel::row_rect(b,1),drag);
        widgets::combo_row("aim_bone","Aim point",&s.aimbone,points,5,settings_panel::row_rect(b,2),drag);
        widgets::keybind_row("aim_key","Key (none = fire)",&s.keybind,settings_panel::row_rect(b,3),drag);
        widgets::slider_row("aim_fov","FOV (degrees)",&s.fov,1,45,settings_panel::row_rect(b,4),drag);
        widgets::slider_row("aim_dist","Max distance (m)",&s.max_distance,5,500,settings_panel::row_rect(b,5),drag);
        widgets::checkbox_row("aim_silent","Silent aim",&s.silent_aim,settings_panel::row_rect(b,6),drag);
    });
    ImVec2 right{p.x+l+layout::column_gap,p.y};
    float rb=panel(right,r,"Targeting",3,[&](ImDrawList*,const ImRect& b){
        widgets::checkbox_row("aim_visible","Visible only",&s.visible_only,settings_panel::row_rect(b,0),drag);
        widgets::checkbox_row("aim_team","Skip teammates",&s.ignore_team,settings_panel::row_rect(b,1),drag);
        widgets::checkbox_row("aim_trigger","Trigger (crosshair)",&s.trigger,settings_panel::row_rect(b,2),drag);
    });
    rb=panel({right.x,rb+12},r,"Recoil",6,[&](ImDrawList*,const ImRect& b){
        widgets::checkbox_row("recoil_enabled","Recoil control",&s.recoil_enabled,settings_panel::row_rect(b,0),drag);
        widgets::slider_row("aim_recoil","Strength (%)",&s.recoil_control,0,100,settings_panel::row_rect(b,1),drag);
        widgets::slider_row("recoil_smoothing","Recoil smoothing",&s.recoil_smoothing,0,100,settings_panel::row_rect(b,2),drag);
        widgets::checkbox_row("recoil_return","Return vertically",&s.recoil_return,settings_panel::row_rect(b,3),drag);
        widgets::checkbox_row("no_visual_recoil","No visual recoil",&s.no_visual_recoil,settings_panel::row_rect(b,4),drag);
        widgets::checkbox_row("no_spread","No spread (local bots)",&s.no_spread,settings_panel::row_rect(b,5),drag);
    });
    settings_panel::finalize_scroll(ImMax(bottom,rb));
}
}
