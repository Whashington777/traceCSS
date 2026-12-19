#include "xwindow.hpp"
#include "protocol.hpp"
#include "imgui_impl_opengl2.h"
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/extensions/shape.h>
#include <unistd.h>
#include <array>
#include <cstdlib>

namespace tracecss {
namespace {
KeySym keysym(ImGuiKey key) {
    if(key>=ImGuiKey_A&&key<=ImGuiKey_Z)return XK_a+(key-ImGuiKey_A);
    if(key>=ImGuiKey_0&&key<=ImGuiKey_9)return XK_0+(key-ImGuiKey_0);
    if(key>=ImGuiKey_F1&&key<=ImGuiKey_F24)return XK_F1+(key-ImGuiKey_F1);
    switch(key) {
    case ImGuiKey_Tab:return XK_Tab;case ImGuiKey_LeftArrow:return XK_Left;case ImGuiKey_RightArrow:return XK_Right;
    case ImGuiKey_UpArrow:return XK_Up;case ImGuiKey_DownArrow:return XK_Down;case ImGuiKey_PageUp:return XK_Page_Up;
    case ImGuiKey_PageDown:return XK_Page_Down;case ImGuiKey_Home:return XK_Home;case ImGuiKey_End:return XK_End;
    case ImGuiKey_Insert:return XK_Insert;case ImGuiKey_Delete:return XK_Delete;case ImGuiKey_Backspace:return XK_BackSpace;
    case ImGuiKey_Space:return XK_space;case ImGuiKey_Enter:return XK_Return;case ImGuiKey_Escape:return XK_Escape;
    case ImGuiKey_LeftCtrl:return XK_Control_L;case ImGuiKey_RightCtrl:return XK_Control_R;
    case ImGuiKey_LeftShift:return XK_Shift_L;case ImGuiKey_RightShift:return XK_Shift_R;
    case ImGuiKey_LeftAlt:return XK_Alt_L;case ImGuiKey_RightAlt:return XK_Alt_R;
    case ImGuiKey_LeftSuper:return XK_Super_L;case ImGuiKey_RightSuper:return XK_Super_R;
    case ImGuiKey_Minus:return XK_minus;case ImGuiKey_Equal:return XK_equal;case ImGuiKey_Comma:return XK_comma;
    case ImGuiKey_Period:return XK_period;case ImGuiKey_Slash:return XK_slash;
    default:return NoSymbol;
    }
}
unsigned long property(Display* d,Window w,const char* name,Atom type) {
    Atom actual{};int format{};unsigned long count{},left{};unsigned char* bytes{};unsigned long out{};
    if(XGetWindowProperty(d,w,XInternAtom(d,name,False),0,1,False,type,&actual,&format,&count,&left,&bytes)==Success&&bytes) {
        if(format==32&&count)out=*reinterpret_cast<unsigned long*>(bytes);
        XFree(bytes);
    }
    return out;
}
int ignore_x_error(Display*,XErrorEvent*) {return 0;}
}
bool XWindow::open(std::string& error,bool dialog) {
    XInitThreads();display_=XOpenDisplay(nullptr);
    if(!display_) {error="Cannot open X11/XWayland display";return false;}
    XSetErrorHandler(ignore_x_error);
    int attrs[]={GLX_X_RENDERABLE,True,GLX_DRAWABLE_TYPE,GLX_WINDOW_BIT,GLX_RENDER_TYPE,GLX_RGBA_BIT,
        GLX_X_VISUAL_TYPE,GLX_TRUE_COLOR,GLX_RED_SIZE,8,GLX_GREEN_SIZE,8,GLX_BLUE_SIZE,8,GLX_ALPHA_SIZE,8,GLX_DOUBLEBUFFER,True,None};
    int count{};GLXFBConfig* configs=glXChooseFBConfig(display_,DefaultScreen(display_),attrs,&count);
    XVisualInfo* visual{};GLXFBConfig chosen{};
    for(int i=0;configs&&i<count;++i) {
        auto* v=glXGetVisualFromFBConfig(display_,configs[i]);
        if(v&&v->depth==32) {visual=v;chosen=configs[i];break;}if(v)XFree(v);
    }
    if(configs)XFree(configs);
    if(!visual) {error="An ARGB OpenGL visual is required for the transparent overlay";return false;}
    Window root=RootWindow(display_,visual->screen);
    colormap_=XCreateColormap(display_,root,visual->visual,AllocNone);
    XSetWindowAttributes a{};a.colormap=colormap_;a.border_pixel=0;a.background_pixel=0;
    a.event_mask=StructureNotifyMask|KeyPressMask|KeyReleaseMask|ButtonPressMask|ButtonReleaseMask|PointerMotionMask|FocusChangeMask|ExposureMask;
    window_=XCreateWindow(display_,root,200,180,width_,height_,0,visual->depth,InputOutput,visual->visual,
        CWColormap|CWBorderPixel|CWBackPixel|CWEventMask,&a);
    context_=glXCreateNewContext(display_,chosen,GLX_RGBA_TYPE,nullptr,True);XFree(visual);
    if(!window_||!context_||!glXMakeCurrent(display_,window_,context_)) {error="Cannot create OpenGL context";return false;}
    XStoreName(display_,window_,"traceCSS / loader");
    if(dialog) {
        Atom type=XInternAtom(display_,"_NET_WM_WINDOW_TYPE_DIALOG",False);
        XChangeProperty(display_,window_,XInternAtom(display_,"_NET_WM_WINDOW_TYPE",False),XA_ATOM,32,PropModeReplace,reinterpret_cast<unsigned char*>(&type),1);
        XSizeHints hints{};hints.flags=PMinSize|PMaxSize;hints.min_width=hints.max_width=width_;hints.min_height=hints.max_height=height_;
        XSetWMNormalHints(display_,window_,&hints);
    }
    auto pid=static_cast<unsigned long>(getpid());
    XChangeProperty(display_,window_,XInternAtom(display_,"_NET_WM_PID",False),XA_CARDINAL,32,PropModeReplace,reinterpret_cast<unsigned char*>(&pid),1);
    delete_atom_=XInternAtom(display_,"WM_DELETE_WINDOW",False);XSetWMProtocols(display_,window_,&delete_atom_,1);
    XMapWindow(display_,window_);XFlush(display_);
    last_time_=now_ns()/1e9;return true;
}
void XWindow::close() {
    if(!display_)return;
    if(context_) {glXMakeCurrent(display_,None,nullptr);glXDestroyContext(display_,context_);context_=nullptr;}
    if(window_) {XDestroyWindow(display_,window_);window_=0;}
    if(colormap_) {XFreeColormap(display_,colormap_);colormap_=0;}
    XCloseDisplay(display_);display_=nullptr;
}
bool XWindow::key_down(ImGuiKey key) const {
    if(!display_)return false;
    if(key>=ImGuiKey_MouseLeft&&key<=ImGuiKey_MouseX2) {
        Window r,c;int a,b,x,y;unsigned mask{};
        XQueryPointer(display_,window_,&r,&c,&a,&b,&x,&y,&mask);
        int i=key-ImGuiKey_MouseLeft;

        unsigned masks[]={Button1Mask,Button3Mask,Button2Mask,0,0};return (mask&masks[i])!=0;
    }
    auto sym=keysym(key);if(sym==NoSymbol)return false;
    unsigned code=XKeysymToKeycode(display_,sym);std::array<char,32> state{};XQueryKeymap(display_,state.data());
    return code&&((state[code/8]>>(code%8))&1);
}
bool XWindow::poll(bool input) {
    auto& io=ImGui::GetIO();
    while(XPending(display_)) {
        XEvent event;XNextEvent(display_,&event);
        if(event.type==ClientMessage&&static_cast<Atom>(event.xclient.data.l[0])==delete_atom_)return false;
        if(event.type==DestroyNotify&&event.xdestroywindow.window==window_)return false;
        if(event.type==ConfigureNotify&&event.xconfigure.window==window_) {width_=event.xconfigure.width;height_=event.xconfigure.height;}
        if(!input)continue;
        if(event.type==ButtonPress) {
            if(event.xbutton.button==4)io.AddMouseWheelEvent(0,1);
            if(event.xbutton.button==5)io.AddMouseWheelEvent(0,-1);
        }
        if(event.type==KeyPress) {
            char data[64]{};KeySym sym;int n=XLookupString(&event.xkey,data,sizeof(data)-1,&sym,nullptr);
            if(n>0&&!(event.xkey.state&ControlMask)&&static_cast<unsigned char>(data[0])>=32)io.AddInputCharactersUTF8(data);
        }
    }
    Window r,c;int rx,ry,x,y;unsigned mask{};
    XQueryPointer(display_,window_,&r,&c,&rx,&ry,&x,&y,&mask);
    io.AddMousePosEvent(input?float(x):-FLT_MAX,input?float(y):-FLT_MAX);
    io.AddMouseButtonEvent(0,input&&(mask&Button1Mask));io.AddMouseButtonEvent(1,input&&(mask&Button3Mask));io.AddMouseButtonEvent(2,input&&(mask&Button2Mask));
    std::array<char,32> state{};XQueryKeymap(display_,state.data());
    static std::array<unsigned,ImGuiKey_NamedKey_END> codes=[](Display* d) {
        std::array<unsigned,ImGuiKey_NamedKey_END> out{};
        for(int k=ImGuiKey_Tab;k<=ImGuiKey_F24;++k) {
            auto sym=keysym(static_cast<ImGuiKey>(k));if(sym)out[k]=XKeysymToKeycode(d,sym);
        }
        return out;
    }(display_);
    auto down=[&](ImGuiKey k){unsigned code=codes[k];return input&&code&&((state[code/8]>>(code%8))&1);};
    for(int k=ImGuiKey_Tab;k<=ImGuiKey_F24;++k)if(keysym(static_cast<ImGuiKey>(k)))io.AddKeyEvent(static_cast<ImGuiKey>(k),down(static_cast<ImGuiKey>(k)));
    io.AddKeyEvent(ImGuiMod_Ctrl,down(ImGuiKey_LeftCtrl)||down(ImGuiKey_RightCtrl));
    io.AddKeyEvent(ImGuiMod_Shift,down(ImGuiKey_LeftShift)||down(ImGuiKey_RightShift));
    io.AddKeyEvent(ImGuiMod_Alt,down(ImGuiKey_LeftAlt)||down(ImGuiKey_RightAlt));
    io.AddKeyEvent(ImGuiMod_Super,down(ImGuiKey_LeftSuper)||down(ImGuiKey_RightSuper));
    return true;
}
void XWindow::new_frame() {

    XWindowAttributes actual{};
    if(XGetWindowAttributes(display_,window_,&actual)&&actual.width>0&&actual.height>0) {
        width_=actual.width;height_=actual.height;
    }
    glXMakeCurrent(display_,None,nullptr);
    glXMakeCurrent(display_,window_,context_);
    double now=now_ns()/1e9;auto& io=ImGui::GetIO();
    io.DisplaySize={float(width_),float(height_)};io.DisplayFramebufferScale={1,1};
    io.DeltaTime=std::clamp(float(now-last_time_),.001f,.1f);last_time_=now;
    ImGui_ImplOpenGL2_NewFrame();ImGui::NewFrame();
}
void XWindow::render(bool transparent) {
    ImGui::Render();glViewport(0,0,width_,height_);glClearColor(.045f,.05f,.065f,transparent?0.f:1.f);
    if(transparent)glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT);ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());
    glXSwapBuffers(display_,window_);
}
Window XWindow::game_window(pid_t pid) const {
    Atom actual{};int format{};unsigned long count{},left{};unsigned char* bytes{};
    Window root=DefaultRootWindow(display_),best=0;int area=0;
    auto check=[&](Window w){
        if(w==window_||property(display_,w,"_NET_WM_PID",XA_CARDINAL)!=static_cast<unsigned long>(pid))return;
        XWindowAttributes a{};if(XGetWindowAttributes(display_,w,&a)&&a.map_state==IsViewable&&a.width*a.height>area) {best=w;area=a.width*a.height;}
    };
    if(XGetWindowProperty(display_,root,XInternAtom(display_,"_NET_CLIENT_LIST",False),0,4096,False,XA_WINDOW,&actual,&format,&count,&left,&bytes)==Success&&bytes) {
        if(format==32)for(unsigned long i=0;i<count;++i)check(reinterpret_cast<Window*>(bytes)[i]);
        XFree(bytes);
    }
    if(!best) {
        Window parent,rr,*children{};unsigned n{};
        if(XQueryTree(display_,root,&rr,&parent,&children,&n)) {for(unsigned i=0;i<n;++i)check(children[i]);if(children)XFree(children);}
    }
    return best;
}
void XWindow::overlay(bool enabled) {
    if(overlay_==enabled)return;
    overlay_=enabled;input_=true;
    if(enabled) {
        XWindowAttributes old_attributes{};
        XGetWindowAttributes(display_,window_,&old_attributes);
        XSetWindowAttributes attrs{};
        attrs.override_redirect=True;attrs.colormap=colormap_;attrs.border_pixel=0;attrs.background_pixel=0;
        attrs.event_mask=StructureNotifyMask|KeyPressMask|KeyReleaseMask|ButtonPressMask|ButtonReleaseMask|PointerMotionMask|FocusChangeMask|ExposureMask;
        Window replacement=XCreateWindow(display_,DefaultRootWindow(display_),200,100,width_,height_,0,
            old_attributes.depth,InputOutput,old_attributes.visual,
            CWOverrideRedirect|CWColormap|CWBorderPixel|CWBackPixel|CWEventMask,&attrs);
        Window old=window_;window_=replacement;
        glXMakeCurrent(display_,None,nullptr);
        XDestroyWindow(display_,old);
        XStoreName(display_,window_,"traceCSS / overlay");
        XSetWMProtocols(display_,window_,&delete_atom_,1);
        glXMakeCurrent(display_,window_,context_);
    }
    XSizeHints hints{};hints.flags=PMinSize;hints.min_width=64;hints.min_height=64;
    XSetWMNormalHints(display_,window_,&hints);
    XDeleteProperty(display_,window_,XInternAtom(display_,"_NET_WM_WINDOW_TYPE",False));
    XSetWindowAttributes a{};a.override_redirect=enabled;XChangeWindowAttributes(display_,window_,CWOverrideRedirect,&a);
    unsigned long no_bypass=2;
    XChangeProperty(display_,window_,XInternAtom(display_,"_NET_WM_BYPASS_COMPOSITOR",False),XA_CARDINAL,32,PropModeReplace,reinterpret_cast<unsigned char*>(&no_bypass),1);
    XMapRaised(display_,window_);XSync(display_,False);
    glXMakeCurrent(display_,None,nullptr);
    glXMakeCurrent(display_,window_,context_);
}
bool XWindow::follow(pid_t pid,bool interactive) {
    Window game=game_window(pid);if(!game)return false;
    game_=game;
    XWindowAttributes attrs{};if(!XGetWindowAttributes(display_,game,&attrs))return false;
    int x,y;Window child;XTranslateCoordinates(display_,game,DefaultRootWindow(display_),0,0,&x,&y,&child);
    if(x_!=x||y_!=y||width_!=attrs.width||height_!=attrs.height) {
        XMoveResizeWindow(display_,window_,x,y,attrs.width,attrs.height);x_=x;y_=y;width_=attrs.width;height_=attrs.height;XSync(display_,False);
    }
    if(focused()&&input_!=interactive) {
        input_=interactive;
        if(interactive) {
            XShapeCombineMask(display_,window_,ShapeInput,0,0,None,ShapeSet);
            XSetInputFocus(display_,window_,RevertToParent,CurrentTime);
        } else {
            XShapeCombineRectangles(display_,window_,ShapeInput,0,0,nullptr,0,ShapeSet,Unsorted);
            XSetInputFocus(display_,game,RevertToParent,CurrentTime);
        }
    }
    if(focused()) {
        XRaiseWindow(display_,window_);
    }
    return true;
}
bool XWindow::focused() const {
    Window focus;int revert;XGetInputFocus(display_,&focus,&revert);
    if(focus==window_)return true;
     
    Window active=property(display_,DefaultRootWindow(display_),"_NET_ACTIVE_WINDOW",XA_WINDOW);
    return overlay_&&game_&&(focus==game_||active==game_);
}
void XWindow::set_visible(bool visible) {
    if(visible_==visible)return;
    visible_=visible;
    if(visible)XMapWindow(display_,window_);else XUnmapWindow(display_,window_);
}
void XWindow::resize(int width,int height) {
    width_=width;height_=height;XResizeWindow(display_,window_,width,height);XFlush(display_);
}
}
