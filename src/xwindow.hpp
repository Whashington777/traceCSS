#pragma once
#include <X11/Xlib.h>
#include <GL/glx.h>
#include <X11/extensions/shape.h>
#include "imgui.h"
#include <string>
#include <sys/types.h>

namespace tracecss {
class XWindow {
    Display* display_{};Window window_{},game_{};GLXContext context_{};Colormap colormap_{};
    Atom delete_atom_{};bool overlay_{},input_{};int width_=520,height_=380;
    double last_time_{};int x_=-9999,y_=-9999;bool visible_=true;
public:
    bool open(std::string& error,bool dialog=true);
    void close();
    ~XWindow(){close();}
    bool poll(bool input);
    void new_frame();
    void render(bool transparent);
    bool follow(pid_t game,bool interactive);
    void overlay(bool enabled);
    bool key_down(ImGuiKey key) const;
    bool focused() const;
    void set_visible(bool visible);
    void resize(int width,int height);
    int width() const{return width_;}
    int height() const{return height_;}
private:
    Window game_window(pid_t pid) const;
};
}
