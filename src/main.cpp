// Video Póker (Jacks or Better) - Linux/X11 változat.
//
// A játéklogika és a teljes felület közös (app_host.cpp, ui.cpp, game.cpp,
// canvas.cpp, image.cpp) - ez a fájl csak az ablakot, az eseményhurkot és a
// kirajzolt pixel-puffer megjelenítését adja.
//
// Build:    make
// Futtatás: ./videopoker
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "app_host.h"
#include "canvas.h"
#include "platform.h"
#include "ui.h"
#include "x11.h"

namespace {

using namespace vpx;

Display* gDpy = nullptr;
Window gWin = 0;
GC gGC = nullptr;
Atom gWmDelete = 0;
void* gIM = nullptr;
void* gIC = nullptr;

vp::AppHost gHost;

double nowSec() {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<double>(ts.tv_sec) + ts.tv_nsec / 1e9;
}

// A vászon 0x00RRGGBB pixeleit az XImage által várt B,G,R,0 sorrendbe írjuk.
void present() {
  const vp::Canvas& c = gHost.canvas();
  if (c.width <= 0 || c.height <= 0) return;

  static XImage* img = nullptr;
  static int imgW = 0, imgH = 0;

  if (!img || imgW != c.width || imgH != c.height) {
    if (img) {
      XDestroyImage(img);  // a hozzá tartozó puffert is felszabadítja
      img = nullptr;
    }
    imgW = c.width;
    imgH = c.height;
    // nullptr adat: az Xlib foglalja a pixeleknek megfelelő méretű puffert
    img = XCreateImage(gDpy, XDefaultVisual(gDpy, XDefaultScreen(gDpy)),
                       static_cast<unsigned int>(XDefaultDepth(gDpy, XDefaultScreen(gDpy))),
                       ZPixmap, 0, nullptr, static_cast<unsigned int>(imgW),
                       static_cast<unsigned int>(imgH), 32, imgW * 4);
    if (!img) return;
  }

  unsigned char* dst = reinterpret_cast<unsigned char*>(img->data);
  const uint32_t* src = c.px.data();
  const size_t n = static_cast<size_t>(imgW) * imgH;
  for (size_t i = 0; i < n; ++i) {
    uint32_t p = src[i];
    dst[i * 4 + 0] = static_cast<unsigned char>(p & 0xff);
    dst[i * 4 + 1] = static_cast<unsigned char>((p >> 8) & 0xff);
    dst[i * 4 + 2] = static_cast<unsigned char>((p >> 16) & 0xff);
    dst[i * 4 + 3] = 0;
  }

  XPutImage(gDpy, gWin, gGC, img, 0, 0, 0, 0,
            static_cast<unsigned int>(imgW), static_cast<unsigned int>(imgH));
  XFlush(gDpy);
}

// X billentyű-esemény -> platformfüggetlen KeyEvent
vp::KeyEvent translateKey(XKeyEvent* ev) {
  vp::KeyEvent out;
  out.ctrl = (ev->state & ControlMask) != 0;
  out.shift = (ev->state & ShiftMask) != 0;

  char buf[128];
  KeySym ks = 0;
  int len = 0;
  if (gIC) {
    Status st = 0;
    len = Xutf8LookupString(gIC, ev, buf, sizeof(buf) - 1, &ks, &st);
  } else {
    len = XLookupString(ev, buf, sizeof(buf) - 1, &ks, nullptr);
  }
  std::string text;
  if (len > 0) {
    text.assign(buf, static_cast<size_t>(len));
    // XIM nélkül Latin-1 jöhet: alakítsuk UTF-8-ra
    if (!gIC) {
      bool ascii = true;
      for (unsigned char ch : text)
        if (ch >= 0x80) ascii = false;
      if (!ascii) {
        std::string conv;
        for (unsigned char ch : text) {
          if (ch < 0x80) {
            conv.push_back(static_cast<char>(ch));
          } else {
            conv.push_back(static_cast<char>(0xC0 | (ch >> 6)));
            conv.push_back(static_cast<char>(0x80 | (ch & 0x3F)));
          }
        }
        text.swap(conv);
      }
    }
  }

  switch (ks) {
    case 0xff1b: out.key = vp::Key::Escape; return out;
    case 0xff0d:
    case 0xff8d: out.key = vp::Key::Enter; return out;
    case 0xff08: out.key = vp::Key::Backspace; return out;
    case 0xffff: out.key = vp::Key::Delete; return out;
    case 0xff09: out.key = vp::Key::Tab; return out;
    case 0xff51: out.key = vp::Key::Left; return out;
    case 0xff53: out.key = vp::Key::Right; return out;
    case 0xff50: out.key = vp::Key::Home; return out;
    case 0xff57: out.key = vp::Key::End; return out;
    default: break;
  }
  if (ks == ' ') {
    out.key = vp::Key::Space;
    return out;
  }

  // nyomtatható karakter
  for (unsigned char ch : text)
    if (ch < 0x20 || ch == 0x7f) text.clear();
  if (text.empty()) return out;

  out.key = vp::Key::Char;
  out.text = text;
  // az első UTF-8 kódpont
  unsigned char c0 = static_cast<unsigned char>(text[0]);
  if (c0 < 0x80) {
    out.ch = c0;
  } else if ((c0 >> 5) == 0x6 && text.size() >= 2) {
    out.ch = static_cast<char32_t>(((c0 & 0x1Fu) << 6) |
                                  (static_cast<unsigned char>(text[1]) & 0x3Fu));
  } else if ((c0 >> 4) == 0xE && text.size() >= 3) {
    out.ch = static_cast<char32_t>(
        ((c0 & 0x0Fu) << 12) |
        ((static_cast<unsigned char>(text[1]) & 0x3Fu) << 6) |
        (static_cast<unsigned char>(text[2]) & 0x3Fu));
  } else {
    out.ch = 0;
  }
  return out;
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;

  std::setlocale(LC_ALL, "");
  XSetLocaleModifiers("");

  if (!gHost.init()) {
    std::fprintf(stderr, "Hiba: %s\n", gHost.lastError().c_str());
    return 1;
  }

  gDpy = XOpenDisplay(nullptr);
  if (!gDpy) {
    std::fprintf(stderr,
                 "Hiba: nem sikerült kapcsolódni az X szerverhez (DISPLAY).\n"
                 "Grafikus környezetben futtasd a játékot.\n");
    return 1;
  }

  const int screen = XDefaultScreen(gDpy);
  int targetW = 1280, targetH = 820;
  XWindowAttributes rootAttr;
  if (XGetWindowAttributes(gDpy, XRootWindow(gDpy, screen), &rootAttr)) {
    if (rootAttr.width > 0 && targetW > rootAttr.width - 40)
      targetW = std::max(900, rootAttr.width - 40);
    if (rootAttr.height > 0 && targetH > rootAttr.height - 80)
      targetH = std::max(600, rootAttr.height - 80);
  }

  gWin = XCreateSimpleWindow(gDpy, XRootWindow(gDpy, screen), 0, 0,
                             static_cast<unsigned int>(targetW),
                             static_cast<unsigned int>(targetH), 0, 0, 0);
  XStoreName(gDpy, gWin, "Video Póker - Jacks or Better");
  XSelectInput(gDpy, gWin,
               ExposureMask | KeyPressMask | ButtonPressMask | ButtonReleaseMask |
                   PointerMotionMask | StructureNotifyMask);
  gGC = XDefaultGC(gDpy, screen);

  Atom wmProtocols = XInternAtom(gDpy, "WM_PROTOCOLS", 1);
  gWmDelete = XInternAtom(gDpy, "WM_DELETE_WINDOW", 0);
  XSetWMProtocols(gDpy, gWin, &gWmDelete, 1);
  (void)wmProtocols;

  XSizeHints hints;
  std::memset(&hints, 0, sizeof(hints));
  hints.flags = PMinSize;
  hints.min_width = 900;
  hints.min_height = 600;
  XSetWMNormalHints(gDpy, gWin, &hints);

  // Beviteli mód a magyar ékezetes nevekhez
  gIM = XOpenIM(gDpy, nullptr, nullptr, nullptr);
  if (gIM) {
    gIC = XCreateIC(gIM, "inputStyle", static_cast<long>(1), "clientWindow",
                    gWin, "focusWindow", gWin, nullptr);
    if (gIC) XSetICFocus(gIC);
  }

  XMapWindow(gDpy, gWin);
  if (gHost.resumed())
    XStoreName(gDpy, gWin, "Video Póker - Jacks or Better (folytatás)");
  gHost.setSize(targetW, targetH);
  gHost.renderFrame();
  present();

  bool running = true;
  double last = nowSec();

  while (running) {
    while (XPending(gDpy) > 0) {
      XEvent ev;
      XNextEvent(gDpy, &ev);
      switch (ev.type) {
        case ConfigureNotify: {
          int w = ev.xconfigure.width;
          int h = ev.xconfigure.height;
          if (w != gHost.width() || h != gHost.height()) {
            gHost.setSize(w, h);
            gHost.renderFrame();
            present();
          }
          break;
        }
        case MotionNotify:
          gHost.onMouseMove(ev.xmotion.x, ev.xmotion.y);
          gHost.renderFrame();
          present();
          break;
        case ButtonPress:
          if (ev.xbutton.button == 1) gHost.onMouseDown(ev.xbutton.x, ev.xbutton.y);
          break;
        case ButtonRelease:
          if (ev.xbutton.button == 1) gHost.onMouseUp(ev.xbutton.x, ev.xbutton.y);
          break;
        case KeyPress:
          gHost.onKey(translateKey(&ev.xkey));
          break;
        case ClientMessage:
          if (static_cast<Atom>(ev.xclient.data[0]) == gWmDelete) {
            gHost.saveSession();   // folytatható állapot mentése
            running = false;
          }
          break;
        default:
          break;
      }
    }

    double t = nowSec();
    double dt = t - last;
    last = t;
    if (dt > 0.1) dt = 0.1;
    gHost.tick(dt);
    gHost.renderFrame();
    present();

    if (gHost.quitRequested()) {
      gHost.saveSession();
      running = false;
    }

    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = 16 * 1000 * 1000;  // ~60 FPS
    nanosleep(&ts, nullptr);
  }

  gHost.saveSession();   // biztonsági mentés kilépéskor
  if (gIC) XDestroyIC(gIC);
  if (gIM) XCloseIM(gIM);
  if (gDpy) XCloseDisplay(gDpy);
  return 0;
}
