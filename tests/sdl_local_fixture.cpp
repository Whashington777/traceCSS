extern "C" int SDL_SetRelativeMouseMode(int mode) {return mode+10;}
extern "C" unsigned SDL_GetMouseState(int* x,int* y) {*x=12;*y=34;return 1;}
extern "C" const unsigned char* SDL_GetKeyboardState(int* count) {static unsigned char keys[512]{};*count=512;return keys;}
