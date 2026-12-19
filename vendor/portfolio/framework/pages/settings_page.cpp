#include "settings_page.h"
#include "helpers/settings_panel.h"
#include "helpers/widgets.h"
namespace settings_page {
void draw(state& s,bool& drag) {
    auto* dl=ImGui::GetWindowDrawList();auto p=settings_panel::content_origin();float w=settings_panel::content_width();
    settings_panel::draw_header(dl,p,"Menu");
    auto b=settings_panel::draw_box(dl,{p.x,p.y+settings_panel::header_block_h("Menu")},w,4);
    widgets::color_row("set_accent","Accent color",&s.accent_color,settings_panel::row_rect(b,0),drag);
    widgets::slider_row("set_scale","Scale (%)",&s.ui_scale,75,150,settings_panel::row_rect(b,1),drag);
    widgets::keybind_row("set_menu_key","Menu key",&s.menu_key,settings_panel::row_rect(b,2),drag);
    widgets::checkbox_row("css_autosave","Save settings on exit",&s.auto_save,settings_panel::row_rect(b,3),drag);
    settings_panel::finalize_scroll(b.Max.y);
}
}
