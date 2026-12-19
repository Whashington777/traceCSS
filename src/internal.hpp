#pragma once
#include "source.hpp"
namespace tracecss {
 
bool internal_prepare(Source* source,Config* config,Snapshot* snapshot,std::string& error);
void internal_shutdown();
bool internal_menu_open();
Vec3 internal_menu_angles();
bool internal_wants_stop();
}
