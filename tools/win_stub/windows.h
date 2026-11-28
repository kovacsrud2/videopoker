// FEJLESZTŐI STUB - nem része a játéknak!
//
// A src/win32_main.cpp és a src/platform.h Windows-ágának szintaktikai
// ellenőrzéséhez a Linuxos fejlesztőgépen (ahol nincs MinGW/Windows SDK).
// A valódi Windowson a MinGW saját windows.h-ja lesz használva, ez a fájl
// ilyenkor nem számít.
//
//   g++ -std=c++17 -fsyntax-only -Itools/win_stub -Isrc -D_WIN32 src/win32_main.cpp
//
// Csak a fordító által igényelt deklarációkat tartalmazza, futásidejű
// viselkedés nélkül (a stubot soha nem linkeljük be).
#ifndef VIDEOPOKER_WIN_STUB_WINDOWS_H
#define VIDEOPOKER_WIN_STUB_WINDOWS_H

#include <cstddef>
#include <cstdint>
#include <cstdio>

// --- alap típusok -----------------------------------------------------------
using BOOL = int;
using BYTE = unsigned char;
using WORD = unsigned short;
using DWORD = unsigned long;
using UINT = unsigned int;
using LONG = long;
using WPARAM = unsigned long long;
using LPARAM = long long;
using LRESULT = long long;
using ATOM = unsigned short;
using HINSTANCE = void*;
using HWND = void*;
using HDC = void*;
using HMENU = void*;
using HICON = void*;
using HCURSOR = void*;
using HBRUSH = void*;
using HGDIOBJ = void*;
using HANDLE = void*;
using HMODULE = void*;
using HRSRC = void*;
using HGLOBAL = void*;
using WCHAR = wchar_t;
using LPWSTR = wchar_t*;
using LPCWSTR = const wchar_t*;
using PVOID = void*;
using LPVOID = void*;
using UINT_PTR = unsigned long long;
using PWSTR = wchar_t*;
using LPSTR = char*;
#define CALLBACK
#define WINAPI
#define LOWORD(l) (static_cast<unsigned short>(static_cast<DWORD>(l) & 0xffff))
#define HIWORD(l) (static_cast<unsigned short>((static_cast<DWORD>(l) >> 16) & 0xffff))

struct RECT {
  LONG left, top, right, bottom;
};
struct PAINTSTRUCT {
  HDC hdc;
  BOOL fErase;
  RECT rcPaint;
  BOOL fRestore;
  BOOL fIncUpdate;
  BYTE rgbReserved[32];
};
struct POINT {
  LONG x, y;
};
struct BITMAPINFOHEADER {
  DWORD biSize;
  LONG biWidth;
  LONG biHeight;
  WORD biPlanes;
  WORD biBitCount;
  DWORD biCompression;
  DWORD biSizeImage;
  LONG biXPelsPerMeter;
  LONG biYPelsPerMeter;
  DWORD biClrUsed;
  DWORD biClrImportant;
};
struct RGBQUAD {
  BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved;
};
struct BITMAPINFO {
  BITMAPINFOHEADER bmiHeader;
  RGBQUAD bmiColors[1];
};
struct WNDCLASSEXW {
  UINT cbSize;
  UINT style;
  LRESULT (*lpfnWndProc)(HWND, UINT, WPARAM, LPARAM);
  int cbClsExtra;
  int cbWndExtra;
  HINSTANCE hInstance;
  HICON hIcon;
  HCURSOR hCursor;
  HBRUSH hbrBackground;
  LPCWSTR lpszMenuName;
  LPCWSTR lpszClassName;
  HICON hIconSm;
};
struct MSG {
  HWND hwnd;
  UINT message;
  WPARAM wParam;
  LPARAM lParam;
  DWORD time;
  POINT pt;
};
using WNDPROC = LRESULT (*)(HWND, UINT, WPARAM, LPARAM);

// --- konstansok -------------------------------------------------------------
#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_SIZE 0x0005
#define WM_PAINT 0x000F
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_ERASEBKGND 0x0014
#define WM_TIMER 0x0113
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_CHAR 0x0102
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSCHAR 0x0106

#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SEPARATOR 0x6C
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_SPACE 0x20
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_RIGHT 0x27
#define VK_DELETE 0x2E
#define VK_ESCAPE 0x1B
#define VK_F4 0x73

#define CS_HREDRAW 0x0002
#define CS_VREDRAW 0x0001
#define CS_OWNDC 0x0020
#define WS_OVERLAPPEDWINDOW 0x00CF0000L
#define BI_RGB 0L
#define DIB_RGB_COLORS 0
#define MB_OK 0
#define MB_ICONERROR 0x10
// Az igazi windows.h-ban ezek MAKEINTRESOURCEA/W: ANSI felépítésben char*,
// UNICODE-dal wchar_t*. Így a stub ugyanazt a típushibát jelzi, mint a MinGW.
// Pontosan úgy, ahogy a valódi winuser.h:
//   #define MAKEINTRESOURCEA(i) ((LPSTR)((ULONG_PTR)((WORD)(i))))
#define MAKEINTRESOURCEA(i) \
  (reinterpret_cast<LPSTR>(static_cast<UINT_PTR>(static_cast<WORD>(i))))
#define MAKEINTRESOURCEW(i) \
  (reinterpret_cast<LPCWSTR>(static_cast<UINT_PTR>(static_cast<WORD>(i))))
#ifdef UNICODE
#define MAKEINTRESOURCE MAKEINTRESOURCEW
#define IDC_ARROW MAKEINTRESOURCEW(32512)
#define IDI_APPLICATION MAKEINTRESOURCEW(32512)
#else
#define MAKEINTRESOURCE MAKEINTRESOURCEA
#define IDC_ARROW MAKEINTRESOURCEA(32512)
#define IDI_APPLICATION MAKEINTRESOURCEA(32512)
#endif
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define MAX_PATH 260
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define CP_UTF8 65001
#define GetFileExInfoStandard 0

// A fájl módosítási idejének lekérdezése (GetFileAttributesExW).
typedef struct _FILETIME_STUB {
  DWORD dwLowDateTime;
  DWORD dwHighDateTime;
} FILETIME;

typedef struct _WIN32_FILE_ATTRIBUTE_DATA {
  DWORD dwFileAttributes;
  FILETIME ftCreationTime;
  FILETIME ftLastAccessTime;
  FILETIME ftLastWriteTime;
  DWORD nFileSizeHigh;
  DWORD nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA;

// --- függvények (stub: csak deklaráció) -------------------------------------
#ifndef _wfopen
FILE* _wfopen(const wchar_t* path, const wchar_t* mode);
#endif
BOOL SetProcessDPIAware();
HDC GetDC(HWND hwnd);
int ReleaseDC(HWND hwnd, HDC dc);
int SetDIBitsToDevice(HDC dc, int x, int y, DWORD w, DWORD h, int sx, int sy,
                      UINT start, UINT lines, const void* bits,
                      const BITMAPINFO* bmi, UINT usage);
int GetKeyState(int vk);
WPARAM GetMessageW(MSG* msg, HWND hwnd, UINT min, UINT max);
BOOL TranslateMessage(const MSG* msg);
LRESULT DispatchMessageW(const MSG* msg);
BOOL PostMessageW(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
BOOL PostQuitMessage(int code);
BOOL DestroyWindow(HWND hwnd);
BOOL ShowWindow(HWND hwnd, int cmd);
BOOL UpdateWindow(HWND hwnd);
BOOL InvalidateRect(HWND hwnd, const RECT* rect, BOOL erase);
UINT_PTR SetTimer(HWND hwnd, UINT_PTR id, UINT elapse, void (*fn)(HWND, UINT, UINT_PTR, DWORD));
BOOL KillTimer(HWND hwnd, UINT_PTR id);
HDC BeginPaint(HWND hwnd, PAINTSTRUCT* ps);
BOOL EndPaint(HWND hwnd, const PAINTSTRUCT* ps);
BOOL GetClientRect(HWND hwnd, RECT* rect);
int GetSystemMetrics(int index);
BOOL AdjustWindowRectEx(RECT* rect, DWORD style, BOOL menu, DWORD exStyle);
HWND CreateWindowExW(DWORD exStyle, LPCWSTR cls, LPCWSTR title, DWORD style,
                     int x, int y, int w, int h, HWND parent, HMENU menu,
                     HINSTANCE inst, void* param);
ATOM RegisterClassExW(const WNDCLASSEXW* wc);
HCURSOR LoadCursorW(HINSTANCE inst, LPCWSTR name);
HICON LoadIconW(HINSTANCE inst, LPCWSTR name);
LRESULT DefWindowProcW(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
int MessageBoxW(HWND hwnd, LPCWSTR text, LPCWSTR caption, UINT type);
BOOL SetWindowTextW(HWND hwnd, LPCWSTR text);
DWORD GetModuleFileNameW(HINSTANCE inst, wchar_t* buf, DWORD size);
DWORD GetFileAttributesW(LPCWSTR path);
BOOL GetFileAttributesExW(LPCWSTR path, int info, WIN32_FILE_ATTRIBUTE_DATA* data);
BOOL CreateDirectoryW(LPCWSTR path, void* security);
DWORD GetEnvironmentVariableW(LPCWSTR name, wchar_t* buf, DWORD size);
int MultiByteToWideChar(UINT cp, DWORD flags, const char* src, int srcLen,
                        wchar_t* dst, int dstLen);
int WideCharToMultiByte(UINT cp, DWORD flags, const wchar_t* src, int srcLen,
                        char* dst, int dstLen, const char* def, BOOL* used);
void ZeroMemory(void* dst, size_t len);

// --- fájl-mappelés (a kártyaképek DLL-je a saját fájlját mappeli) ------------
struct LARGE_INTEGER {
  long long QuadPart;
};
#define INVALID_HANDLE_VALUE ((HANDLE)(long long)-1)
#define GENERIC_READ 0x80000000u
#define FILE_SHARE_READ 0x00000001u
#define FILE_SHARE_WRITE 0x00000002u
#define FILE_SHARE_DELETE 0x00000004u
#define OPEN_EXISTING 3u
#define FILE_ATTRIBUTE_NORMAL 0x00000080u
#define PAGE_READONLY 0x02u
#define FILE_MAP_READ 0x0004u
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 0x00000004u
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 0x00000002u
HANDLE CreateFileW(LPCWSTR path, DWORD access, DWORD share, void* security,
                   DWORD disposition, DWORD flags, HANDLE templateFile);
BOOL GetFileSizeEx(HANDLE file, LARGE_INTEGER* size);
BOOL ReadFile(HANDLE file, void* buffer, DWORD bytes, DWORD* read, void* overlapped);
BOOL WriteFile(HANDLE file, const void* buffer, DWORD bytes, DWORD* written,
               void* overlapped);
HANDLE CreateFileMappingW(HANDLE file, void* attrs, DWORD protect,
                          DWORD maxHigh, DWORD maxLow, LPCWSTR name);
void* MapViewOfFile(HANDLE mapping, DWORD access, DWORD offHigh, DWORD offLow,
                    size_t bytes);
BOOL CloseHandle(HANDLE handle);
BOOL GetModuleHandleExW(DWORD flags, LPCWSTR address, HMODULE* module);
HMODULE LoadLibraryW(LPCWSTR path);
HRSRC FindResourceW(HMODULE module, LPCWSTR name, LPCWSTR type);
DWORD SizeofResource(HMODULE module, HRSRC res);
HGLOBAL LoadResource(HMODULE module, HRSRC res);
void* LockResource(HGLOBAL handle);
// Mint a valódi MinGW-ben: FARPROC, nem void* - így a win-check ugyanazt a
// -Wcast-function-type figyelmeztetést adja, mint a Windows-os build.
typedef long long (*FARPROC)();
FARPROC GetProcAddress(HMODULE module, const char* name);
BOOL FreeLibrary(HMODULE module);

#endif  // VIDEOPOKER_WIN_STUB_WINDOWS_H
