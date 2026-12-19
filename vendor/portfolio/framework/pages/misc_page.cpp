#include "misc_page.h"
#include "helpers/settings_panel.h"
#include "helpers/widgets.h"
namespace misc_page {
void draw(state& s,bool& drag) {
    auto* dl=ImGui::GetWindowDrawList();auto p=settings_panel::content_origin();float w=settings_panel::content_width();
    settings_panel::draw_header(dl,p,"Misc");
    auto box=settings_panel::draw_box(dl,{p.x,p.y+settings_panel::header_block_h("Misc")},w,4);
    widgets::checkbox_row("css_bhop","Bunny hop (hold Space)",&s.bhop_enabled,settings_panel::row_rect(box,0),drag);
    widgets::checkbox_row("css_quick_stop","Quick stop (release WASD)",&s.quick_stop,settings_panel::row_rect(box,1),drag);
    s.save_requested|=widgets::button_row("css_save","Save settings",settings_panel::row_rect(box,2),drag);
    s.load_requested|=widgets::button_row("css_load","Load settings",settings_panel::row_rect(box,3),drag);
    dl->AddText({box.Min.x,box.Max.y+16},ImGui::GetColorU32(ImGuiCol_Text),s.status);
    settings_panel::finalize_scroll(box.Max.y+48);
}
}
