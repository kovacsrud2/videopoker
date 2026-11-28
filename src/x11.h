// Minimál X11 réteg: a szükséges Xlib deklarációk kézzel, hogy a játék
// fejlesztői csomagok (X11 headers) nélkül is forduljon.
// Csak a futásidejű libX11.so.6 szükséges.
#ifndef VIDEOPOKER_X11_H
#define VIDEOPOKER_X11_H

#include <cstdint>
#include <string>

namespace vpx {

using XID = unsigned long;
using Window = XID;
using Drawable = XID;
using VisualID = XID;
using Time = unsigned long;
using Atom = unsigned long;
using KeySym = unsigned long;
using Bool = int;
using Status = int;
using GC = void*;

struct Display;
struct Screen;

// Az XImage addig a tagig, ameddig nekünk kell (a pixelek puffere a `data`).
struct XImage {
  int width;
  int height;
  int xoffset;
  int format;
  char* data;
};
struct Visual;
struct XFontStruct;
struct Colormap;

struct XVisualInfo {
  Visual* visual;
  VisualID visualid;
  int screen;
  int depth;
  int class_;
  unsigned long red_mask, green_mask, blue_mask;
  int colormap_size;
  int bits_per_rgb;
};

struct XColor {
  unsigned long pixel;
  unsigned short red, green, blue;
  char flags;
  char pad;
};

struct XKeyEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window;
  Window root;
  Window subwindow;
  Time time;
  int x, y;
  int x_root, y_root;
  unsigned int state;
  unsigned int keycode;
  Bool same_screen;
};

struct XButtonEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window;
  Window root;
  Window subwindow;
  Time time;
  int x, y;
  int x_root, y_root;
  unsigned int state;
  unsigned int button;
  Bool same_screen;
};

struct XMotionEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window;
  Window root;
  Window subwindow;
  Time time;
  int x, y;
  int x_root, y_root;
  unsigned int state;
  char is_hint;
  Bool same_screen;
};

struct XConfigureEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window event;
  Window window;
  int x, y;
  int width, height;
  int border_width;
  Window above;
  Bool override_redirect;
};

struct XClientMessageEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window;
  Atom message_type;
  int format;
  long data[5];
};

struct XExposeEvent {
  int type;
  unsigned long serial;
  Bool send_event;
  Display* display;
  Window window;
  int x, y;
  int width, height;
  int count;
};

union XEvent {
  int type;
  XKeyEvent xkey;
  XButtonEvent xbutton;
  XMotionEvent xmotion;
  XConfigureEvent xconfigure;
  XClientMessageEvent xclient;
  XExposeEvent xexpose;
  long pad[24];
};

struct XSetWindowAttributes {
  unsigned long background_pixmap;
  unsigned long background_pixel;
  unsigned long border_pixmap;
  unsigned long border_pixel;
  int bit_gravity;
  int win_gravity;
  int backing_store;
  unsigned long backing_planes;
  unsigned long backing_pixel;
  Bool save_under;
  unsigned long event_mask;
  unsigned long do_not_propagate_mask;
  Bool override_redirect;
  void* colormap;
  void* cursor;
};

struct XWindowAttributes {
  int x, y;
  int width, height;
  int border_width;
  int depth;
  void* visual;
  Window root;
  int class_;
  int bit_gravity;
  int win_gravity;
  int backing_store;
  unsigned long backing_planes;
  unsigned long backing_pixel;
  Bool save_under;
  void* colormap;
  Bool map_installed;
  int map_state;
  long all_event_masks;
  long your_event_mask;
  long do_not_propagate_mask;
  Bool override_redirect;
  void* screen;
};

struct XSizeHints {
  long flags;
  int x, y;
  int width, height;
  int min_width, min_height;
  int max_width, max_height;
  int width_inc, height_inc;
  int min_aspect_x, min_aspect_y;
  int max_aspect_x, max_aspect_y;
  int base_width, base_height;
  int win_gravity;
};

// --- konstansok -------------------------------------------------------------
constexpr int KeyPress = 2;
constexpr int KeyRelease = 3;
constexpr int ButtonPress = 4;
constexpr int ButtonRelease = 5;
constexpr int MotionNotify = 6;
constexpr int Expose = 12;
constexpr int ConfigureNotify = 22;
constexpr int ClientMessage = 33;

constexpr long KeyPressMask = 1L << 0;
constexpr long KeyReleaseMask = 1L << 1;
constexpr long ButtonPressMask = 1L << 2;
constexpr long ButtonReleaseMask = 1L << 3;
constexpr long PointerMotionMask = 1L << 6;
constexpr long ExposureMask = 1L << 15;
constexpr long StructureNotifyMask = 1L << 17;

constexpr unsigned long XA_CARDINAL = 6;
constexpr unsigned long XA_STRING = 31;
constexpr unsigned long XA_ATOM = 4;
constexpr unsigned long XA_WM_NAME = 39;
constexpr int ZPixmap = 2;
constexpr int AllocNone = 0;
constexpr int InputOutput = 1;
constexpr int IsViewable = 2;
constexpr int YXBanded = 1;
constexpr int Unsorted = 0;
constexpr long USPosition = 1L << 0;
constexpr long USSize = 1L << 1;
constexpr long PPosition = 1L << 2;
constexpr long PSize = 1L << 3;
constexpr long PMinSize = 1L << 4;
constexpr long PMaxSize = 1L << 5;

constexpr unsigned long ShiftMask = 1L << 0;
constexpr unsigned long ControlMask = 1L << 2;
constexpr unsigned long Mod1Mask = 1L << 3;
constexpr unsigned long Button1Mask = 1L << 8;

constexpr int GrabModeAsync = 1;
constexpr int RevertToParent = 2;

// billentyűkódok (KeySyms)
constexpr KeySym XK_BackSpace = 0xff08;
constexpr KeySym XK_Tab = 0xff09;
constexpr KeySym XK_Return = 0xff0d;
constexpr KeySym XK_Escape = 0xff1b;
constexpr KeySym XK_Delete = 0xffff;
constexpr KeySym XK_Home = 0xff50;
constexpr KeySym XK_End = 0xff57;
constexpr KeySym XK_Left = 0xff51;
constexpr KeySym XK_Right = 0xff53;

// --- függvények -------------------------------------------------------------
extern "C" {
Display* XOpenDisplay(const char* name);
int XCloseDisplay(Display* dpy);
int XDefaultScreen(Display* dpy);
Window XRootWindow(Display* dpy, int screen);
Visual* XDefaultVisual(Display* dpy, int screen);
int XDefaultDepth(Display* dpy, int screen);
GC XDefaultGC(Display* dpy, int screen);
Window XCreateSimpleWindow(Display* dpy, Window parent, int x, int y,
                           unsigned int width, unsigned int height,
                           unsigned int borderWidth, unsigned long border,
                           unsigned long background);
Window XCreateWindow(Display* dpy, Window parent, int x, int y,
                     unsigned int width, unsigned int height,
                     unsigned int borderWidth, int depth, unsigned int class_,
                     Visual* visual, unsigned long valuemask,
                     XSetWindowAttributes* attributes);
int XStoreName(Display* dpy, Window w, const char* name);
int XSelectInput(Display* dpy, Window w, long event_mask);
int XMapWindow(Display* dpy, Window w);
int XUnmapWindow(Display* dpy, Window w);
int XFlush(Display* dpy);
int XSync(Display* dpy, int discard);
int XPending(Display* dpy);
int XNextEvent(Display* dpy, XEvent* ev);
Atom XInternAtom(Display* dpy, const char* name, Bool onlyIfExists);
int XSetWMProtocols(Display* dpy, Window w, Atom* protocols, int count);
int XSetWMNormalHints(Display* dpy, Window w, XSizeHints* hints);
XImage* XCreateImage(Display* dpy, Visual* visual, unsigned int depth, int format,
                     int offset, char* data, unsigned int width,
                     unsigned int height, int bitmap_pad, int bytes_per_line);
int XPutImage(Display* dpy, Drawable d, GC gc, XImage* image, int src_x,
              int src_y, int dest_x, int dest_y, unsigned int width,
              unsigned int height);
int XDestroyImage(XImage* image);
int XSetForeground(Display* dpy, GC gc, unsigned long pixel);
int XFillRectangle(Display* dpy, Drawable d, GC gc, int x, int y,
                   unsigned int width, unsigned int height);
int XSetWindowBackground(Display* dpy, Window w, unsigned long pixel);
int XClearWindow(Display* dpy, Window w);
int XGetWindowAttributes(Display* dpy, Window w, XWindowAttributes* attr);
int XLookupString(void* event, char* buffer, int nbytes, KeySym* keysym,
                  void* compose);
KeySym XLookupKeysym(XKeyEvent* event, int index);
int XQueryPointer(Display* dpy, Window w, Window* root, Window* child,
                  int* root_x, int* root_y, int* win_x, int* win_y,
                  unsigned int* mask);
Status XMatchVisualInfo(Display* dpy, int screen, int depth, int class_,
                        XVisualInfo* info);
void* XOpenIM(Display* dpy, void* rdb, char* res_name, char* res_class);
void* XCreateIC(void* im, ...);
void XDestroyIC(void* ic);
void XSetICFocus(void* ic);
void XCloseIM(void* im);
char* XSetLocaleModifiers(const char* modifier_list);
int Xutf8LookupString(void* ic, XKeyEvent* event, char* buffer, int nbytes,
                      KeySym* keysym, Status* status);
const char* XSetLocale(int category, const char* locale);
int XSupportsLocale();
int XFreeColormap(Display* dpy, Colormap cmap);
}
constexpr int XIMStatusNothing = 0;
constexpr int XBufferOverflow = -1;
constexpr int XLookupChars = 2;
constexpr int XLookupBoth = 4;

using XErrorHandler = int (*)(Display*, void*);
XErrorHandler XSetErrorHandler(XErrorHandler handler);
int XFree(void* data);

}  // namespace vpx

#endif  // VIDEOPOKER_X11_H
