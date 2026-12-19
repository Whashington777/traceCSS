#include "helpers/screenshot.h"
 
namespace screenshot {
state& get(){static state s;return s;}
void begin_frame(){get().capture_frame=false;}
void request(){}
void set_bounds(ImVec2 min,ImVec2 max){get().bounds_min=min;get().bounds_max=max;get().bounds_valid=true;}
}
