#pragma once
#include "source.hpp"
namespace tracecss {
void training_update(Source* source,bool requested);
void training_disable();
const char* training_status();
}
