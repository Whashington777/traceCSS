#pragma once
namespace misc_page {
struct state {bool quick_stop=false,bhop_enabled=false,save_requested=false,load_requested=false;char status[96]="Hold Space to bunny hop. Insert toggles the menu.";};
void draw(state&,bool&);
}
