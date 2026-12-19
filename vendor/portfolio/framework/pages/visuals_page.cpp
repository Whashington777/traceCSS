#include "visuals_page.h"
#include "helpers/settings_panel.h"
#include "helpers/widgets.h"
#include "theme/layout.h"
namespace {
template<class F> float panel(ImVec2 p,float w,const char* title,int rows,F build) {
    auto* dl=ImGui::GetWindowDrawList();settings_panel::draw_header(dl,p,title);
    auto box=settings_panel::draw_box(dl,{p.x,p.y+settings_panel::header_block_h(title)},w,rows);
    build(box);return p.y+settings_panel::panel_block_h(title,rows);
}
}
namespace visuals_page {
void draw(state& s,bool& drag) {
    auto p=settings_panel::content_origin();float l=settings_panel::column_left_width(),r=settings_panel::column_right_width();
    float bottom=panel(p,l,"Player ESP",8,[&](const ImRect& b){
        widgets::checkbox_row("vis_esp","Enable ESP",&s.esp_enabled,settings_panel::row_rect(b,0),drag);
        widgets::checkbox_row("vis_box","Bounding box",&s.box_esp,settings_panel::row_rect(b,1),drag);
        widgets::checkbox_row("vis_corner","Corner box",&s.corner_box,settings_panel::row_rect(b,2),drag);
        widgets::checkbox_row("vis_name","Name",&s.name_esp,settings_panel::row_rect(b,3),drag);
        widgets::checkbox_row("vis_health","Health bar + HP",&s.health_bar,settings_panel::row_rect(b,4),drag);
        widgets::color_row("vis_box_color","Box color",&s.box_color,settings_panel::row_rect(b,5),drag);
        widgets::checkbox_row("vis_head","Aim point dot",&s.head_dot,settings_panel::row_rect(b,6),drag);
        widgets::checkbox_row("vis_trace","Tracers",&s.tracers,settings_panel::row_rect(b,7),drag);
    });
    ImVec2 right{p.x+l+layout::column_gap,p.y};
    float rb=panel(right,r,"Filters",4,[&](const ImRect& b){
        static const char* styles[]={"2D","3D","Filled"};
        widgets::checkbox_row("vis_team","Skip teammates",&s.team_check,settings_panel::row_rect(b,0),drag);
        widgets::checkbox_row("vis_visible","Visible only",&s.visible_only,settings_panel::row_rect(b,1),drag);
        widgets::slider_row("vis_dist","Max distance (m)",&s.max_distance,50,2000,settings_panel::row_rect(b,2),drag);
        widgets::combo_row("vis_box_style","Box style",&s.box_style,styles,3,settings_panel::row_rect(b,3),drag);
    });
    rb=panel({right.x,rb+12},r,"HUD",3,[&](const ImRect& b){
        widgets::checkbox_row("vis_cross","Crosshair",&s.crosshair,settings_panel::row_rect(b,0),drag);
        widgets::checkbox_row("vis_fov","Aim FOV circle",&s.fov_circle,settings_panel::row_rect(b,1),drag);
        widgets::checkbox_row("vis_mark","Runtime status",&s.watermark,settings_panel::row_rect(b,2),drag);
    });
    settings_panel::finalize_scroll(ImMax(bottom,rb));
}
}
