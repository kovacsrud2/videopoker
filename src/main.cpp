// Video Póker (Jacks or Better) - X11 főprogram és eseményhurok.
//
// Build:    make
// Futtatás: ./videopoker   (a cards/ mappát a futtatás helyén,
//                           a futtatható fájl mellett vagy a szülőkönyvtárban keresi)
#include <cerrno>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#include "canvas.h"
#include "game.h"
#include "ui.h"
#include "x11.h"

namespace {

using namespace vpx;

Display* gDpy = nullptr;
Window gWin = 0;
GC gGC = nullptr;
Atom gWmDelete = 0;
Atom gWmProtocols = 0;
void* gIM = nullptr;
void* gIC = nullptr;

vp::Canvas gCanvas;
vp::App gApp;
vp::Assets gAssets;

double nowSec() {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<double>(ts.tv_sec) + ts.tv_nsec / 1e9;
}

std::string exeDir() {
  char buf[4096];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) return ".";
  buf[n] = '\0';
  std::string path(buf);
  size_t slash = path.find_last_of('/');
  if (slash == std::string::npos) return ".";
  return path.substr(0, slash);
}

bool fileExists(const std::string& p) {
  struct stat st;
  return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

std::string findCardsDir() {
  std::string list[3] = {"cards", exeDir() + "/cards", exeDir() + "/../cards"};
  for (const std::string& dir : list)
    if (fileExists(dir + "/ace_of_spades.png")) return dir;
  return "";
}

std::string findSavePath() {
  const char* home = std::getenv("HOME");
  if (home && *home) {
    std::string dir = std::string(home) + "/.local/share/videopoker";
    std::string mk = "mkdir -p '" + dir + "' 2>/dev/null";
    if (std::system(mk.c_str()) == 0) {
      std::string path = dir + "/scores.txt";
      FILE* probe = std::fopen(path.c_str(), "a");
      if (probe) {
        std::fclose(probe);
        return path;
      }
    }
    // tartalék: a home könyvtárban
    std::string local = std::string(home) + "/videopoker_scores.txt";
    FILE* probe2 = std::fopen(local.c_str(), "a");
    if (probe2) {
      std::fclose(probe2);
      return local;
    }
  }
  return "videopoker_scores.txt";
}

void present() {
  static XImage* img = nullptr;
  static int imgW = 0, imgH = 0;
  static char* data = nullptr;

  if (!img || imgW != gCanvas.width || imgH != gCanvas.height) {
    if (img) {
      XDestroyImage(img);  // a data-t is felszabadítja
      img = nullptr;
      data = nullptr;
    }
    imgW = gCanvas.width;
    imgH = gCanvas.height;
    if (imgW <= 0 || imgH <= 0) return;
    data = static_cast<char*>(std::malloc(static_cast<size_t>(imgW) * imgH * 4));
    if (!data) return;
    img = XCreateImage(gDpy, XDefaultVisual(gDpy, XDefaultScreen(gDpy)),
                       static_cast<unsigned int>(XDefaultDepth(gDpy, XDefaultScreen(gDpy))),
                       ZPixmap, 0, data, static_cast<unsigned int>(imgW),
                       static_cast<unsigned int>(imgH), 32, imgW * 4);
    if (!img) {
      std::free(data);
      data = nullptr;
      return;
    }
  }

  // A vászon 0x00RRGGBB pixelei; XImage 32bpp little-endian memóriája B,G,R,0.
  // A csatornák átrendezése nélkül is helyes képet kapunk, ha a vásznat
  // eleve BGRX sorrendben tároljuk (lásd Canvas::px kommentár).
  std::memcpy(data, gCanvas.px.data(), static_cast<size_t>(imgW) * imgH * 4);
  XPutImage(gDpy, gWin, gGC, img, 0, 0, 0, 0,
            static_cast<unsigned int>(imgW), static_cast<unsigned int>(imgH));
  XFlush(gDpy);
}

// X11 keycode-ok (szabvány, XKB alap): a speciális billentyűk
enum : unsigned int {
  kKeyBackSpace = 22,
  kKeyReturn = 36,
  kKeyKPEnter = 104,
  kKeyEscape = 9,
  kKeyDelete = 119,
};

struct KeyInfo {
  unsigned long keysym = 0;
  std::string text;
};

KeyInfo readKey(XKeyEvent* ev) {
  KeyInfo info;
  char buf[128];
  KeySym ks = 0;
  int len = 0;
  if (gIC) {
    Status st = 0;
    len = Xutf8LookupString(gIC, ev, buf, sizeof(buf) - 1, &ks, &st);
    if (len > 0) info.text.assign(buf, static_cast<size_t>(len));
  } else {
    len = XLookupString(ev, buf, sizeof(buf) - 1, &ks, nullptr);
    if (len > 0) {
      info.text.assign(buf, static_cast<size_t>(len));
      // Latin-1 -> UTF-8, ha kell (XIM nélkül)
      bool ascii = true;
      for (unsigned char c : info.text)
        if (c >= 0x80) ascii = false;
      if (!ascii) {
        std::string conv;
        for (unsigned char c : info.text) {
          if (c < 0x80) {
            conv.push_back(static_cast<char>(c));
          } else {
            conv.push_back(static_cast<char>(0xC0 | (c >> 6)));
            conv.push_back(static_cast<char>(0x80 | (c & 0x3F)));
          }
        }
        info.text.swap(conv);
      }
    }
  }

  unsigned long key = 0;
  switch (ev->keycode) {
    case kKeyReturn: key = 0xff0d; break;
    case kKeyKPEnter: key = 0xff8d; break;
    case kKeyEscape: key = 0xff1b; break;
    case kKeyBackSpace: key = 0xff08; break;
    case kKeyDelete: key = 0xffff; break;
    default: break;
  }
  if (key == 0) {
    if (!info.text.empty() && info.text.size() == 1) {
      unsigned char ch = static_cast<unsigned char>(info.text[0]);
      key = ch < 0x80 ? ch : static_cast<unsigned long>(ks);
    } else if (ks != 0) {
      key = static_cast<unsigned long>(ks);
    }
  }
  info.keysym = key;

  // csak a nyomtatható szöveget adjuk tovább (a magyar ékezetesek UTF-8-ban)
  bool printable = !info.text.empty();
  for (unsigned char c : info.text)
    if (c < 0x20 || c == 0x7f) printable = false;
  if (!printable) info.text.clear();
  return info;
}

}  // namespace

int main(int argc, char** argv) {
  (void)argc;
  (void)argv;

  std::setlocale(LC_ALL, "");
  XSetLocaleModifiers("");

  std::string cardsDir = findCardsDir();
  if (cardsDir.empty()) {
    std::fprintf(stderr,
                 "Hiba: a cards/ mappa nem található.\n"
                 "Futtasd a játékot a repó gyökeréből, vagy másold a cards/ mappát "
                 "a futtatható fájl mellé.\n");
    return 1;
  }
  gAssets.load(cardsDir);
  if (!gAssets.loaded) {
    std::fprintf(stderr, "Hiba: %s\n", gAssets.error.c_str());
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

  gWmProtocols = XInternAtom(gDpy, "WM_PROTOCOLS", 1);
  gWmDelete = XInternAtom(gDpy, "WM_DELETE_WINDOW", 0);
  XSetWMProtocols(gDpy, gWin, &gWmDelete, 1);

  XSizeHints hints;
  std::memset(&hints, 0, sizeof(hints));
  hints.flags = PMinSize;
  hints.min_width = 900;
  hints.min_height = 600;
  XSetWMNormalHints(gDpy, gWin, &hints);

  // beviteli mód a magyar ékezetes nevekhez
  gIM = XOpenIM(gDpy, nullptr, nullptr, nullptr);
  if (gIM) {
    // XCreateIC(gIM, "inputStyle", <long>XIMPreeditNothing|XIMStatusNothing,
    //            "clientWindow", <long>win, "focusWindow", <long>win, NULL)
    gIC = XCreateIC(gIM, "inputStyle", static_cast<long>(1), "clientWindow",
                    gWin, "focusWindow", gWin, nullptr);
    if (gIC) XSetICFocus(gIC);
  }

  XMapWindow(gDpy, gWin);

  const std::string savePath = findSavePath();
  gCanvas.resize(targetW, targetH);
  gApp.init(&gAssets, savePath);
  gApp.resize(targetW, targetH);

  bool running = true;
  double last = nowSec();
  double lastHub = 0.0;

  while (running) {
    while (XPending(gDpy) > 0) {
      XEvent ev;
      XNextEvent(gDpy, &ev);
      switch (ev.type) {
        case Expose:
          break;
        case ConfigureNotify: {
          int w = ev.xconfigure.width;
          int h = ev.xconfigure.height;
          if (w != gCanvas.width || h != gCanvas.height) {
            gCanvas.resize(w, h);
            gApp.resize(w, h);
          }
          break;
        }
        case MotionNotify:
          gApp.onMouseMove(ev.xmotion.x, ev.xmotion.y);
          // egérrel való húzás közben is frissüljön a hover
          gApp.render(gCanvas);
          present();
          break;
        case ButtonPress:
          if (ev.xbutton.button == 1) gApp.onMouseDown(ev.xbutton.x, ev.xbutton.y);
          break;
        case ButtonRelease:
          if (ev.xbutton.button == 1) gApp.onMouseUp(ev.xbutton.x, ev.xbutton.y);
          break;
        case KeyPress: {
          KeyInfo ki = readKey(&ev.xkey);
          bool ctrl = (ev.xkey.state & ControlMask) != 0;
          gApp.onKey(ki.keysym, ki.text, ctrl);
          break;
        }
        case ClientMessage:
          if (static_cast<Atom>(ev.xclient.data[0]) == gWmDelete) running = false;
          break;
        default:
          break;
      }
    }

    double t = nowSec();
    double dt = t - last;
    last = t;
    if (dt > 0.1) dt = 0.1;
    gApp.tick(dt);

    gApp.render(gCanvas);
    present();

    if (gApp.quitRequested()) running = false;

    // kb. 60 FPS: ~16 ms alvás, de az animáció/villogás miatt folyamatos rajzolás
    struct timespec ts;
    ts.tv_sec = 0;
    ts.tv_nsec = 16 * 1000 * 1000;
    nanosleep(&ts, nullptr);
    (void)lastHub;
  }

  if (gIC) XDestroyIC(gIC);
  if (gIM) XCloseIM(gIM);
  if (gDpy) XCloseDisplay(gDpy);
  return 0;
}
