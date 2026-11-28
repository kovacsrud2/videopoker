// Video Póker (Jacks or Better) - natív Windows (Win32/GDI) változat.
//
// A játéklogika és a teljes felület közös (app_host.cpp, ui.cpp, game.cpp,
// canvas.cpp, image.cpp) - ez a fájl csak az ablakot, az eseményhurkot és a
// kirajzolt pixel-puffer megjelenítését adja.
//
// Fordítás: lásd README.md ("Windows") vagy a build_win.bat fájlt.
#include <windows.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app_host.h"
#include "canvas.h"
#include "platform.h"
#include "ui.h"

// GET_X_LPARAM / GET_Y_LPARAM a windowsx.h-ból (kézzel, hogy ne kelljen külön fejléc)
#ifndef GET_X_LPARAM
#define GET_X_LPARAM(lp) (static_cast<int>(static_cast<short>(LOWORD(lp))))
#endif
#ifndef GET_Y_LPARAM
#define GET_Y_LPARAM(lp) (static_cast<int>(static_cast<short>(HIWORD(lp))))
#endif
#ifndef ZeroMemory
#define ZeroMemory(dst, len) std::memset((dst), 0, (len))
#endif

namespace {

vp::AppHost gHost;
BITMAPINFO gBmi;
bool gRunning = true;
int gWinW = 1280;
int gWinH = 820;

// A kirajzolt kép GDI-hez alakítása: a vászon 0x00RRGGBB pixelei, a GDI
// 32bpp BI_RGB DIB-je B,G,R,0 sorrendet vár (little-endian).
void present(HWND hwnd) {
  const vp::Canvas& c = gHost.canvas();
  if (c.width <= 0 || c.height <= 0) return;
  HDC dc = GetDC(hwnd);
  if (!dc) return;

  static std::vector<unsigned char> bits;
  bits.resize(static_cast<size_t>(c.width) * c.height * 4);
  const uint32_t* src = c.px.data();
  const size_t n = static_cast<size_t>(c.width) * c.height;
  for (size_t i = 0; i < n; ++i) {
    uint32_t p = src[i];
    bits[i * 4 + 0] = static_cast<unsigned char>(p & 0xff);
    bits[i * 4 + 1] = static_cast<unsigned char>((p >> 8) & 0xff);
    bits[i * 4 + 2] = static_cast<unsigned char>((p >> 16) & 0xff);
    bits[i * 4 + 3] = 0;
  }
  SetDIBitsToDevice(dc, 0, 0, static_cast<DWORD>(c.width),
                    static_cast<DWORD>(c.height), 0, 0, 0,
                    static_cast<UINT>(c.height), bits.data(), &gBmi,
                    DIB_RGB_COLORS);
  ReleaseDC(hwnd, dc);
}

// A névbekérőnél a magyar ékezetes nevekhez a Windows billentyű-üzenetét
// UTF-16-ból UTF-8-ra alakítjuk.
vp::KeyEvent makeKeyEvent(UINT msg, WPARAM wparam, LPARAM lparam) {
  vp::KeyEvent ev;
  const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  const bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  ev.ctrl = ctrl;
  ev.shift = shift;

  if (msg == WM_CHAR || msg == WM_SYSCHAR) {
    wchar_t wc = static_cast<wchar_t>(wparam);
    if (wc == L'\r' || wc == L'\n') {
      ev.key = vp::Key::Enter;
      return ev;
    }
    if (wc == L'\b') {
      ev.key = vp::Key::Backspace;
      return ev;
    }
    if (wc == 0x1b) {
      ev.key = vp::Key::Escape;
      return ev;
    }
    if (wc == L'\t') {
      ev.key = vp::Key::Tab;
      return ev;
    }
    if (wc < 0x20 || wc == 0x7f) {
      ev.key = vp::Key::Unknown;
      return ev;
    }
    ev.key = vp::Key::Char;
    ev.ch = static_cast<char32_t>(wc);
    // UTF-16 -> UTF-8
    if (wc < 0x80) {
      ev.text.push_back(static_cast<char>(wc));
    } else if (wc < 0x800) {
      ev.text.push_back(static_cast<char>(0xC0 | (wc >> 6)));
      ev.text.push_back(static_cast<char>(0x80 | (wc & 0x3F)));
    } else {
      ev.text.push_back(static_cast<char>(0xE0 | (wc >> 12)));
      ev.text.push_back(static_cast<char>(0x80 | ((wc >> 6) & 0x3F)));
      ev.text.push_back(static_cast<char>(0x80 | (wc & 0x3F)));
    }
    return ev;
  }

  // WM_KEYDOWN: a nem karakteres billentyűk
  if (wparam == VK_ESCAPE) ev.key = vp::Key::Escape;
  else if (wparam == VK_RETURN || wparam == VK_SEPARATOR) ev.key = vp::Key::Enter;
  else if (wparam == VK_BACK) ev.key = vp::Key::Backspace;
  else if (wparam == VK_DELETE) ev.key = vp::Key::Delete;
  else if (wparam == VK_TAB) ev.key = vp::Key::Tab;
  else if (wparam == VK_SPACE) ev.key = vp::Key::Space;
  else if (wparam == VK_LEFT) ev.key = vp::Key::Left;
  else if (wparam == VK_RIGHT) ev.key = vp::Key::Right;
  else if (wparam == VK_HOME) ev.key = vp::Key::Home;
  else if (wparam == VK_END) ev.key = vp::Key::End;
  else ev.key = vp::Key::Unknown;
  (void)lparam;
  return ev;
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
  switch (msg) {
    case WM_CREATE:
      SetTimer(hwnd, 1, 16, nullptr);  // ~60 FPS frissítés
      return 0;

    case WM_SIZE: {
      gWinW = LOWORD(lparam);
      gWinH = HIWORD(lparam);
      if (gWinW > 0 && gWinH > 0) gHost.setSize(gWinW, gWinH);
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }

    case WM_TIMER: {
      static auto last = std::chrono::steady_clock::now();
      auto now = std::chrono::steady_clock::now();
      double dt = std::chrono::duration<double>(now - last).count();
      last = now;
      if (dt > 0.1) dt = 0.1;
      gHost.tick(dt);
      gHost.renderFrame();
      InvalidateRect(hwnd, nullptr, FALSE);
      if (gHost.quitRequested()) {
        gRunning = false;
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
      }
      return 0;
    }

    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC dc = BeginPaint(hwnd, &ps);
      EndPaint(hwnd, &ps);
      (void)dc;
      present(hwnd);
      return 0;
    }

    case WM_ERASEBKGND:
      return 1;  // ne villogjon: mi rajzolunk mindent

    case WM_MOUSEMOVE:
      gHost.onMouseMove(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
      return 0;

    case WM_LBUTTONDOWN:
      gHost.onMouseDown(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
      return 0;

    case WM_LBUTTONUP:
      gHost.onMouseUp(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
      return 0;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
      if (msg == WM_SYSKEYDOWN && wparam != VK_F4) return 0;
      gHost.onKey(makeKeyEvent(msg, wparam, lparam));
      return 0;

    case WM_CHAR:
    case WM_SYSCHAR: {
      vp::KeyEvent ev = makeKeyEvent(msg, wparam, lparam);
      // A WM_KEYDOWN már lekezelte az Entert/Backspace-t/Escape-et; a WM_CHAR
      // csak a nyomtatható karaktereket adja tovább.
      if (ev.key == vp::Key::Char) gHost.onKey(ev);
      return 0;
    }

    case WM_CLOSE:
      // kilépéskor mentsük a félbeszakított játékot, hogy legközelebb
      // ott lehessen folytatni, ahol a játékos abbahagyta
      gHost.saveSession();
      gRunning = false;
      DestroyWindow(hwnd);
      return 0;

    case WM_DESTROY:
      gHost.saveSession();
      KillTimer(hwnd, 1);
      PostQuitMessage(0);
      return 0;

    default:
      return DefWindowProcW(hwnd, msg, wparam, lparam);
  }
}

void showError(const std::string& text) {
  std::wstring w = vp::utf8ToWide(text);
  MessageBoxW(nullptr, w.c_str(), L"Video Póker - hiba", MB_ICONERROR | MB_OK);
}

}  // namespace

// A tényleges indítás. Két belépési pont hívja:
//  * wWinMain  - ha a linkelés -municode-dal történik (build_win.ps1/.bat)
//  * WinMain   - ha a Code::Blocks alapértelmezett MinGW sablonjával linkelünk
// Így a projekt bármelyik beállítással elindul.
static int runApp(HINSTANCE hInstance, int nCmdShow) {
  SetProcessDPIAware();

  if (!gHost.init()) {
    showError(gHost.lastError());
    return 1;
  }

  // képformátum a GDI-hez (32bpp BI_RGB, felülről lefelé)
  std::memset(&gBmi, 0, sizeof(gBmi));
  gBmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  gBmi.bmiHeader.biWidth = gHost.width();
  gBmi.bmiHeader.biHeight = -gHost.height();  // negatív: felülről lefelé
  gBmi.bmiHeader.biPlanes = 1;
  gBmi.bmiHeader.biBitCount = 32;
  gBmi.bmiHeader.biCompression = BI_RGB;

  WNDCLASSEXW wc;
  std::memset(&wc, 0, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
  wc.lpfnWndProc = wndProc;
  wc.hInstance = hInstance;
  // Az IDC_ARROW / IDI_APPLICATION makró felépítésfüggő: ANSI módban char*
  // (MAKEINTRESOURCEA), UNICODE módban wchar_t* (MAKEINTRESOURCEW) - a *W
  // függvények viszont mindig LPCWSTR-t várnak. A numerikus erőforrás-azonosító
  // mindkét esetben ugyanaz, ezért pointerként castoljuk (mindkét módban érvényes).
  wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
  wc.hbrBackground = nullptr;
  wc.lpszClassName = L"VideoPokerWindow";
  wc.hIcon = LoadIconW(nullptr, reinterpret_cast<LPCWSTR>(IDI_APPLICATION));
  if (!RegisterClassExW(&wc)) {
    showError("Nem sikerült regisztrálni az ablakosztályt.");
    return 1;
  }

  // A kliens-terület 1280x820-as referencia; a képernyőhöz igazítva.
  int screenW = GetSystemMetrics(SM_CXSCREEN);
  int screenH = GetSystemMetrics(SM_CYSCREEN);
  RECT desired{0, 0, 1280, 820};
  AdjustWindowRectEx(&desired, WS_OVERLAPPEDWINDOW, FALSE, 0);
  int frameW = desired.right - desired.left;
  int frameH = desired.bottom - desired.top;
  int clientW = 1280, clientH = 820;
  if (frameW > screenW - 40 || frameH > screenH - 80) {
    clientW = (screenW - 40) * 1280 / (frameW > 0 ? frameW : 1);
    clientH = (screenH - 80) * 820 / (frameH > 0 ? frameH : 1);
    if (clientW < 900) clientW = 900;
    if (clientH < 600) clientH = 600;
  }

  RECT rc{0, 0, clientW, clientH};
  AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);
  int winW = rc.right - rc.left;
  int winH = rc.bottom - rc.top;
  int posX = (screenW - winW) / 2;
  int posY = (screenH - winH) / 2;

  HWND hwnd = CreateWindowExW(
      0, wc.lpszClassName, L"Video Póker - Jacks or Better",
      WS_OVERLAPPEDWINDOW, posX, posY, winW, winH, nullptr, nullptr, hInstance,
      nullptr);
  if (!hwnd) {
    showError("Nem sikerült létrehozni az ablakot.");
    return 1;
  }

  if (gHost.resumed()) {
    SetWindowTextW(hwnd, L"Video Póker - Jacks or Better (folytatás)");
  }

  // kliensméret beállítása és a játéktér méretezése
  RECT clientRect;
  GetClientRect(hwnd, &clientRect);
  gWinW = clientRect.right - clientRect.left;
  gWinH = clientRect.bottom - clientRect.top;
  gHost.setSize(gWinW, gWinH);
  gBmi.bmiHeader.biWidth = gHost.width();
  gBmi.bmiHeader.biHeight = -gHost.height();
  gHost.renderFrame();

  ShowWindow(hwnd, nCmdShow);
  UpdateWindow(hwnd);

  MSG msg;
  while (gRunning && GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
  return runApp(hInstance, nCmdShow);
}

// Konzolos alrendszerrel linkelve is legyen belépési pont (Code::Blocks).
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
  return runApp(hInstance, nCmdShow);
}
