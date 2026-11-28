// Platform-segédek: UTF-8 útvonalak kezelése Windowson és Linuxon,
// futtatható fájl könyvtára, mentési hely, könyvtár létrehozás.
//
// A program mindenhol UTF-8 std::string útvonalakat használ. Windowson a
// nem-ASCII könyvtárnevek (pl. "C:\Felhasználók\...") miatt a fájlműveletek
// _wfopen/CreateDirectoryW hívásokkal mennek, nem ANSI fopen-nal.
#ifndef VIDEOPOKER_PLATFORM_H
#define VIDEOPOKER_PLATFORM_H

#include <cstdio>
#include <cstring>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace vp {

#ifdef _WIN32

inline std::wstring utf8ToWide(const std::string& s) {
  if (s.empty()) return std::wstring();
  int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                              nullptr, 0);
  if (n <= 0) return std::wstring();
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                      &w[0], n);
  return w;
}

inline std::string wideToUtf8(const std::wstring& w) {
  if (w.empty()) return std::string();
  int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()),
                              nullptr, 0, nullptr, nullptr);
  if (n <= 0) return std::string();
  std::string s(static_cast<size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), &s[0],
                      n, nullptr, nullptr);
  return s;
}

inline FILE* openUtf8(const std::string& path, const char* mode) {
  std::wstring wpath = utf8ToWide(path);
  std::wstring wmode = utf8ToWide(mode);
  return _wfopen(wpath.c_str(), wmode.c_str());
}

inline bool fileExists(const std::string& path) {
  DWORD attr = GetFileAttributesW(utf8ToWide(path).c_str());
  return attr != INVALID_FILE_ATTRIBUTES &&
         (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

inline bool dirExists(const std::string& path) {
  DWORD attr = GetFileAttributesW(utf8ToWide(path).c_str());
  return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

// A fájl utolsó módosításának ideje (0, ha nem létezik). A régi, szöveges
// mentés átvételének korlátozásához kell (lásd game.cpp).
inline long long fileModifiedTime(const std::string& path) {
  WIN32_FILE_ATTRIBUTE_DATA data;
  if (!GetFileAttributesExW(utf8ToWide(path).c_str(), GetFileExInfoStandard,
                            &data))
    return 0;
  if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return 0;
  return (static_cast<long long>(data.ftLastWriteTime.dwHighDateTime) << 32) |
         static_cast<long long>(data.ftLastWriteTime.dwLowDateTime);
}

inline bool makeDirs(const std::string& path) {
  if (path.empty()) return false;
  std::wstring w = utf8ToWide(path);
  // a "C:\" előtagot hagyjuk meg, a többit darabolva hozzuk létre
  for (size_t i = 1; i <= w.size(); ++i) {
    if (i == w.size() || w[i] == L'\\' || w[i] == L'/') {
      std::wstring part = w.substr(0, i);
      if (part.size() >= 2 && part[1] == L':') continue;
      CreateDirectoryW(part.c_str(), nullptr);
    }
  }
  return dirExists(path);
}

inline std::string exePath() {
  wchar_t buf[MAX_PATH * 4];
  DWORD n = GetModuleFileNameW(nullptr, buf,
                               static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
  if (n == 0) return std::string();
  return wideToUtf8(std::wstring(buf, n));
}

inline std::string exeDir() {
  wchar_t buf[MAX_PATH * 4];
  DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
  if (n == 0) return ".";
  std::wstring path(buf, n);
  size_t slash = path.find_last_of(L"\\/");
  if (slash == std::wstring::npos) return ".";
  return wideToUtf8(path.substr(0, slash));
}

inline std::string homeDir() {
  wchar_t buf[MAX_PATH * 4];
  DWORD n = GetEnvironmentVariableW(L"APPDATA", buf,
                                    static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
  if (n > 0 && n < sizeof(buf) / sizeof(buf[0]))
    return wideToUtf8(std::wstring(buf, n));
  n = GetEnvironmentVariableW(L"USERPROFILE", buf,
                              static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
  if (n > 0 && n < sizeof(buf) / sizeof(buf[0]))
    return wideToUtf8(std::wstring(buf, n));
  return ".";
}

#else  // ---------------------------- Linux / X11 ----------------------------

inline FILE* openUtf8(const std::string& path, const char* mode) {
  return std::fopen(path.c_str(), mode);
}

inline bool fileExists(const std::string& path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

inline bool dirExists(const std::string& path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

inline long long fileModifiedTime(const std::string& path) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) return 0;
  if (!S_ISREG(st.st_mode)) return 0;
  return static_cast<long long>(st.st_mtime);
}

inline bool makeDirs(const std::string& path) {
  if (path.empty()) return false;
  std::string p;
  for (size_t i = 0; i < path.size(); ++i) {
    p.push_back(path[i]);
    if (path[i] == '/' && p.size() > 1) mkdir(p.c_str(), 0755);
  }
  mkdir(p.c_str(), 0755);
  return dirExists(path);
}

inline std::string exePath() {
  char buf[4096];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) return std::string();
  buf[n] = '\0';
  return std::string(buf);
}

inline std::string exeDir() {
  char buf[4096];
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) return ".";
  buf[n] = '\0';
  std::string path(buf);
  size_t slash = path.find_last_of('/');
  if (slash == std::string::npos) return ".";
  return path.substr(0, slash);
}

inline std::string homeDir() {
  const char* home = std::getenv("HOME");
  return (home && *home) ? std::string(home) : std::string(".");
}

#endif

// A kártyaképek mappája: munkakönyvtár, az exe mellett, majd az exe
// szülőkönyvtárában (a build/ alól futtatva is megtalálja a repó cards/ mappáját).
inline std::string locateCardsDir() {
  const std::string candidates[3] = {"cards", exeDir() + "/cards",
                                     exeDir() + "/../cards"};
  for (int i = 0; i < 3; ++i) {
    if (fileExists(candidates[i] + "/ace_of_spades.png")) {
      std::string dir = candidates[i];
      // az exe melletti relatív utakból távolítsuk el a felesleges "./"-t
      return dir;
    }
  }
  return std::string();
}

// A játékos-egyenlegek mentési helye:
//   Windows: %APPDATA%\VideoPoker\scores.txt
//   Linux:   ~/.local/share/videopoker/scores.txt
// Ha nem írható, a munkakönyvtárban lévő videopoker_scores.txt a tartalék.
inline std::string defaultSavePath() {
#ifdef _WIN32
  std::string dir = homeDir() + "\\VideoPoker";
#else
  std::string dir = homeDir() + "/.local/share/videopoker";
#endif
  if (makeDirs(dir)) {
    std::string path = dir + "/scores.txt";
    FILE* probe = openUtf8(path, "a");
    if (probe) {
      std::fclose(probe);
      return path;
    }
  }
  return "videopoker_scores.txt";
}

}  // namespace vp

#endif  // VIDEOPOKER_PLATFORM_H
