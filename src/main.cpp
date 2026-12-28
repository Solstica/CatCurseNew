#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <shellapi.h>
#include <commdlg.h>
#include <psapi.h>

#include "canvas2d.h"
#include "surface.h"
#include "cat_pose.h"
#include "cat_clips.h"
#include "photo_coat.h"
#include "cat_rig.h"
#include "cat_controller.h"
#include "habits.h"
#include "perch.h"
#include "return_follow.h"
#include "ime_candidates_win.h"
#include "frame_pacing.h"
#include "scene_render.h"
#include "window_poses.h"
#include "window_events_win.h"

#include "yarn.h"
#include "laser.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "advapi32.lib")

namespace {

constexpr UINT IDI_APPICON = 101;
constexpr UINT WM_APP_TRAY  = WM_APP + 1;
constexpr UINT WM_APP_MOUSE = WM_APP + 2;
constexpr UINT WM_APP_GUARD_DEAD = WM_APP + 3;

constexpr UINT IDM_COAT_BLACK  = 1001;
constexpr UINT IDM_COAT_ORANGE = 1002;
constexpr UINT IDM_COAT_CALICO = 1003;
constexpr UINT IDM_WORKSHOP = 1004;
constexpr UINT IDM_PHOTO_IMPORT = 1005;
constexpr UINT IDM_PHOTO_RESTORE = 1006;
constexpr UINT IDM_SIZE_SMALL  = 1010;
constexpr UINT IDM_SIZE_MEDIUM = 1011;
constexpr UINT IDM_SIZE_LARGE  = 1012;
constexpr UINT IDM_DEEP=1040;
constexpr UINT IDM_FPS_AUTO    = 1015;
constexpr UINT IDM_FPS_60      = 1016;
constexpr UINT IDM_FPS_30      = 1017;
constexpr UINT IDM_CUR_CATNIP     = 1030;
constexpr UINT IDM_CUR_NATIVE     = 1031;
constexpr UINT IDM_AUTO_FS        = 1035;
constexpr UINT IDM_AUTOSTART      = 1036;
constexpr UINT IDM_TOGGLE         = 1020;
constexpr UINT IDM_EXIT           = 1021;
constexpr UINT IDM_HABIT_BASE=1100, IDM_RIME=1110, IDM_HOLE_PREVIEW=1111, IDM_HOLE_AUTO=1112;

constexpr UINT_PTR IDT_FULLSCREEN_CHECK = 1, IDT_REACTION_CHECK=3, IDT_IME_CHECK=4;
constexpr UINT WM_APP_DESKTOP=WM_APP+9, WM_APP_TAB_GONE=WM_APP+10;
constexpr UINT IDM_REACTIONS=1120, IDM_HISS=1121, IDM_CONFUSED=1122, IDM_CURIOUS=1123;

struct SpriteBox {
    double dipSize;
    double anchorX;
    double anchorY;
    double yarnDip;
};

SpriteBox spriteBoxForSize(int sizeVal) {
    if (sizeVal <= 55) return {200.0, 100.0, 127.0, 180.0};
    if (sizeVal <= 78) return {240.0, 120.0, 152.0, 220.0};
    return {300.0, 150.0, 190.0, 300.0};
}

// High-resolution monotonic clock in milliseconds
double nowMs() {
    static LARGE_INTEGER freq = []() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER cnt;
    QueryPerformanceCounter(&cnt);
    return static_cast<double>(cnt.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart);
}

std::wstring getExePath() {
    wchar_t buf[MAX_PATH * 4]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    return std::wstring(buf, n);
}

std::wstring getExeDir() {
    std::wstring p = getExePath();
    size_t pos = p.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : p.substr(0, pos);
}

// The image workshop exports only an opaque 384x256 RGB texture and two eye
// RGB values. Never run image bytes, follow a reference in them, or load a
// whole source photograph into the desktop process. The active copy is kept
// separate from V10.2 preferences; valid imports are atomically committed.
constexpr size_t kPhotoBytes = 32u + 384u * 256u * 3u;
std::wstring activePhotoPath() { return getExeDir() + L"\\active-photo.cattex"; }

bool readPhoto(const std::wstring& path, std::vector<uint8_t>& bytes) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{}; DWORD got=0, extra=0; uint8_t tail=0;
    bool ok = GetFileType(f)==FILE_TYPE_DISK && GetFileSizeEx(f,&size) &&
              size.QuadPart==static_cast<LONGLONG>(kPhotoBytes);
    if(ok) {
        bytes.resize(kPhotoBytes);
        ok = ReadFile(f,bytes.data(),static_cast<DWORD>(bytes.size()),&got,nullptr) &&
             got==bytes.size() && ReadFile(f,&tail,1,&extra,nullptr) && extra==0;
    }
    CloseHandle(f);
    if(!ok) bytes.clear();
    return ok;
}

bool persistPhoto(const std::vector<uint8_t>& bytes) {
    const auto dest=activePhotoPath();
    const auto temp=dest + L"." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64())+L".tmp";
    HANDLE f=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD wrote=0;
    bool ok=WriteFile(f,bytes.data(),static_cast<DWORD>(bytes.size()),&wrote,nullptr) && wrote==bytes.size() && FlushFileBuffers(f);
    CloseHandle(f);
    if(ok)ok=MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok)DeleteFileW(temp.c_str());
    return ok;
}

bool loadPhotoFrom(const std::wstring& path, bool persist, HWND owner) {
    std::vector<uint8_t> bytes;
    auto candidate=std::make_unique<cat::PhotoCoat>();
    if(!readPhoto(path,bytes)||!candidate->decode(bytes.data(),bytes.size())) {
        if(persist)MessageBoxW(owner,L"无法导入：请选择贴图工坊导出的 .cattex 文件（384×256 的 CATUV101 格式）。原来的皮肤未改变。",L"猫猫贴图",MB_OK|MB_ICONWARNING);
        return false;
    }
    if(persist && !persistPhoto(bytes)) {
        MessageBoxW(owner,L"皮肤已验证，但当前程序目录不可写或文件被占用。请将程序解压到可写目录再试。原来的皮肤未改变。",L"猫猫贴图",MB_OK|MB_ICONWARNING);
        return false;
    }
    cat::photoCoat()=std::move(*candidate);
    return true;
}

bool importPhoto(HWND owner) {
    std::vector<wchar_t> path(32768,L'\0');
    OPENFILENAMEW o{};o.lStructSize=sizeof(o);o.hwndOwner=owner;
    o.lpstrFilter=L"猫猫皮肤 (*.cattex)\0*.cattex\0所有文件 (*.*)\0*.*\0\0";
    o.lpstrFile=path.data();o.nMaxFile=static_cast<DWORD>(path.size());
    o.lpstrTitle=L"导入照片皮肤";o.lpstrDefExt=L"cattex";
    o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER|OFN_DONTADDTORECENT;
    if(!GetOpenFileNameW(&o))return false;
    return loadPhotoFrom(path.data(),true,owner);
}

bool restorePhoto(HWND owner) {
    if(!DeleteFileW(activePhotoPath().c_str()) && GetLastError()!=ERROR_FILE_NOT_FOUND && GetLastError()!=ERROR_PATH_NOT_FOUND) {
        MessageBoxW(owner,L"皮肤文件正被占用或目录不可写，无法永久恢复内置毛色。原来的皮肤未改变。",L"猫猫贴图",MB_OK|MB_ICONWARNING);
        return false;
    }
    cat::photoCoat().clear();
    return true;
}

void openWorkshop(HWND owner) {
    const auto path=getExeDir()+L"\\PhotoCoatStudio.html";
    DWORD attr=GetFileAttributesW(path.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES || (attr&FILE_ATTRIBUTE_DIRECTORY) ||
       reinterpret_cast<INT_PTR>(ShellExecuteW(owner,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32) {
        MessageBoxW(owner,L"打不开贴图工坊。请确认 PhotoCoatStudio.html 与 CatCursor.exe 同目录，或双击 HTML 在浏览器打开。",L"猫猫贴图",MB_OK|MB_ICONWARNING);
    }
}

// ---- Auto-start (per-user HKCU Run key; registry value only, no files written) ----
constexpr wchar_t kRunKey[]   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRunValue[] = L"CatCursor";

std::wstring autoStartCommand() { return L"\"" + getExePath() + L"\""; }

// Enabled only if the Run entry exists AND points at this exe (handles moved folders).
bool isAutoStartEnabled() {
    wchar_t buf[MAX_PATH * 4]{};
    DWORD cb = sizeof(buf) - sizeof(wchar_t);
    DWORD type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kRunValue, RRF_RT_REG_SZ, &type, buf, &cb) != ERROR_SUCCESS)
        return false;
    return _wcsicmp(buf, autoStartCommand().c_str()) == 0;
}

bool setAutoStart(bool enable) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
        return false;
    LSTATUS st;
    if (enable) {
        std::wstring cmd = autoStartCommand();
        st = RegSetValueExW(key, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()),
                            static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        st = RegDeleteValueW(key, kRunValue);
        if (st == ERROR_FILE_NOT_FOUND) st = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return st == ERROR_SUCCESS;
}

std::wstring activeEventName(DWORD pid) {
    return L"Local\\CatCursor.Active." + std::to_wstring(pid);
}

// Dynamic Per-Monitor DPI lookup without linking shcore.lib statically
double getMonitorDpiScale(HMONITOR hmon) {
    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    static GetDpiForMonitorFn fn = []() -> GetDpiForMonitorFn {
        HMODULE h = LoadLibraryW(L"shcore.dll");
        if (!h) return nullptr;
        return reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(h, "GetDpiForMonitor"));
    }();
    if (fn && hmon) {
        UINT dx = 96, dy = 96;
        if (SUCCEEDED(fn(hmon, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy)) && dx > 0) {
            return static_cast<double>(dx) / 96.0;
        }
    }
    HDC hdc = GetDC(nullptr);
    int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);
    return std::max(1.0, static_cast<double>(dpi) / 96.0);
}

int getMonitorRefreshHz(HMONITOR hmon) {
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (hmon && GetMonitorInfoW(hmon, &mi)) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency >= 30) {
            return static_cast<int>(dm.dmDisplayFrequency);
        }
    }
    return 60;
}

// Minimal zero-dependency uncompressed PNG writer (for --render-samples visual verification)
bool savePremulBgraAsPng(const std::wstring& path, const uint32_t* bgra, int w, int h, bool checkerboardBg) {
    auto writeBE32 = [](std::vector<uint8_t>& out, uint32_t v) {
        out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
        out.push_back(static_cast<uint8_t>(v & 0xFF));
    };
    static uint32_t crcTbl[256];
    static bool crcInit = false;
    if (!crcInit) {
        for (uint32_t n = 0; n < 256; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            crcTbl[n] = c;
        }
        crcInit = true;
    }
    auto crc32 = [&](const uint8_t* data, size_t len) {
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) c = crcTbl[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
        return c ^ 0xFFFFFFFFu;
    };
    auto pushChunk = [&](std::vector<uint8_t>& out, const char type[4], const std::vector<uint8_t>& payload) {
        writeBE32(out, static_cast<uint32_t>(payload.size()));
        size_t typePos = out.size();
        out.insert(out.end(), type, type + 4);
        out.insert(out.end(), payload.begin(), payload.end());
        uint32_t c = crc32(out.data() + typePos, 4 + payload.size());
        writeBE32(out, c);
    };

    // Build raw filtered scanlines (filter=0, RGBA)
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(h) * (1 + static_cast<size_t>(w) * 4));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) {
            uint32_t p = bgra[static_cast<size_t>(y) * w + x];
            uint32_t pb = p & 0xFFu;
            uint32_t pg = (p >> 8) & 0xFFu;
            uint32_t pr = (p >> 16) & 0xFFu;
            uint32_t pa = (p >> 24) & 0xFFu;
            if (checkerboardBg) {
                uint32_t bg = (((x >> 4) ^ (y >> 4)) & 1) ? 210u : 235u;
                uint32_t inv = 255u - pa;
                uint32_t r = std::min(255u, pr + (bg * inv + 127u) / 255u);
                uint32_t g = std::min(255u, pg + (bg * inv + 127u) / 255u);
                uint32_t b = std::min(255u, pb + (bg * inv + 127u) / 255u);
                raw.push_back(static_cast<uint8_t>(r));
                raw.push_back(static_cast<uint8_t>(g));
                raw.push_back(static_cast<uint8_t>(b));
                raw.push_back(255);
            } else {
                uint32_t r = (pa > 0) ? std::min(255u, (pr * 255u + pa / 2) / pa) : 0u;
                uint32_t g = (pa > 0) ? std::min(255u, (pg * 255u + pa / 2) / pa) : 0u;
                uint32_t b = (pa > 0) ? std::min(255u, (pb * 255u + pa / 2) / pa) : 0u;
                raw.push_back(static_cast<uint8_t>(r));
                raw.push_back(static_cast<uint8_t>(g));
                raw.push_back(static_cast<uint8_t>(b));
                raw.push_back(static_cast<uint8_t>(pa));
            }
        }
    }

    // Wrap raw in zlib stored blocks (no compression, 100% valid PNG)
    std::vector<uint8_t> zdata;
    zdata.push_back(0x78);
    zdata.push_back(0x01);
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t blk = std::min<size_t>(65535, raw.size() - pos);
        bool finalBlk = (pos + blk == raw.size());
        zdata.push_back(finalBlk ? 0x01 : 0x00);
        uint16_t len = static_cast<uint16_t>(blk);
        uint16_t nlen = static_cast<uint16_t>(~len);
        zdata.push_back(static_cast<uint8_t>(len & 0xFF));
        zdata.push_back(static_cast<uint8_t>((len >> 8) & 0xFF));
        zdata.push_back(static_cast<uint8_t>(nlen & 0xFF));
        zdata.push_back(static_cast<uint8_t>((nlen >> 8) & 0xFF));
        zdata.insert(zdata.end(), raw.begin() + pos, raw.begin() + pos + blk);
        pos += blk;
    }
    // Adler32
    uint32_t s1 = 1, s2 = 0;
    for (uint8_t v : raw) {
        s1 = (s1 + v) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    writeBE32(zdata, (s2 << 16) | s1);

    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<uint8_t> ihdr;
    writeBE32(ihdr, static_cast<uint32_t>(w));
    writeBE32(ihdr, static_cast<uint32_t>(h));
    ihdr.push_back(8); ihdr.push_back(6); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    pushChunk(png, "IHDR", ihdr);
    pushChunk(png, "IDAT", zdata);
    pushChunk(png, "IEND", {});

    FILE* fp = nullptr;
    if (_wfopen_s(&fp, path.c_str(), L"wb") != 0 || !fp) return false;
    bool ok = (std::fwrite(png.data(), 1, png.size(), fp) == png.size());
    std::fclose(fp);
    return ok;
}

// Tiny moving click-through layered sprite window (pure CPU DIB + UpdateLayeredWindow, 0 VRAM).
class LayeredSprite {
public:
    ~LayeredSprite() { destroy(); }

    bool create(HINSTANCE hInst, const wchar_t* className) {
        DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
        hwnd_ = CreateWindowExW(ex, className, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, hInst, nullptr);
        return hwnd_ != nullptr;
    }

    void ensureSize(int w, int h) {
        if (w == w_ && h == h_ && bits_ != nullptr) return;
        releaseSurface();
        w_ = w;
        h_ = h;
        HDC scr = GetDC(nullptr);
        memDC_ = CreateCompatibleDC(scr);
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = w;
        bi.bmiHeader.biHeight = -h; // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void* ptr = nullptr;
        dib_ = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, &ptr, nullptr, 0);
        ReleaseDC(nullptr, scr);
        if (memDC_ && dib_ && ptr) {
            oldBmp_ = SelectObject(memDC_, dib_);
            bits_ = static_cast<uint32_t*>(ptr);
            canvas_.resize(w, h, bits_);
        }
    }

    void releaseSurface() {
        if (memDC_ && oldBmp_) {
            SelectObject(memDC_, oldBmp_);
            oldBmp_ = nullptr;
        }
        if (dib_) { DeleteObject(dib_); dib_ = nullptr; }
        if (memDC_) { DeleteDC(memDC_); memDC_ = nullptr; }
        bits_ = nullptr;
        w_ = h_ = 0;
        canvas_.resize(0, 0, nullptr);
    }

    void destroy() {
        releaseSurface();
        if (hwnd_) { DestroyWindow(hwnd_); hwnd_ = nullptr; }
    }

    void show() {
        if (hwnd_ && !visible_) {
            ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
            visible_ = true;
        }
    }

    void hide(bool freeBuffers = false) {
        if (hwnd_ && visible_) {
            ShowWindow(hwnd_, SW_HIDE);
            visible_ = false;
        }
        if (freeBuffers) releaseSurface();
    }

    void ensureTopmost() {
        if (hwnd_ && visible_) {
            SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        }
    }

    bool present(int screenX,int screenY,uint8_t alpha=255,const RECT* monitorClip=nullptr) {
        if (!hwnd_ || !memDC_ || !bits_) return false;
        POINT ptDst{screenX,screenY},ptSrc{0,0}; SIZE sz{w_,h_};
        if(monitorClip){ // do not expose a falling cat on a neighboring monitor above the top edge
            RECT sprite{screenX,screenY,screenX+w_,screenY+h_},vis{};
            if(!IntersectRect(&vis,&sprite,monitorClip)){hide(false);return true;}
            ptDst={vis.left,vis.top};ptSrc={vis.left-screenX,vis.top-screenY};
            sz={vis.right-vis.left,vis.bottom-vis.top};
        }
        show();
        BLENDFUNCTION bf{};
        bf.BlendOp = AC_SRC_OVER;
        bf.SourceConstantAlpha = alpha;
        bf.AlphaFormat = AC_SRC_ALPHA;
        HDC scr = GetDC(nullptr);
        BOOL ok = UpdateLayeredWindow(hwnd_, scr, &ptDst, &sz, memDC_, &ptSrc, 0, &bf, ULW_ALPHA);
        ReleaseDC(nullptr, scr);
        return ok != FALSE;
    }

    HWND hwnd() const { return hwnd_; }
    int width() const { return w_; }
    int height() const { return h_; }
    uint32_t* bits() const { return bits_; }
    cat::Canvas2D& canvas() { return canvas_; }
    bool visible() const { return visible_; }

private:
    HWND hwnd_ = nullptr;
    HDC memDC_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ oldBmp_ = nullptr;
    uint32_t* bits_ = nullptr;
    int w_ = 0, h_ = 0;
    bool visible_ = false;
    cat::Canvas2D canvas_;
};

// Lock-free SPSC ring for WH_MOUSE_LL events so the mouse hook never allocates or blocks
struct MouseEventItem {
    UINT msg;
    POINT pt;
    int delta;
};

struct MouseRing {
    static constexpr size_t CAP = 64;
    MouseEventItem items[CAP]{};
    std::atomic<size_t> head{0};
    std::atomic<size_t> tail{0};

    bool push(const MouseEventItem& it) {
        size_t h = head.load(std::memory_order_relaxed);
        size_t next = (h + 1) % CAP;
        if (next == tail.load(std::memory_order_acquire)) return false;
        items[h] = it;
        head.store(next, std::memory_order_release);
        return true;
    }

    bool pop(MouseEventItem& out) {
        size_t t = tail.load(std::memory_order_relaxed);
        if (t == head.load(std::memory_order_acquire)) return false;
        out = items[t];
        tail.store((t + 1) % CAP, std::memory_order_release);
        return true;
    }
};

// Detects whether a window is a true fullscreen / borderless-fullscreen app (not desktop/taskbar/normal maximized window).
bool isWindowFullscreen(HWND fg) {
    if (!fg || !IsWindowVisible(fg) || IsIconic(fg)) return false;

    wchar_t cls[128]{};
    int cn = GetClassNameW(fg, cls, static_cast<int>(std::size(cls)));
    if (cn > 0) {
        if (wcscmp(cls, L"Progman") == 0 ||
            wcscmp(cls, L"WorkerW") == 0 ||
            wcscmp(cls, L"Shell_TrayWnd") == 0 ||
            wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
            wcscmp(cls, L"NotifyIconOverflowWindow") == 0 ||
            wcscmp(cls, L"TopLevelWindowForOverflowXamlIsland") == 0 ||
            wcscmp(cls, L"CatCursorMsgWnd") == 0 ||
            wcscmp(cls, L"CatCursorSpriteWnd") == 0) {
            return false;
        }
    }

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!mon || !GetMonitorInfoW(mon, &mi)) return false;

    RECT wr{};
    if (!GetWindowRect(fg, &wr)) return false;

    const RECT& m = mi.rcMonitor;
    const RECT& w = mi.rcWork;
    bool coversMonitor = (wr.left <= m.left + 2 && wr.top <= m.top + 2 &&
                          wr.right >= m.right - 2 && wr.bottom >= m.bottom - 2);
    if (!coversMonitor) return false;

    // If taskbar is auto-hidden (rcWork == rcMonitor), exclude regular captioned maximized windows
    bool workEqualsMon = (w.left == m.left && w.top == m.top && w.right == m.right && w.bottom == m.bottom);
    if (workEqualsMon) {
        LONG style = GetWindowLongW(fg, GWL_STYLE);
        if ((style & WS_CAPTION) == WS_CAPTION) return false;
    }
    return true;
}

bool isFullscreenOrGameActive() {
    QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(SHQueryUserNotificationState(&quns))) {
        if (quns == QUNS_RUNNING_D3D_FULL_SCREEN || quns == QUNS_NOT_PRESENT) {
            return true;
        }
    }
    return isWindowFullscreen(GetForegroundWindow());
}

struct App* g_app = nullptr;

struct App {
    bool deepSleep=true;
    void wake(){
        if(lastTargetHz_<=12 && waitTimer && !suspended && !closing){
            LARGE_INTEGER due{}; due.QuadPart=-1;
            if(SetWaitableTimer(waitTimer,&due,0,nullptr,nullptr,FALSE)){
                if(lastTargetHz_==0){fpsStartMs=0;fpsFrames=0;fpsWorstMs=0;}
                lastTargetHz_=30;
            }
        }
    }
    HINSTANCE hInst = nullptr;
    HWND msgHwnd = nullptr;
    HHOOK mouseHook = nullptr;
    HANDLE activeEvent = nullptr;
    HANDLE guardProc = nullptr;
    HANDLE guardWaitThread = nullptr;
    HANDLE waitTimer = nullptr;
    UINT taskbarCreatedMsg = 0;

    cat::SpriteSurface surface;
    cat::RasterScratch sharedScratch;
    LayeredSprite catWin;
    LayeredSprite yarnWin;
    cat::CatRig rig;
    std::unique_ptr<cat::CatController> ctrl;
    cat::YarnBall yarn;

    MouseRing mouseRing;
    cat::Pounce hunt;
    cat::Habits habits;
    cat::Perch perch;
    cat::HoleTrip hole;
    cat::SceneRenderer scene;
    winreact::DesktopWatch watch;
    cat::WindowReaction reaction;
    cat::ReturnFollow returning;
    std::vector<cat::EdgeBox> monitors;
    UINT queuedPreview=0;
    static BOOL CALLBACK enumMonitor(HMONITOR mon,HDC, LPRECT,LPARAM lp){
        auto* out=reinterpret_cast<std::vector<cat::EdgeBox>*>(lp);
        MONITORINFO mi{sizeof(MONITORINFO)};
        if(GetMonitorInfoW(mon,&mi))out->push_back({double(mi.rcMonitor.left),double(mi.rcMonitor.top),double(mi.rcMonitor.right),double(mi.rcMonitor.bottom)});
        return TRUE;
    }
    void refreshMonitors(){
        monitors.clear();EnumDisplayMonitors(nullptr,nullptr,enumMonitor,reinterpret_cast<LPARAM>(&monitors));
    }
    cat::EdgeBox currentEdgeBox()const{
        return {double(monRect.left),double(monRect.top),double(monRect.right),double(monRect.bottom)};
    }
    cat::EdgeInput outerEdgeInput(const cat::Pounce::Frame& f)const{
        const double x=hasLatestPointer?latestPointer.x:monRect.left+dpiScale*f.hotX;
        const double y=hasLatestPointer?latestPointer.y:monRect.top+dpiScale*f.hotY;
        if(featureTest)return cat::OuterEdges::at(currentEdgeBox(),x,y,dpiScale,{},habits.peek.side);
        return cat::OuterEdges::at(currentEdgeBox(),x,y,dpiScale,monitors,habits.peek.side);
    }
    cat::EdgeSide previewEdgeFor(const cat::Pounce::Frame& f)const{
        const double x=hasLatestPointer?latestPointer.x:monRect.left+dpiScale*f.hotX;
        const double y=hasLatestPointer?latestPointer.y:monRect.top+dpiScale*f.hotY;
        if(featureTest)return cat::OuterEdges::choose(currentEdgeBox(),x,y,1e30,{});
        return cat::OuterEdges::choose(currentEdgeBox(),x,y,1e30,monitors);
    }
    POINT latestPointer{};bool hasLatestPointer=false;
    void currentPointer(double& x,double& y) const{
        if(hasLatestPointer){x=(latestPointer.x-monRect.left)/dpiScale;y=(latestPointer.y-monRect.top)/dpiScale;}
    }
    bool reactToWindows=true, hasNotice=false;
    winreact::Notice queued{}, mostRecent{};
    double latestStart=-10000.;
    void setupWatch() {
        watch.configure(msgHwnd,WM_APP_DESKTOP,WM_APP_TAB_GONE,IDT_REACTION_CHECK);
        if(reactToWindows&&!suspended&&!selfTest&&!closing)watch.start();
        else {watch.stop();hasNotice=false;}
    }
    void cancelReaction(double now,double px,double py,bool walkBack=false){
        if(!reaction.active())return;
        reaction.cancel();
        if(walkBack)beginReturn(hunt.last,px,py,now);else handBack(hunt.last,px,py,now);
        lastMoveMs=now;
    }
    bool launchReaction(cat::ReactionKind kind,double now,double tx,double ty,bool manual){
        if(suspended||closing||!ctrl||!drawn||hunt.busy()||dragging||hasOrigin||yarnActive||habits.edgeActive())return false;
        if(!manual && (inTrayMenu||hole.busy()||perch.active||habits.manual))return false;
        double px=hunt.last.hotX,py=hunt.last.hotY;currentPointer(px,py);
        interruptReturn(now,px,py);
        if(manual)interruptTrip(now,px,py);
        if(perch.active){handBack(hunt.last,px,py,now);perch={};}
        if(habits.holdingAnchor()||habits.current==cat::Habits::Peek)handBack(hunt.last,px,py,now);
        if(reaction.active())cancelReaction(now,px,py);
        habits.interrupt();habits.clicks=0;reaction.start(kind,hunt.last,now,tx,ty,viewW,viewH);
        lastMoveMs=latestStart=now;wake();return true;
    }
    void collectNotices(){
        winreact::Notice n{};
        while(watch.take(n)){
            if(!reactToWindows||suspended||closing||inTrayMenu)continue;
            // Collapse tab+last-window duplicates and bursts without restarting
            // the same animation before the hiss/tilt has actually been shown.
            if(mostRecent.root==n.root&&mostRecent.kind==n.kind&&n.at>=mostRecent.at&&n.at-mostRecent.at<420)continue;
            if(hasNotice && queued.kind==winreact::Event::Close&&n.kind!=queued.kind&&n.at>=queued.at&&n.at-queued.at<220)continue;
            queued=n;hasNotice=true;wake();
        }
    }
    void reactIfReady(double now){
        if(!hasNotice)return;
        // The special edge scene intentionally hides the cat. Let its
        // actual inward return complete before triggering other visual actions.
        if(!reactToWindows||suspended||closing||GetTickCount64()-queued.at>1000){hasNotice=false;return;}
        if(habits.edgeActive())return;
        if(hasOrigin||dragging||yarnActive||hunt.busy()||inTrayMenu)return;
        const auto n=queued;
        auto kind=n.kind==winreact::Event::Close?cat::ReactionKind::Hiss:
                  n.kind==winreact::Event::Minimize?cat::ReactionKind::Confused:cat::ReactionKind::Curious;
        if(reaction.active()){
            if(reaction.kind==kind){hasNotice=false;return;}
            if(now-latestStart<500)return;
        }
        hasNotice=false;
        auto toX=[&](double x){return (x-monRect.left)/dpiScale;};
        auto toY=[&](double y){return (y-monRect.top)/dpiScale;};
        const double tx=toX((double(n.box.l)+n.box.r)*.5);
        const double ty=toY(n.box.t+std::min(double(n.box.b-n.box.t)*.19,110.*dpiScale));
        if(launchReaction(kind,now,tx,ty,false))mostRecent=n;
    }
    bool randomTrips=true, featureTest=false, inTrayMenu=false;
    unsigned presents=0,presentErrors=0; // counting only during scripted offline validation
    // Old followRime preference remains the combined candidate-follow switch.
    bool followRime=true;
    catime::NativeCandidates nativeIme;
    RECT imeRect{};
    bool imeRectValid=false, imeSelecting=false;
    double nextRime=0;
    void syncImeTimer(){
        if(selfTest||!msgHwnd)return;
        KillTimer(msgHwnd, IDT_IME_CHECK);
        nextRime=0;
        if(followRime&&!suspended&&!closing)SetTimer(msgHwnd,IDT_IME_CHECK,160,nullptr);
        else{nativeIme.stop();imeRectValid=imeSelecting=false;}
    }
    bool inputOnCandidate(UINT msg,POINT pt,double now){
        if(msg==WM_LBUTTONUP&&imeSelecting){imeSelecting=false;return true;}
        if(msg==WM_LBUTTONDOWN)imeSelecting=false; // recover from a missed prior up
        if(!perch.active||perch.returning||!imeRectValid||now-perch.seen>600||!PtInRect(&imeRect,pt))return false;
        // Clicking/scrolling the real input list is an input selection, not
        // a play request. Underlying mouse messages are always passed through.
        if(msg==WM_LBUTTONDOWN){imeSelecting=true;return true;}
        return msg==WM_MOUSEWHEEL||msg==WM_MOUSEHWHEEL;
    }
    void checkRime(double now){
        if(habits.edgeActive()||reaction.active()||!followRime||suspended||closing||(selfTest&&!featureTest)||!drawn||!ctrl||
           hole.busy()||hunt.busy()||dragging||hasOrigin||yarnActive||habits.manual||now<nextRime)return;
        nextRime=now+(perch.active?80:160);
        auto visit=[&](const RECT& r,bool native=false){
            MONITORINFO mi{sizeof(MONITORINFO)};
            if(!GetMonitorInfoW(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST),&mi))return false;
            const RECT& m=mi.rcMonitor;
            double px=0,py=0;
            if(!cat::Perch::target(r.left,r.top,r.right,r.bottom,m.left,m.top,m.right,m.bottom,dpiScale*sizeVal/100.,px,py,native?32.:54.))return false;
            if(!perch.active){interruptReturn(now,hunt.last.hotX,hunt.last.hotY);habits.interrupt();habits.done=true;}
            perch.visit(now,hunt.last.x,hunt.last.y,(px-monRect.left)/dpiScale,(py-monRect.top)/dpiScale);
            // The first transition must capture the actual visible pose,
            // not an idle controller that has already advanced off-screen.
            if(perch.capture){perch.launchPose=hunt.last.pose;perch.capture=false;}
            imeRect=r;imeRectValid=true;
            if(lastTargetHz_==0&&!perch.still(now))wake();
            return true;
        };
        HWND panel=nullptr;
        const bool allowRime=perch.active||returning.active||ctrl->recovering()||now-lastMoveMs>=360.;
        for(int i=0;allowRime&&i<8;i++){
            panel=FindWindowExW(nullptr,panel,featureTest?L"CatCursorV8TestPanel":L"WeaselPanel",nullptr);
            if(!panel)break;
            RECT r{};
            if(!IsWindowVisible(panel)||IsIconic(panel)||!(GetWindowLongPtrW(panel,GWL_EXSTYLE)&WS_EX_TOPMOST)||!GetWindowRect(panel,&r))continue;
            if(visit(r))return;
        }
        RECT r{};
        // Non-blocking snapshot of trusted host's standard candidate element;
        // never query its displayed candidates, keyboard events, or text.
        if(!featureTest&&nativeIme.sample(r)&&visit(r,true))return;
        if(perch.active&&!perch.returning&&now-perch.seen>520){
            imeRectValid=false;perch.leave(now);wake();
        }
    }

    // Settings
    cat::CatCoat coat = cat::CatCoat::Calico;
    int sizeVal = 78; // 55, 78, 116
    int fpsCap = 60;   // 0 = auto (up to monitor Hz, adaptive 30Hz calm), 60, 30
    cat::CursorStyle cursorStyle = cat::CursorStyle::CatnipWand;
    bool autoPauseFullscreen = true;
    bool userPaused = false;
    bool autoPaused = false;
    bool suspended = false;
    bool closing = false;
    bool drawn = false;
    bool selfTest = false;

    // Monitor state
    HMONITOR curMon = nullptr;
    RECT monRect{};
    double dpiScale = 1.0;
    double viewW = 1920.0, viewH = 1080.0;
    int monHz = 60;

    // Pointer / drag state
    bool hasOrigin = false;
    POINT dragOrigin{};
    bool hasPrevPt = false;
    POINT prevPt{};
    bool dragging = false;
    bool yarnActive = false;
    bool yarnHeld = false;
    bool yarnGrabbed = false;
    double yarnReleasedMs = 0.0;
    double yarnGripTime = 0.0;

    // 2D elastic wand bend spring state (sways smoothly with cursor movement!)
    bool wandInited = false;
    double wandLastDipX = 0.0, wandLastDipY = 0.0;
    double wandSmVx = 0.0, wandSmVy = 0.0;
    double wandBx = 0.0, wandBy = 0.0;
    double wandBvx = 0.0, wandBvy = 0.0;
    int wandQx = 0, wandQy = 0;
    double wandLastSwapMs = 0.0;

    // Timing & FPS stats
    double lastTickMs = 0.0;
    double lastMoveMs = 0.0;
    double fpsStartMs = 0.0;
    int fpsFrames = 0;
    double fpsWorstMs = 0.0;
    double lastTopmostMs = 0.0;
    int lastTargetHz_ = 60;

    // Tray
    NOTIFYICONDATAW nid{};
    bool trayAdded = false;

    std::wstring prefsPath() const { return getExeDir() + L"\\preferences.txt"; }

    void loadPrefs() {
        std::ifstream f(std::filesystem::path{prefsPath()});
        if (!f) return;
        std::string c;
        int s = 0;
        if (std::getline(f, c) && (f >> s)) {
            if (!c.empty() && c.back() == '\r') c.pop_back();
            if (s == 55 || s == 78 || s == 116) {
                coat = (c == "orange") ? cat::CatCoat::Orange
                     : (c == "black")  ? cat::CatCoat::Black
                                       : cat::CatCoat::Calico;
                sizeVal = s;
            }
            int fc = 0;
            if (f >> fc && (fc == 0 || fc == 30 || fc == 60)) {
                fpsCap = fc;
            }
            int cs = 0;
            if (f >> cs && (cs == 0 || cs == 1)) {
                cursorStyle = static_cast<cat::CursorStyle>(cs);
            }
            int af = 1;
            if (f >> af && (af == 0 || af == 1)) {
                autoPauseFullscreen = (af != 0);
                int ds=1; if(f>>ds)deepSleep=(ds!=0);
                int follow=1;if(f>>follow)followRime=follow!=0;
                int trips=1;if(f>>trips)randomTrips=trips!=0; // V7 has no such line; default on
                int react=1;if(f>>react)reactToWindows=react!=0; // V8 also defaults on
            }
        }
    }

    void savePrefs() const {
        std::ofstream f(std::filesystem::path{prefsPath()}, std::ios::trunc);
        if (!f) return;
        const char* coatStr = (coat == cat::CatCoat::Orange) ? "orange"
                            : (coat == cat::CatCoat::Black)  ? "black"
                                                             : "calico";
        f << coatStr << "\n"
          << sizeVal << "\n" << fpsCap << "\n" << static_cast<int>(cursorStyle) << "\n"
          << (autoPauseFullscreen ? 1 : 0) << "\n" << int(deepSleep) << "\n" << int(followRime) << "\n" << int(randomTrips) << "\n" << int(reactToWindows) << "\n";
    }

    void restoreCursor() {
        if (activeEvent && WaitForSingleObject(activeEvent, 0) == WAIT_OBJECT_0) {
            if (cat::LaserCursor::restore()) {
                ResetEvent(activeEvent);
            }
        }
    }

    bool applyCursor(bool hidden) {
        if (selfTest) return true;
        if (cursorStyle == cat::CursorStyle::SystemNative) {
            restoreCursor();
            return true;
        }
        if (!guardProc || WaitForSingleObject(guardProc, 0) == WAIT_OBJECT_0) return false;
        SetEvent(activeEvent);
        return cat::LaserCursor::apply(hidden, cursorStyle, wandQx, wandQy);
    }

    bool isWandSettling() const {
        return cursorStyle == cat::CursorStyle::CatnipWand && !dragging &&
               (wandQx != 0 || wandQy != 0 ||
                std::fabs(wandBx) > 0.03 || std::fabs(wandBy) > 0.03 ||
                std::fabs(wandBvx) > 0.08 || std::fabs(wandBvy) > 0.08);
    }

    void updateWandBend(double dipX, double dipY, double dt, double now) {
        if (selfTest || suspended || dragging || cursorStyle != cat::CursorStyle::CatnipWand) {
            wandInited = false;
            return;
        }
        if (!wandInited) {
            wandInited = true;
            wandLastDipX = dipX;
            wandLastDipY = dipY;
            wandSmVx = wandSmVy = 0.0;
            return;
        }
        double invDt = 1.0 / std::max(dt, 0.004);
        double rawVx = std::clamp((dipX - wandLastDipX) * invDt, -4000.0, 4000.0);
        double rawVy = std::clamp((dipY - wandLastDipY) * invDt, -4000.0, 4000.0);
        wandLastDipX = dipX;
        wandLastDipY = dipY;

        // Smooth velocity slightly to prevent micro-jitter while preserving snappy response
        double vf = 1.0 - std::exp(-dt / 0.035);
        wandSmVx += (rawVx - wandSmVx) * vf;
        wandSmVy += (rawVy - wandSmVy) * vf;

        double targetBx = std::tanh(wandSmVx / 620.0);
        double targetBy = std::tanh(wandSmVy / 620.0);
        // Tiny deadzone so steady precision clicking stays completely still
        if (std::fabs(wandSmVx) < 30.0) targetBx = 0.0;
        if (std::fabs(wandSmVy) < 30.0) targetBy = 0.0;

        // Underdamped spring-damper for realistic flexible steel-wire sway + gentle elastic rebound
        constexpr double omega = 24.0;
        constexpr double zeta  = 0.46;
        int sub = std::max(1, static_cast<int>(std::ceil(dt / 0.008)));
        double sdt = dt / sub;
        for (int s = 0; s < sub; ++s) {
            double ax = omega * omega * (targetBx - wandBx) - 2.0 * zeta * omega * wandBvx;
            double ay = omega * omega * (targetBy - wandBy) - 2.0 * zeta * omega * wandBvy;
            wandBvx += ax * sdt;
            wandBvy += ay * sdt;
            wandBx = std::clamp(wandBx + wandBvx * sdt, -1.0, 1.0);
            wandBy = std::clamp(wandBy + wandBvy * sdt, -1.0, 1.0);
        }

        // Snap tiny tail oscillation cleanly to rest so idle CPU & cursor swaps drop to 0
        if (targetBx == 0.0 && std::fabs(wandBx) < 0.025 && std::fabs(wandBvx) < 0.08) {
            wandBx = 0.0; wandBvx = 0.0;
        }
        if (targetBy == 0.0 && std::fabs(wandBy) < 0.025 && std::fabs(wandBvy) < 0.08) {
            wandBy = 0.0; wandBvy = 0.0;
        }

        int nqx = std::clamp(static_cast<int>(std::lround(wandBx * cat::LaserCursor::QX_HALF)),
                             -cat::LaserCursor::QX_HALF, cat::LaserCursor::QX_HALF);
        int nqy = std::clamp(static_cast<int>(std::lround(wandBy * cat::LaserCursor::QY_HALF)),
                             -cat::LaserCursor::QY_HALF, cat::LaserCursor::QY_HALF);
        bool returningToRest = (nqx == 0 && nqy == 0 && (wandQx != 0 || wandQy != 0));
        if ((nqx != wandQx || nqy != wandQy) && (returningToRest || (now - wandLastSwapMs >= 24.0))) {
            wandQx = nqx;
            wandQy = nqy;
            wandLastSwapMs = now;
            if (drawn) applyCursor(false);
        }
    }

    void updateTrayTip(const wchar_t* tip) {
        if (!trayAdded) return;
        wcsncpy_s(nid.szTip, tip, _TRUNCATE);
        nid.uFlags = NIF_TIP;
        Shell_NotifyIconW(NIM_MODIFY, &nid);
    }

    void addTrayIcon() {
        nid = {};
        nid.cbSize = sizeof(nid);
        nid.hWnd = msgHwnd;
        nid.uID = 1;
        nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        nid.uCallbackMessage = WM_APP_TRAY;
        nid.hIcon = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
        if (!nid.hIcon) nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wcsncpy_s(nid.szTip, L"猫猫光标", _TRUNCATE);
        trayAdded = (Shell_NotifyIconW(NIM_ADD, &nid) != FALSE);
    }

    void removeTrayIcon() {
        if (trayAdded) {
            Shell_NotifyIconW(NIM_DELETE, &nid);
            trayAdded = false;
        }
        if (nid.hIcon) {
            DestroyIcon(nid.hIcon);
            nid.hIcon = nullptr;
        }
    }

    void showTrayMenu() {
        HMENU menu = CreatePopupMenu();
        if (!menu) return;
        auto addChoice = [&](UINT id, const wchar_t* label, bool checked) {
            AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : MF_UNCHECKED), id, label);
        };
        const bool photo=cat::photoCoat().active();
        addChoice(IDM_COAT_BLACK,  L"黑猫", !photo && coat == cat::CatCoat::Black);
        addChoice(IDM_COAT_ORANGE, L"橘猫", !photo && coat == cat::CatCoat::Orange);
        addChoice(IDM_COAT_CALICO, L"三花猫", !photo && coat == cat::CatCoat::Calico);
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,IDM_WORKSHOP,L"打开照片贴图工坊…");
        AppendMenuW(menu,MF_STRING|(photo?MF_CHECKED:MF_UNCHECKED),IDM_PHOTO_IMPORT,L"导入照片皮肤 (.cattex)…");
        AppendMenuW(menu,MF_STRING|(photo?MF_ENABLED:MF_GRAYED),IDM_PHOTO_RESTORE,L"恢复内置毛色");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        addChoice(IDM_SIZE_SMALL,  L"小", sizeVal == 55);
        addChoice(IDM_SIZE_MEDIUM, L"中", sizeVal == 78);
        addChoice(IDM_SIZE_LARGE,  L"大", sizeVal == 116);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        HMENU curMenu = CreatePopupMenu();
        if (curMenu) {
            AppendMenuW(curMenu, MF_STRING | (cursorStyle == cat::CursorStyle::CatnipWand   ? MF_CHECKED : MF_UNCHECKED), IDM_CUR_CATNIP, L"绿色逗猫棒");
            AppendMenuW(curMenu, MF_STRING | (cursorStyle == cat::CursorStyle::SystemNative ? MF_CHECKED : MF_UNCHECKED), IDM_CUR_NATIVE, L"保留系统指针");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(curMenu), L"指针样式");
        }
        if(HMENU acts=CreatePopupMenu()){
            static constexpr const wchar_t* names[]={L"洗脸",L"舔毛",L"打哈欠",L"从最近的屏幕边缘探头",
                L"踩奶",L"回头看尾巴",L"盯着鼠标歪头",L"香箱坐",L"背对屏幕甩尾"};
            for(unsigned i=0;i<std::size(names);++i)AppendMenuW(acts,MF_STRING,IDM_HABIT_BASE+1+i,names[i]);
            AppendMenuW(acts,MF_SEPARATOR,0,nullptr);
            AppendMenuW(acts,MF_STRING,IDM_HOLE_PREVIEW,L"掉进洞里，再从鼠标上方掉下来");
            AppendMenuW(acts,MF_SEPARATOR,0,nullptr);
            AppendMenuW(acts,MF_STRING,IDM_HISS,L"关闭：弓背炸毛，压耳哈气");
            AppendMenuW(acts,MF_STRING,IDM_CONFUSED,L"最小化：困惑地歪头");
            AppendMenuW(acts,MF_STRING,IDM_CURIOUS,L"打开窗口：走近了嗅一嗅");
            AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(acts),L"动作预览");
        }
        HMENU fpsMenu = CreatePopupMenu();
        if (fpsMenu) {
            AppendMenuW(fpsMenu, MF_STRING | (fpsCap == 0  ? MF_CHECKED : MF_UNCHECKED), IDM_FPS_AUTO, L"自动高刷");
            AppendMenuW(fpsMenu, MF_STRING | (fpsCap == 60 ? MF_CHECKED : MF_UNCHECKED), IDM_FPS_60,   L"60 FPS (推荐)");
            AppendMenuW(fpsMenu, MF_STRING | (fpsCap == 30 ? MF_CHECKED : MF_UNCHECKED), IDM_FPS_30,   L"30 FPS (极省电)");
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(fpsMenu), L"帧率上限");
        }
        AppendMenuW(menu, MF_STRING | (autoPauseFullscreen ? MF_CHECKED : MF_UNCHECKED), IDM_AUTO_FS, L"全屏/游戏自动静默");
        AppendMenuW(menu,MF_STRING | (followRime?MF_CHECKED:MF_UNCHECKED),IDM_RIME,L"跟随输入法候选窗（小狼毫 / 微软拼音）");
        AppendMenuW(menu,MF_STRING|(reactToWindows?MF_CHECKED:MF_UNCHECKED),IDM_REACTIONS,L"对窗口操作做反应");
        AppendMenuW(menu,MF_STRING|(randomTrips?MF_CHECKED:MF_UNCHECKED),IDM_HOLE_AUTO,L"偶尔自己去看洞");
        AppendMenuW(menu,MF_STRING | (deepSleep ? MF_CHECKED : MF_UNCHECKED),IDM_DEEP,L"静置 45 秒后暂停睡眠动画");
        AppendMenuW(menu, MF_STRING | (isAutoStartEnabled() ? MF_CHECKED : MF_UNCHECKED), IDM_AUTOSTART, L"开机自启动");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IDM_TOGGLE, userPaused ? L"恢复猫猫光标" : L"暂停并恢复系统指针");
        AppendMenuW(menu, MF_STRING, IDM_EXIT, L"退出");

        POINT pt{};
        GetCursorPos(&pt);
        SetForegroundWindow(msgHwnd);
        // Shell menu clicks are UI, not a paw/drag request. Avoid races where
        // a delayed button-up cancels, or prevents, the preview just selected.
        inTrayMenu=true;
        if(hunt.held()){hunt.phase=cat::Pounce::Free;hasPrevPt=false;}
        if(!dragging)hasOrigin=false;
        MouseEventItem old;while(mouseRing.pop(old)){}
        const UINT chosen=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_BOTTOMALIGN|TPM_RETURNCMD|TPM_NONOTIFY,
                                         pt.x,pt.y,0,msgHwnd,nullptr);
        inTrayMenu=false;
        DestroyMenu(menu);
        if(chosen)SendMessageW(msgHwnd,WM_COMMAND,MAKEWPARAM(chosen,0),0);
        PostMessageW(msgHwnd,WM_NULL,0,0);
    }

    void updateSpriteSizes() {
        SpriteBox box = spriteBoxForSize(sizeVal);
        int physCat = std::max(64, static_cast<int>(std::lround(box.dipSize * dpiScale)));
        catWin.canvas().setScratch(&sharedScratch);
        yarnWin.canvas().setScratch(&sharedScratch);
        surface.configure(physCat);
        if (yarnWin.visible()) {
            int physYarn = std::max(64, static_cast<int>(std::lround(box.yarnDip * dpiScale)));
            yarnWin.ensureSize(physYarn, physYarn);
        }
        sharedScratch.shrinkTo(physCat, physCat);
    }

    void updateMonitorFor(POINT pt,double tick=0.,bool force=false) {
        HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        if (!force && mon == curMon && curMon != nullptr) return;
        const bool hadMonitor=curMon!=nullptr;
        const RECT oldRect=monRect;const double oldDpi=dpiScale;
        const bool transferTrip=hadMonitor&&hole.busy();
        const bool edgeWasActive=hadMonitor&&habits.edgeActive();
        const bool cancelOverlay=hadMonitor&&!edgeWasActive&&(reaction.active()||habits.holdingAnchor());
        curMon = mon;
        MONITORINFO mi{};mi.cbSize = sizeof(mi);
        if(GetMonitorInfoW(mon,&mi))monRect=mi.rcMonitor;
        else monRect={0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
        dpiScale=getMonitorDpiScale(mon);monHz=getMonitorRefreshHz(mon);
        viewW=double(monRect.right-monRect.left)/dpiScale;
        viewH=double(monRect.bottom-monRect.top)/dpiScale;
        refreshMonitors();
        if(force&&hadMonitor&&EqualRect(&oldRect,&monRect)&&oldDpi==dpiScale)return;
        const double t=tick>0.?tick:nowMs();
        const double x=(pt.x-monRect.left)/dpiScale,y=(pt.y-monRect.top)/dpiScale;
        if(hadMonitor&&oldDpi>0&&dpiScale>0){
            auto rx=[&](double x){return (oldRect.left+oldDpi*x-monRect.left)/dpiScale;};
            auto ry=[&](double y){return (oldRect.top+oldDpi*y-monRect.top)/dpiScale;};
            if(ctrl)ctrl->rebase(oldRect.left,oldRect.top,oldDpi,monRect.left,monRect.top,dpiScale);
            perch.rebase(oldRect.left,oldRect.top,oldDpi,monRect.left,monRect.top,dpiScale);
            returning.rebase(oldRect.left,oldRect.top,oldDpi,monRect.left,monRect.top,dpiScale);
            if(edgeWasActive){
                bool oldExists=std::any_of(monitors.begin(),monitors.end(),[&](const cat::EdgeBox& m){
                    return m.l==oldRect.left&&m.t==oldRect.top&&m.r==oldRect.right&&m.b==oldRect.bottom;});
                habits.peek.rebase(oldRect.left,oldRect.top,oldDpi,monRect.left,monRect.top,dpiScale,viewW,viewH,x,y,t,oldExists);
            }
            if(drawn){
                hunt.last.x=rx(hunt.last.x);hunt.last.y=ry(hunt.last.y);
                hunt.last.hotX=rx(hunt.last.hotX);hunt.last.hotY=ry(hunt.last.hotY);
                if(hunt.last.grip.valid){hunt.last.grip.x=rx(hunt.last.grip.x);hunt.last.grip.y=ry(hunt.last.grip.y);}
            }
            if(yarnActive){
                // Physical ball and trailing string also stay where drawn.
                const double x=rx(yarn.x),z=ry(yarn.z*cat::YarnBall::SE)/cat::YarnBall::SE;
                for(auto& n:yarn.tail){n.x=rx(n.x);n.z=ry(n.z*cat::YarnBall::SE)/cat::YarnBall::SE;}
                yarn.vx*=oldDpi/dpiScale;yarn.vz*=oldDpi/dpiScale;
                yarn.setBounds(0.,viewW,0.,viewH,sizeVal/100.,false);yarn.x=x;yarn.z=z;
            }
        }
        updateSpriteSizes();if(ctrl)ctrl->setBounds(viewW,viewH);
        if(transferTrip){ // existing deliberately discontinuous hole gag cross-screen behavior
            hole.monitorChanged(t);
            if(!hole.busy()&&ctrl){ctrl=std::make_unique<cat::CatController>(x,y,sizeVal/100.,false);
                ctrl->setBounds(viewW,viewH);ctrl->pointerMove(x,y,t);hunt.last=ctrl->update(.001,t);scene.release();}
        }else if(cancelOverlay&&drawn&&ctrl){
            reaction.cancel();hasNotice=false;habits.interrupt();
            beginReturn(hunt.last,x,y,t);
        }
        if(yarnActive&&!hadMonitor)yarn.setBounds(0.,viewW,0.,viewH,sizeVal/100.,false);
    }

    void ensureController(double dipX, double dipY, double now) {
        if (!ctrl) {
            ctrl = std::make_unique<cat::CatController>(dipX, dipY, sizeVal / 100.0, false);
            ctrl->setBounds(viewW, viewH);
            lastTickMs = now - 16.0;
        }
    }

    void handBack(const cat::Pounce::Frame& shown,double x,double y,double now){
        // A new controller starts at the ACTUAL displayed frame, not under
        // the mouse or at the hidden controller's pose.
        x=std::clamp(x,0.,viewW);y=std::clamp(y,0.,viewH);
        ctrl=std::make_unique<cat::CatController>(x,y,sizeVal/100.,false);
        ctrl->setBounds(viewW,viewH);ctrl->adoptDisplayed(shown,now);ctrl->pointerMove(x,y,now);
    }
    void beginReturn(const cat::Pounce::Frame& shown,double x,double y,double now){
        handBack(shown,x,y,now);returning.start(shown,now);lastMoveMs=now;habits.interrupt();wake();
    }
    void interruptReturn(double now,double x,double y){
        if(!returning.active)return;
        returning.cancel();handBack(hunt.last,x,y,now);lastMoveMs=now;
    }
    void interruptTrip(double now,double hx,double hy){
        if(!hole.busy())return;
        auto resume=hunt.last;
        if(!hole.catVisible()||hole.catAlpha()<.08||resume.y<0){resume.x=hx;resume.y=hy;resume.pose=cat::CatPose::rest();}
        resume.scale=sizeVal/100.;resume.hotX=hx;resume.hotY=hy;
        hole.cancel(now);scene.release();handBack(resume,hx,hy,now);hunt.last=resume;lastMoveMs=now;
    }
    bool startPreview(UINT id,double now){
        if(suspended||closing||!ctrl||!drawn||hunt.busy()||dragging||hasOrigin||yarnActive)return false;
        if(habits.edgeActive()){queuedPreview=id;habits.peek.returnSoon=true;wake();return true;}
        if(id>=IDM_HISS&&id<=IDM_CURIOUS){
            auto k=id==IDM_HISS?cat::ReactionKind::Hiss:id==IDM_CONFUSED?cat::ReactionKind::Confused:cat::ReactionKind::Curious;
            double tx=hunt.last.hotX,ty=hunt.last.hotY;
            if(k==cat::ReactionKind::Curious){tx=hunt.last.x+(hunt.last.x<viewW*.55?165:-165);ty=hunt.last.y-60;}
            return launchReaction(k,now,tx,ty,true);
        }
        cancelReaction(now,hunt.last.hotX,hunt.last.hotY);
        if(id!=IDM_HOLE_PREVIEW && (id<=IDM_HABIT_BASE||id>IDM_HABIT_BASE+cat::Habits::BackSit))return false;
        double x=hunt.last.hotX,y=hunt.last.hotY;currentPointer(x,y);
        interruptReturn(now,x,y);
        if(habits.holdingAnchor()||habits.current==cat::Habits::Peek)handBack(hunt.last,x,y,now);
        interruptTrip(now,x,y);
        if(perch.active){handBack(hunt.last,x,y,now);perch={};}
        habits.interrupt();lastMoveMs=now;
        if(id==IDM_HOLE_PREVIEW)return hole.start(hunt.last,now,viewW,viewH);
        habits.start(static_cast<cat::Habits::Action>(id-IDM_HABIT_BASE),now,true);return true;
    }

    void beginYarn(double dipX, double dipY) {
        double scale = sizeVal / 100.0;
        yarn.beginAt(dipX, dipY, viewW, viewH, scale);
        yarnActive = true;
        yarnHeld = true;
        yarnGripTime = 0.0;
        yarnGrabbed = ctrl ? ctrl->grab(yarn.r * 1.45 / scale, yarn.r * cat::YarnBall::CE) : false;
        SpriteBox box = spriteBoxForSize(sizeVal);
        int physYarn = std::max(64, static_cast<int>(std::lround(box.yarnDip * dpiScale)));
        yarnWin.canvas().setScratch(&sharedScratch);
        yarnWin.ensureSize(physYarn, physYarn);
    }

    void releaseYarn(double now) {
        if (!yarnHeld) return;
        if (ctrl) ctrl->drop();
        yarnHeld = false;
        yarnReleasedMs = now;
        yarn.releaseVelocity();
    }

    void releaseBallFromInput(POINT pt, double now) {
        hasOrigin = false;
        if (!dragging) return;
        dragging = false;
        applyCursor(false);
        updateMonitorFor(pt,now);
        double dipX = (pt.x - monRect.left) / dpiScale;
        double dipY = (pt.y - monRect.top) / dpiScale;
        ensureController(dipX, dipY, now);
        ctrl->pointerMove(dipX, dipY, now);
        releaseYarn(now);
    }

    void handleMouseEvents(double now) {
        MouseEventItem ev{};
        bool woke = false;
        while (mouseRing.pop(ev)) {
            if (suspended || closing) continue;
            woke = true;
            // Feed scalar button facts only; all UIA work lives on its own MTA.
            watch.input(ev.msg,ev.pt,dpiScale);
            if(habits.edgeActive())continue; // hidden edge has priority; OS input passes through
            if(inputOnCandidate(ev.msg,ev.pt,now))continue;
            // Discard competing animation requests, never the underlying OS input.
            if(hunt.ignoreMouseAnimation(ev.msg==WM_RBUTTONUP)) continue;
            if(!hunt.busy())updateMonitorFor(ev.pt,now);
            double dipX = (ev.pt.x - monRect.left) / dpiScale;
            double dipY = (ev.pt.y - monRect.top) / dpiScale;
            ensureController(dipX, dipY, now);
            lastMoveMs = now;
            interruptReturn(now,dipX,dipY);
            if(habits.holdingAnchor()||habits.current==cat::Habits::Peek)handBack(hunt.last,dipX,dipY,now);
            if(reaction.active()&&(ev.msg==WM_LBUTTONDOWN||ev.msg==WM_RBUTTONDOWN||ev.msg==WM_MBUTTONDOWN||ev.msg==WM_MOUSEWHEEL||ev.msg==WM_MOUSEHWHEEL))
                cancelReaction(now,dipX,dipY);
            interruptTrip(now,dipX,dipY); // buttons take priority; unclicked motion never cancels the falling cat
            if(perch.active){
                hunt.last.x=perch.x;hunt.last.y=perch.y;
                handBack(hunt.last,dipX,dipY,now);perch.active=false;
            }
            habits.interrupt();
            if(ev.msg!=WM_LBUTTONDOWN && ev.msg!=WM_LBUTTONUP)habits.clicks=0;
            switch (ev.msg) {
                case WM_LBUTTONDOWN:
                    hasOrigin = true;
                    dragOrigin = ev.pt;
                    ctrl->press(cat::PawSide::Left, dipX, dipY, now);
                    break;
                case WM_LBUTTONUP:
                    if(hasOrigin && !dragging && !yarnActive && drawn && habits.click(now,dipX,dipY)){
                        hunt.down(dipX,dipY,now);
                        hunt.phase=cat::Pounce::Charge;
                        hunt.up(dipX,dipY,now);
                        hunt.flight=245.;hunt.power=.34;hunt.chargedTiming=false;
                    }
                    releaseBallFromInput(ev.pt, now);
                    break;
                case WM_RBUTTONDOWN:
                    if(!dragging && !hasOrigin && !yarnActive && drawn)
                        hunt.down(dipX,dipY,now);
                    else ctrl->press(cat::PawSide::Right,dipX,dipY,now);
                    break;
                case WM_RBUTTONUP:
                    if(hunt.up(dipX,dipY,now)){
                        handBack(hunt.last,dipX,dipY,now);
                        ctrl->press(cat::PawSide::Right,dipX,dipY,now);
                        hasPrevPt=false;
                    }
                    break;
                case WM_MBUTTONDOWN:
                    ctrl->press(cat::PawSide::Both, dipX, dipY, now);
                    break;
                case WM_MOUSEWHEEL:
                    ctrl->scroll(0.0, static_cast<double>(-ev.delta), now);
                    break;
                case WM_MOUSEHWHEEL:
                    ctrl->scroll(static_cast<double>(ev.delta), 0.0, now);
                    break;
            }
        }
        if (woke && lastTargetHz_ < std::clamp(monHz, 60, 165)) {
            armNextTimer(now);
        }
    }

    void pollPointer(POINT pt, double now) {
        latestPointer=pt;hasLatestPointer=true;
        if(hunt.busy()){
            double x=(pt.x-monRect.left)/dpiScale,y=(pt.y-monRect.top)/dpiScale;
            hunt.move(x,y,now);
            if(hunt.held() && GetAsyncKeyState(VK_RBUTTON)>=0 && now-hunt.start>60){
                if(hunt.up(x,y,now)){handBack(hunt.last,x,y,now);ctrl->press(cat::PawSide::Right,x,y,now);}
            }
            hasPrevPt=false;lastMoveMs=now;
            return;
        }
        if (hasOrigin) {
            if (GetAsyncKeyState(VK_LBUTTON) >= 0) {
                releaseBallFromInput(pt, now);
            } else if (!dragging) {
                long long dx = pt.x - dragOrigin.x;
                long long dy = pt.y - dragOrigin.y;
                if (dx * dx + dy * dy >= 9) {
                    habits.clicks=0;
                    dragging = true;
                    if (drawn) applyCursor(true);
                    updateMonitorFor(pt,now);
                    double dipX = (pt.x - monRect.left) / dpiScale;
                    double dipY = (pt.y - monRect.top) / dpiScale;
                    ensureController(dipX, dipY, now);
                    ctrl->pointerMove(dipX, dipY, now);
                    beginYarn(dipX, dipY);
                }
            }
        }
        if (!hasPrevPt || prevPt.x != pt.x || prevPt.y != pt.y) {
            hasPrevPt = true;
            prevPt = pt;
            // Unclicked pointer motion does not end composition/perching.
            // On a real exit it continuously redirects the ground walk.
            lastMoveMs = now;
            updateMonitorFor(pt,now);
            double dipX = (pt.x - monRect.left) / dpiScale;
            double dipY = (pt.y - monRect.top) / dpiScale;
            ensureController(dipX, dipY, now);
            if(!hole.busy() && !dragging && !hasOrigin && !yarnActive)habits.motion(now);
            ctrl->setScale(sizeVal / 100.0);
            ctrl->pointerMove(dipX, dipY, now);
        }
    }

    void renderFrame(double now) {
        if (suspended || closing || !ctrl) return;
        if (fpsStartMs == 0.0) fpsStartMs = now;
        if (now > fpsStartMs + 500.0) {
            fpsFrames++;
            fpsWorstMs = std::max(fpsWorstMs, now - lastTickMs);
            if (now > fpsStartMs + 3500.0) {
                double fps = 1000.0 * fpsFrames / (now - fpsStartMs - 500.0);
                wchar_t tip[128];
                swprintf_s(tip, L"猫猫光标 · fps %.1f worstMs %.1f", fps, fpsWorstMs);
                updateTrayTip(tip);
                fpsStartMs = now;
                fpsFrames = 0;
                fpsWorstMs = 0.0;
            }
        }

        // Keep the original 50 ms controller limit even at 12 Hz.
        if (now-lastTickMs>50 && ctrl->sleeping() && now-lastTickMs<130 && now-lastMoveMs>350){
            double half=(now-lastTickMs)*0.5;
            lastTickMs+=half;
            ctrl->update(half/1000.,lastTickMs);
        }
        double dt = std::clamp((now - lastTickMs) / 1000.0, 0.001, 0.05);
        lastTickMs = now;

        ctrl->setScale(sizeVal / 100.0);
        const bool hunting=hunt.busy();
        auto p=hunting ? hunt.frame(now,dt) : ctrl->update(dt,now);
        reactIfReady(now);
        checkRime(now);
        if(reaction.active()){
            if(!reaction.animate(p,now)){currentPointer(p.hotX,p.hotY);beginReturn(p,p.hotX,p.hotY,now);}
        }else if(perch.active){
            perch.animate(p,now,dt,viewW,viewH);
            if(!perch.active){
                // Transfer the actual standing pose/ground location, never the
                // sleeping controller that may have idled behind the overlay.
                handBack(p,p.hotX,p.hotY,now);lastMoveMs=now;habits.interrupt();
            }
        }else if(returning.active&&!hunting){
            currentPointer(p.hotX,p.hotY);
            returning.animate(p,now,dt,viewW,viewH);lastMoveMs=now;
            if(!returning.active)handBack(p,p.hotX,p.hotY,now);
        }
        else if(!hunting&&!hasOrigin&&!yarnActive&&!dragging&&(!selfTest||featureTest)){
            // A stationary mouse does not equal a stationary cat. Do not start
            // an idle action or new random hole while it is still running.
            const double gap=std::hypot((p.hotX-p.x)/p.scale,(p.hotY-p.y)/(p.scale*cat::CatRig::SE));
            if(gap>cat::ReturnFollow::reach+12.&&habits.current==cat::Habits::None&&!hole.busy())lastMoveMs=now;
            double idle=now-lastMoveMs;
            if(randomTrips&&!hole.busy()&&habits.current==cat::Habits::None&&cat::Habits::edgeDistance(p,viewW,viewH)>12.)
                hole.maybeStart(p,now,idle,viewW,viewH);
            if(hole.busy()){
                hole.animate(p,now,dt,viewW,viewH);
                if(!hole.busy()){handBack(p,p.hotX,p.hotY,now);lastMoveMs=now;habits.interrupt();scene.release();}
            }else {
                bool held=habits.holdingAnchor(), peeking=habits.current==cat::Habits::Peek;
                habits.animate(p,now,idle,viewW,viewH,outerEdgeInput(p),&hunt.last,previewEdgeFor(p));
                if((held||peeking)&&habits.current==cat::Habits::None){
                    // Both dedicated edge and anchored habit states supply their
                    // own actual final standing frame. Never use the hidden base.
                    currentPointer(p.hotX,p.hotY);beginReturn(p,p.hotX,p.hotY,now);
                }
            }
        }
        hunt.last=p;
        if(hunting && !hunt.busy()){
            // Landing target remains the release point. Pursuit uses LIVE
            // mouse coordinates, even if the pointer moved in the air.
            currentPointer(p.hotX,p.hotY);hunt.last=p;
            beginReturn(p,p.hotX,p.hotY,now);hasPrevPt=false;
        }
        updateWandBend(p.hotX, p.hotY, dt, now);
        if(queuedPreview&&!habits.edgeActive()){
            const UINT id=queuedPreview;queuedPreview=0;startPreview(id,now);
        }
        if(habits.edgeActive()&&habits.peek.hidden()){
            catWin.hide(false); // genuinely offscreen, no rendered/hidden third-party overlay
            return;
        }

        // Compute subpixel-exact physical top-left of the size-adaptive DIP cat window
        SpriteBox box = spriteBoxForSize(sizeVal);
        const bool edgeMode=habits.edgeActive();
        if(edgeMode){
            // Rotation may extend toward any side; a centered square avoids
            // the normal standing sprite's asymmetric top/bottom padding.
            const double ratio=std::max(1.,p.scale/(sizeVal/100.));
            box.dipSize*=ratio*1.08;box.anchorX=box.anchorY=box.dipSize*.5;
        }
        const int logical=std::max(64,static_cast<int>(std::lround(box.dipSize*dpiScale)));
        if(surface.logical!=logical)surface.configure(logical);
        double idealX = std::round(p.x) - box.anchorX;
        double idealY = std::round(p.y) - box.anchorY;
        int physX = monRect.left + static_cast<int>(std::lround(idealX * dpiScale));
        int physY = monRect.top + static_cast<int>(std::lround(idealY * dpiScale));
        double winDipX = (physX - monRect.left) / dpiScale;
        double winDipY = (physY - monRect.top) / dpiScale;

        if(!surface.render(catWin,now,[&](cat::Canvas2D& ctx){
            ctx.save();
            ctx.scale(dpiScale, dpiScale);
            ctx.translate(-winDipX, -winDipY);
            cat::CatRig::DrawOpts opts;
            opts.x = p.x;
            opts.y = p.y;
            opts.scale = p.scale;
            opts.coat = coat;
            opts.eyeAlpha=habits.eyeAlpha(now);
            opts.hideFangs=habits.current==cat::Habits::Yawn||
                (edgeMode&&habits.peek.hideFangs());
            opts.hasView = true;
            opts.view[0] = 0.0; opts.view[1] = 0.0; opts.view[2] = viewW; opts.view[3] = viewH;
            reaction.style(opts,now);
            hunt.wind(ctx,p,now);
            if(edgeMode&&habits.peek.peeking()){
                opts.fx=false;opts.shadow=false;
                ctx.translate(p.x,p.y);ctx.rotate(habits.peek.rotation());ctx.translate(-p.x,-p.y);
            }
            scene.draw(ctx,rig,p,opts,hole,now);
            ctx.restore();
    
        })){
            restoreCursor();
            return;
        }
        RECT edgeClip{};const RECT* clip=hole.busy()?&monRect:nullptr;
        if(edgeMode){
            const auto& b=habits.peek.clip;
            edgeClip={LONG(std::lround(monRect.left+b.l*dpiScale)),LONG(std::lround(monRect.top+b.t*dpiScale)),
                      LONG(std::lround(monRect.left+b.r*dpiScale)),LONG(std::lround(monRect.top+b.b*dpiScale))};
            clip=&edgeClip; // Never expose an off-edge body on a second display.
        }
        const bool shown=catWin.present(physX+surface.offset,physY+surface.offset,255,clip);
        if(featureTest){if(shown)++presents;else ++presentErrors;}

        // Yarn ball window (only allocated & shown while dragging or fading out)
        if (yarnActive) {
            if (yarnHeld) {
                if (!yarnGrabbed) yarnGrabbed = ctrl->grab(yarn.r * 1.45 / p.scale, yarn.r * cat::YarnBall::CE);
                yarnGripTime += dt;
                double g = p.grip.valid ? p.grip.g : 0.0;
                double angle = p.pose.root.yaw;
                double hx = p.hotX, hy = p.hotY + yarn.r * cat::YarnBall::CE;
                double gx = p.grip.valid ? p.grip.x : 0.0;
                double gy = p.grip.valid ? p.grip.y : 0.0;
                double tx = hx + g * (gx + std::sin(angle) * yarn.r * 0.85 - hx);
                double ty = hy + g * (gy + std::cos(angle) * yarn.r * 0.85 * cat::YarnBall::SE - hy);
                double blend = std::max(1.0 - std::exp(-dt / 0.035), std::min(1.0, yarnGripTime / 0.3));
                yarn.carry(yarn.x + (tx - yarn.x) * blend,
                           yarn.z + (ty / cat::YarnBall::SE - yarn.z) * blend, dt);
            } else if (now - yarnReleasedMs >= 900.0) {
                yarnActive = false;
                yarnWin.hide(true); // free DIB & scratch buffers to save RAM when not dragging!
            }
            if (yarnActive) {
                yarn.step(dt, yarnHeld);
                double halfY = box.yarnDip * 0.5;
                double yIdealX = std::round(yarn.x) - halfY;
                double yIdealY = std::round(yarn.z * cat::YarnBall::SE) - halfY;
                int yPhysX = monRect.left + static_cast<int>(std::lround(yIdealX * dpiScale));
                int yPhysY = monRect.top + static_cast<int>(std::lround(yIdealY * dpiScale));
                double yDipX = (yPhysX - monRect.left) / dpiScale;
                double yDipY = (yPhysY - monRect.top) / dpiScale;

                auto& yctx = yarnWin.canvas();
                yctx.resetState();
                yctx.clear();
                yctx.save();
                yctx.scale(dpiScale, dpiScale);
                yctx.translate(-yDipX, -yDipY);
                yarn.draw(yctx);
                yctx.restore();

                double op = yarnHeld ? 1.0 : std::clamp((900.0 - (now - yarnReleasedMs)) / 500.0, 0.0, 1.0);
                yarnWin.present(yPhysX, yPhysY, static_cast<uint8_t>(std::lround(op * 255.0)));
            }
        }

        // Periodically reaffirm topmost Z-order (lightweight, every 1.5s)
        if (now - lastTopmostMs > 1500.0) {
            lastTopmostMs = now;
            catWin.ensureTopmost();
            if (yarnActive) yarnWin.ensureTopmost();
        }

        if (!drawn) {
            drawn = true;
            if (!selfTest && !suspended && activeEvent && WaitForSingleObject(activeEvent, 0) != WAIT_OBJECT_0) {
                applyCursor(false);
            }
        }
    }

    bool installMouseHook();
    void uninstallMouseHook();

    void syncActiveState() {
        if (selfTest || closing) return;
        bool wantSuspend = userPaused || (autoPauseFullscreen && autoPaused);
        if (wantSuspend == suspended) {
            if (suspended) {
                updateTrayTip(userPaused ? L"猫猫光标 · 已暂停" : L"猫猫光标 · 全屏自动静默中");
            }
            return;
        }
        perch={};
        {int next=habits.next;habits={};habits.next=next;}
        hole.cancel(nowMs());scene.release();
        suspended = wantSuspend;
        reaction.cancel();returning.cancel();queuedPreview=0;hasNotice=false;hasLatestPointer=false;setupWatch();syncImeTimer();
        hunt.phase=cat::Pounce::Free;
        dragging = false;
        hasOrigin = hasPrevPt = false;
        yarnHeld = false;
        yarnActive = false;
        yarnWin.hide(true);
        wandBx = wandBy = wandBvx = wandBvy = wandSmVx = wandSmVy = 0.0;
        wandQx = wandQy = 0;
        wandInited = false;
        if (suspended) {
            if (waitTimer) CancelWaitableTimer(waitTimer);
            uninstallMouseHook();
            restoreCursor();
            ctrl.reset();
            sharedScratch=cat::RasterScratch{};
            rig.releaseGrid();
            catWin.hide(false);
            updateTrayTip(userPaused ? L"猫猫光标 · 已暂停" : L"猫猫光标 · 全屏自动静默中");
        } else {
            installMouseHook();
            POINT pt{};
            GetCursorPos(&pt);
            double now = nowMs();
            pollPointer(pt, now);
            renderFrame(now);
            if (drawn && (!activeEvent || WaitForSingleObject(activeEvent, 0) != WAIT_OBJECT_0)) {
                applyCursor(false);
            }
            updateTrayTip(L"猫猫光标");
            armNextTimer(now);
        }
    }

    void togglePause() {
        if (selfTest) return;
        userPaused = !userPaused;
        syncActiveState();
    }

    void checkFullscreen() {
        if (selfTest || closing) return;
        bool fs = autoPauseFullscreen ? isFullscreenOrGameActive() : false;
        if (fs != autoPaused) {
            autoPaused = fs;
            syncActiveState();
        }
    }

    void armNextTimer(double now) {
        if (!waitTimer || suspended || closing) return;
        int tier = (habits.current!=cat::Habits::None) ? 2 : (ctrl && !yarnActive && !isWandSettling() && (now - lastMoveMs > 350.0)) ? ctrl->motionTier() : 0;
        int activeHz = (fpsCap > 0) ? fpsCap : std::clamp(monHz, 60, 165);
        int targetHz=(tier==2&&ctrl&&ctrl->sleeping()&&mouseHook)?12:(tier==2)?std::min(30,activeHz):(tier==1)?std::min(60,activeHz):activeHz;
        if(hunt.busy()||hole.busy()||habits.current!=cat::Habits::None)
            targetHz=(!hole.busy()&&!hunt.busy()&&habits.settledPeek(now)&&now-lastMoveMs>350&&mouseHook)?std::min(12,activeHz):activeHz;
        if(perch.active){
            if(perch.still(now)){
                CancelWaitableTimer(waitTimer);lastTargetHz_=0;
                sharedScratch=cat::RasterScratch{};rig.releaseGrid();
                updateTrayTip(L"猫猫光标 · 输入法候选窗");return;
            }
            targetHz=perch.wantsActiveFrames(now)?activeHz:std::min(12,activeHz);
        }
        if(habits.edgeActive()&&habits.peek.settled()&&mouseHook){
            CancelWaitableTimer(waitTimer);lastTargetHz_=0;
            sharedScratch=cat::RasterScratch{};rig.releaseGrid();
            updateTrayTip(L"猫猫光标 · 躲在屏幕外");return;
        }
        if(reaction.active()||returning.active||hasNotice)targetHz=activeHz;
        if(!returning.active && !perch.active && !hole.busy() && !hunt.busy() && !reaction.active() && !hasNotice && deepSleep && targetHz==12 && now-lastMoveMs>=45000 && !dragging && !hasOrigin){
            CancelWaitableTimer(waitTimer);
            lastTargetHz_=0;
            // The layered window keeps its last bitmap. All scratch is rebuilt on next draw.
            sharedScratch=cat::RasterScratch{};
            rig.releaseGrid();
            updateTrayTip(L"猫猫光标 · 熟睡中");
            return;
        }
        lastTargetHz_ = targetHz;
        LARGE_INTEGER due{};
        due.QuadPart=-cat::frameDelay100ns(lastTickMs,nowMs(),targetHz);
        SetWaitableTimer(waitTimer, &due, 0, nullptr, nullptr, FALSE);
    }
};

LRESULT CALLBACK mouseHookProc(int code, WPARAM wParam, LPARAM lParam) {
    if(code>=0 && g_app && g_app->lastTargetHz_<=12){
        auto pt=reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam)->pt;
        if(wParam!=WM_MOUSEMOVE || pt.x!=g_app->prevPt.x || pt.y!=g_app->prevPt.y) g_app->wake();
    }
    if (code >= 0 && g_app && !g_app->inTrayMenu && !g_app->suspended && !g_app->closing && wParam != WM_MOUSEMOVE) {
        const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        int delta = static_cast<short>(HIWORD(ms->mouseData));
        g_app->mouseRing.push({static_cast<UINT>(wParam), ms->pt, delta});
        PostMessageW(g_app->msgHwnd, WM_APP_MOUSE, 0, 0);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

bool App::installMouseHook() {
    if (mouseHook) return true;
    mouseHook = SetWindowsHookExW(WH_MOUSE_LL, mouseHookProc, hInst, 0);
    return mouseHook != nullptr;
}

void App::uninstallMouseHook() {
    if (mouseHook) {
        UnhookWindowsHookEx(mouseHook);
        mouseHook = nullptr;
    }
}

DWORD WINAPI guardWatcherProc(LPVOID param) {
    auto* app = static_cast<App*>(param);
    if (app && app->guardProc) {
        WaitForSingleObject(app->guardProc, INFINITE);
        if (!app->closing && app->msgHwnd) {
            PostMessageW(app->msgHwnd, WM_APP_GUARD_DEAD, 0, 0);
        }
    }
    return 0;
}

LRESULT CALLBACK spriteWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK msgWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_app && msg == g_app->taskbarCreatedMsg && msg != 0) {
        g_app->addTrayIcon();
        return 0;
    }
    switch (msg) {
        case WM_APP_TRAY:
            if (g_app) {
                if (lp == WM_LBUTTONDBLCLK) g_app->togglePause();
                else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) g_app->showTrayMenu();
            }
            return 0;
        case WM_APP_DESKTOP:if(g_app)g_app->collectNotices();return 0;
        case WM_APP_TAB_GONE:if(g_app)g_app->watch.tabRemoved(reinterpret_cast<HWND>(wp),ULONG_PTR(lp));return 0;
        case WM_APP_MOUSE:
            if (g_app) g_app->handleMouseEvents(nowMs());
            return 0;
        case WM_APP_GUARD_DEAD:
            if (g_app && !g_app->closing) {
                g_app->restoreCursor();
                DestroyWindow(hwnd);
            }
            return 0;
        case WM_TIMER:
            if(g_app&&wp==IDT_REACTION_CHECK){g_app->watch.check();return 0;}
            if(g_app&&wp==IDT_IME_CHECK){g_app->checkRime(nowMs());return 0;}
            if (g_app && wp == IDT_FULLSCREEN_CHECK) {
                g_app->checkFullscreen();
                if(!g_app->suspended && g_app->lastTargetHz_==0){
                    POINT pt{};
                    if(GetCursorPos(&pt) && (pt.x!=g_app->prevPt.x || pt.y!=g_app->prevPt.y)) g_app->wake();
                }
            }
            return 0;
        case WM_DISPLAYCHANGE:
            if(g_app){POINT pt{};if(GetCursorPos(&pt)){g_app->updateMonitorFor(pt,nowMs(),true);g_app->wake();}}
            return 0;
        case WM_COMMAND:
            if (g_app) {
                bool redrawNow = false;
                switch (LOWORD(wp)) {
                    case IDM_REACTIONS:
                        g_app->reactToWindows=!g_app->reactToWindows;
                        if(!g_app->reactToWindows)g_app->cancelReaction(nowMs(),g_app->hunt.last.hotX,g_app->hunt.last.hotY,true);
                        g_app->setupWatch();g_app->savePrefs();redrawNow=true;break;
                    case IDM_HISS:case IDM_CONFUSED:case IDM_CURIOUS:
                        redrawNow=g_app->startPreview(LOWORD(wp),nowMs());break;
                    case IDM_RIME:
                        g_app->followRime=!g_app->followRime;g_app->savePrefs();g_app->syncImeTimer();
                        if(!g_app->followRime)g_app->perch.leave(nowMs());g_app->wake();redrawNow=true;break;
                    case IDM_HOLE_AUTO:
                        g_app->randomTrips=!g_app->randomTrips;g_app->savePrefs();break;
                    case 1101:case 1102:case 1103:case 1104:case 1105:case 1106:case 1107:case 1108:case 1109:case IDM_HOLE_PREVIEW:
                        redrawNow=g_app->startPreview(LOWORD(wp),nowMs());break;
                    case IDM_WORKSHOP: openWorkshop(hwnd); break;
                    case IDM_PHOTO_IMPORT:
                        g_app->inTrayMenu=true;
                        g_app->restoreCursor();
                        redrawNow=importPhoto(hwnd);
                        g_app->inTrayMenu=false;
                        if(!g_app->suspended&&g_app->drawn)g_app->applyCursor(g_app->dragging);
                        g_app->wake();break;
                    case IDM_PHOTO_RESTORE: redrawNow=restorePhoto(hwnd);break;
                    case IDM_COAT_BLACK: case IDM_COAT_ORANGE: case IDM_COAT_CALICO:
                        if(cat::photoCoat().active() && !restorePhoto(hwnd))break;
                        g_app->coat = LOWORD(wp)==IDM_COAT_BLACK ? cat::CatCoat::Black : LOWORD(wp)==IDM_COAT_ORANGE ? cat::CatCoat::Orange : cat::CatCoat::Calico;
                        g_app->savePrefs(); redrawNow = true; break;
                    case IDM_SIZE_SMALL:  g_app->sizeVal = 55;  g_app->updateSpriteSizes(); g_app->savePrefs(); redrawNow = true; break;
                    case IDM_SIZE_MEDIUM: g_app->sizeVal = 78;  g_app->updateSpriteSizes(); g_app->savePrefs(); redrawNow = true; break;
                    case IDM_SIZE_LARGE:  g_app->sizeVal = 116; g_app->updateSpriteSizes(); g_app->savePrefs(); redrawNow = true; break;
                    case IDM_DEEP: g_app->deepSleep=!g_app->deepSleep; g_app->savePrefs(); redrawNow=true; break;
                    case IDM_FPS_AUTO:    g_app->fpsCap = 0;    g_app->savePrefs(); break;
                    case IDM_FPS_60:      g_app->fpsCap = 60;   g_app->savePrefs(); break;
                    case IDM_FPS_30:      g_app->fpsCap = 30;   g_app->savePrefs(); break;
                    case IDM_CUR_CATNIP:
                        g_app->cursorStyle = cat::CursorStyle::CatnipWand;
                        g_app->savePrefs();
                        if (!g_app->suspended && g_app->drawn) g_app->applyCursor(g_app->dragging);
                        break;
                    case IDM_CUR_NATIVE:
                        g_app->cursorStyle = cat::CursorStyle::SystemNative;
                        g_app->savePrefs();
                        g_app->restoreCursor();
                        break;
                    case IDM_AUTO_FS:
                        g_app->autoPauseFullscreen = !g_app->autoPauseFullscreen;
                        g_app->savePrefs();
                        g_app->checkFullscreen();
                        break;
                    case IDM_AUTOSTART:
                        if (!setAutoStart(!isAutoStartEnabled()))
                            MessageBoxW(hwnd, L"设置开机自启动失败（注册表写入被拒绝）。", L"CatCursor", MB_OK | MB_ICONWARNING);
                        break;
                    case IDM_TOGGLE:      g_app->togglePause(); break;
                    case IDM_EXIT:        DestroyWindow(hwnd); break;
                }
                if (redrawNow && !g_app->suspended) {
                    double now = nowMs();
                    g_app->renderFrame(now);
                    g_app->armNextTimer(now);
                }
            }
            return 0;
        case WM_QUERYENDSESSION:
        case WM_ENDSESSION:
            if (g_app) g_app->restoreCursor();
            return TRUE;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int runGuard(DWORD parentPid) {
    std::wstring evName = activeEventName(parentPid);
    std::wstring readyName = evName + L".Ready";
    HANDLE hActive = OpenEventW(SYNCHRONIZE, FALSE, evName.c_str());
    HANDLE hParent = OpenProcess(SYNCHRONIZE, FALSE, parentPid);
    HANDLE hReady  = OpenEventW(EVENT_MODIFY_STATE, FALSE, readyName.c_str());
    if (!hActive || !hParent || !hReady) {
        if (hActive) CloseHandle(hActive);
        if (hParent) CloseHandle(hParent);
        if (hReady) CloseHandle(hReady);
        return 1;
    }
    SetEvent(hReady);
    CloseHandle(hReady);


    WaitForSingleObject(hParent, INFINITE);
    if (WaitForSingleObject(hActive, 0) == WAIT_OBJECT_0) {
        cat::LaserCursor::restore();
    }
    CloseHandle(hActive);
    CloseHandle(hParent);
    return 0;
}

int runRenderSamples(const std::wstring& outDir) {
    CreateDirectoryW(outDir.c_str(), nullptr);
    cat::CatRig rig;
    const auto& clips = cat::CatClips::instance();
    cat::Canvas2D canvas;
    constexpr int W = 450, H = 450;
    constexpr double DPI = 1.5;
    canvas.resize(W, H, nullptr);

    struct Sample {
        const wchar_t* filename;
        cat::CatCoat coat;
        cat::ClipId clip;
        double t;
        double yaw;
        bool withYarn;
    };
    const Sample samples[] = {
        {L"01_black_idle.png",    cat::CatCoat::Black,  cat::ClipId::Idle,     0.0,  -45 * cat::DEG, false},
        {L"02_black_run.png",     cat::CatCoat::Black,  cat::ClipId::Run,      0.25, -45 * cat::DEG, false},
        {L"03_black_paw.png",     cat::CatCoat::Black,  cat::ClipId::PawLeft,  0.42, -45 * cat::DEG, false},
        {L"04_black_sleep.png",   cat::CatCoat::Black,  cat::ClipId::Sleep,    0.35, -45 * cat::DEG, false},
        {L"05_black_spin.png",    cat::CatCoat::Black,  cat::ClipId::SpinFall, 0.70, -45 * cat::DEG, false},
        {L"06_black_purr.png",    cat::CatCoat::Black,  cat::ClipId::Purr360,  0.45, -45 * cat::DEG, false},
        {L"07_black_meow.png",    cat::CatCoat::Black,  cat::ClipId::Meow,     0.35, -30 * cat::DEG, false},
        {L"08_orange_idle.png",   cat::CatCoat::Orange, cat::ClipId::Idle,     0.15, -45 * cat::DEG, false},
        {L"09_orange_yarn.png",   cat::CatCoat::Orange, cat::ClipId::Stretch,  0.25, -45 * cat::DEG, true},
        {L"10_calico_frontL.png", cat::CatCoat::Calico, cat::ClipId::Idle,     0.0,  -45 * cat::DEG, false},
        {L"11_calico_frontR.png", cat::CatCoat::Calico, cat::ClipId::Idle,     0.15,  45 * cat::DEG, false},
        {L"12_calico_back.png",   cat::CatCoat::Calico, cat::ClipId::Walk,     0.30, 145 * cat::DEG, false},
        {L"13_calico_sleep.png",  cat::CatCoat::Calico, cat::ClipId::Sleep,    0.35, -45 * cat::DEG, false},
        {L"14_calico_meow.png",   cat::CatCoat::Calico, cat::ClipId::Meow,     0.35, -20 * cat::DEG, false},
        {L"15_calico_yarn.png",   cat::CatCoat::Calico, cat::ClipId::Stretch,  0.25, -45 * cat::DEG, true},
    };

    for (const auto& s : samples) {
        cat::CatPose pose = clips.eval(s.clip, s.t, s.yaw);
        pose.root.yaw += s.yaw;
        canvas.resetState();
        canvas.clear();
        canvas.save();
        canvas.scale(DPI, DPI);

        cat::CatRig::DrawOpts opts;
        opts.x = 150.0;
        opts.y = 190.0;
        opts.scale = 1.0;
        opts.coat = s.coat;
        opts.hasView = true;
        opts.view[0] = 0; opts.view[1] = 0; opts.view[2] = 300; opts.view[3] = 300;
        rig.draw(canvas, pose, opts);

        if (s.withYarn) {
            cat::YarnBall yb;
            yb.beginAt(120.0, 200.0, 300.0, 300.0, 1.0);
            yb.carry(110.0, yb.z + 5.0, 0.016);
            yb.step(0.016, true);
            yb.draw(canvas);
        }
        canvas.restore();
        if(!savePremulBgraAsPng(outDir + L"\\" + s.filename, canvas.pixels(), W, H, true))return 5;
    }
    return 0;
}

int runRenderCursors(const std::wstring& outPath) {
    // 3x3 directional bend matrix (Left/Center/Right x Up/Center/Down) inside 32x32 logical box (4x zoom = 128x128 cell)
    constexpr int CELL = 128;
    constexpr int W = CELL * 3, H = CELL * 3;
    cat::Canvas2D c;
    c.resize(W, H, nullptr);
    c.clear();

    const double bVals[3] = {-1.0, 0.0, 1.0};
    for (int row = 0; row < 3; ++row) {
        for (int col = 0; col < 3; ++col) {
            double x0 = col * CELL, y0 = row * CELL;
            bool dark = ((row + col) & 1) == 1;
            c.setFillStyle(dark ? cat::RGBA::fromHex(0x2B2D30) : cat::RGBA::fromHex(0xF3F4F6));
            c.beginPath();
            c.moveTo(x0, y0); c.lineTo(x0 + CELL, y0); c.lineTo(x0 + CELL, y0 + CELL); c.lineTo(x0, y0 + CELL);
            c.closePath(); c.fill();

            // Subtle crosshair at the fixed click hotspot so we can visually confirm 0-px hotspot drift!
            double sc = 4.0;
            double hx = x0 + cat::LaserCursor::HOT_X * sc;
            double hy = y0 + cat::LaserCursor::HOT_Y * sc;
            c.setStrokeStyle(dark ? cat::RGBA{220, 225, 235, 110} : cat::RGBA{70, 75, 85, 110});
            c.setLineWidth(1.5);
            c.beginPath();
            c.moveTo(hx - 8, hy - 8); c.lineTo(hx + 8, hy + 8);
            c.moveTo(hx + 8, hy - 8); c.lineTo(hx - 8, hy + 8);
            c.stroke();

            cat::LaserCursor::drawCatnipWand(c, x0, y0, sc, bVals[col], bVals[row]);
        }
    }

    // Verify 48x48 bounding box at neutral AND extreme bend states (confirm zero clipping inside 48x48!)
    std::ofstream f(std::filesystem::path{getExeDir() + L"\\build\\wand_bbox.txt"}, std::ios::trunc);
    for (double by : {-1.0, 0.0, 1.0}) {
        for (double bx : {-1.0, 0.0, 1.0}) {
            cat::Canvas2D c48;
            c48.resize(48, 48, nullptr);
            c48.clear();
            cat::LaserCursor::drawCatnipWand(c48, 0.0, 0.0, 48.0 / 32.0, bx, by);
            int minX = 48, minY = 48, maxX = -1, maxY = -1;
            for (int y = 0; y < 48; ++y) {
                for (int x = 0; x < 48; ++x) {
                    if ((c48.pixels()[y * 48 + x] >> 24) > 20) {
                        minX = std::min(minX, x); minY = std::min(minY, y);
                        maxX = std::max(maxX, x); maxY = std::max(maxY, y);
                    }
                }
            }
            bool clipped = (minX == 0 || minY == 0 || maxX == 47 || maxY == 47);
            f << "b=(" << bx << "," << by << ") bbox=(" << minX << "," << minY << ")..(" << maxX << "," << maxY
              << ") W=" << (maxX - minX + 1) << " H=" << (maxY - minY + 1)
              << (clipped ? " CLIPPED!" : " ok") << "\n";
        }
    }
    return savePremulBgraAsPng(outPath, c.pixels(), W, H, false) ? 0 : 1;
}

int runSelfTest(HINSTANCE hInst) {
    App app;
    app.hInst = hInst;
    app.selfTest = true;

    WNDCLASSW sc{};
    sc.lpfnWndProc = spriteWndProc;
    sc.hInstance = hInst;
    sc.lpszClassName = L"CatCursorSpriteTest";
    RegisterClassW(&sc);

    if (!app.catWin.create(hInst, sc.lpszClassName) || !app.yarnWin.create(hInst, sc.lpszClassName)) {
        return 1;
    }

    POINT center{GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2};
    app.updateMonitorFor(center);
    double t = nowMs();

    auto stepAt = [&](POINT p, const char* act, int dx = 0, int dy = 0) {
        app.updateMonitorFor(p);
        double dipX = (p.x - app.monRect.left) / app.dpiScale;
        double dipY = (p.y - app.monRect.top) / app.dpiScale;
        app.ensureController(dipX, dipY, t);
        app.ctrl->pointerMove(dipX, dipY, t);
        if (std::strcmp(act, "left") == 0) app.ctrl->press(cat::PawSide::Left, dipX, dipY, t);
        else if (std::strcmp(act, "right") == 0) app.ctrl->press(cat::PawSide::Right, dipX, dipY, t);
        else if (std::strcmp(act, "both") == 0) app.ctrl->press(cat::PawSide::Both, dipX, dipY, t);
        else if (std::strcmp(act, "scroll") == 0) app.ctrl->scroll(dx, dy, t);
        else if (std::strcmp(act, "drag") == 0) app.beginYarn(dipX, dipY);
        else if (std::strcmp(act, "drop") == 0) app.releaseYarn(t);
        else if (std::strcmp(act, "meow") == 0) app.ctrl->meow(1.0);

        for (int f = 0; f < 10; ++f) {
            t += 16.0;
            app.renderFrame(t);
        }
    };

    POINT p = center;
    const char* actions[] = {"", "left", "right", "both", "scroll", "drag", "", "drop", "meow"};
    for (const char* act : actions) {
        p.x += 12; p.y += 6;
        stepAt(p, act, 0, 120);
        if (std::strcmp(act, "drag") == 0 && !(app.yarnHeld && app.yarnActive)) return 2;
    }
    // Also exercise orange & calico coats
    app.coat = cat::CatCoat::Orange;
    stepAt(p, "");
    app.coat = cat::CatCoat::Calico;
    stepAt(p, "");

    // Also verify calm/sleep state progression and motionTier() == 2
    for (int f = 0; f < 260; ++f) {
        t += 20.0;
        app.renderFrame(t);
    }
    int sleepTier = app.ctrl ? app.ctrl->motionTier() : -1;

    // Verify visible alpha pixels in layered cat buffer
    int visible = 0;
    const uint32_t* px = app.catWin.bits();
    int total = app.catWin.width() * app.catWin.height();
    for (int i = 0; i < total; ++i) {
        if ((px[i] >> 24) > 0) ++visible;
    }
    LONG_PTR ex = GetWindowLongPtrW(app.catWin.hwnd(), GWL_EXSTYLE);
    bool clickThrough = ((ex & (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE)) ==
                         (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE));

    // Verify 2D bend cursor template bank builds cleanly with zero handle leaks (without touching user's desktop cursor)
    DWORD gdiBefore = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD usrBefore = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);
    {
        cat::Canvas2D c48;
        c48.resize(48, 48, nullptr);
        for (int qy = -cat::LaserCursor::QY_HALF; qy <= cat::LaserCursor::QY_HALF; ++qy) {
            for (int qx = -cat::LaserCursor::QX_HALF; qx <= cat::LaserCursor::QX_HALF; ++qx) {
                c48.clear();
                cat::LaserCursor::drawCatnipWand(c48, 0.0, 0.0, 48.0 / 32.0,
                    static_cast<double>(qx) / cat::LaserCursor::QX_HALF,
                    static_cast<double>(qy) / cat::LaserCursor::QY_HALF);
            }
        }
    }
    DWORD gdiAfter = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    DWORD usrAfter = GetGuiResources(GetCurrentProcess(), GR_USEROBJECTS);

    // Verify fullscreen detection (borderless fullscreen -> true, normal window & sprite window -> false)
    bool fsTestOk = !isWindowFullscreen(app.catWin.hwnd());
    {
        WNDCLASSW fc{};
        fc.lpfnWndProc = DefWindowProcW;
        fc.hInstance = hInst;
        fc.lpszClassName = L"CatCursorFsTestWnd";
        RegisterClassW(&fc);
        const RECT& m = app.monRect;
        HWND hSmall = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, fc.lpszClassName, L"",
            WS_OVERLAPPEDWINDOW, m.left + 100, m.top + 100, 400, 300, nullptr, nullptr, hInst, nullptr);
        if (hSmall) {
            ShowWindow(hSmall, SW_SHOWNOACTIVATE);
            if (isWindowFullscreen(hSmall)) fsTestOk = false;
            DestroyWindow(hSmall);
        }
        HWND hFull = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED, fc.lpszClassName, L"",
            WS_POPUP, m.left, m.top, m.right - m.left, m.bottom - m.top, nullptr, nullptr, hInst, nullptr);
        if (hFull) {
            SetLayeredWindowAttributes(hFull, 0, 0, LWA_ALPHA); // invisible during self-test so user sees no flash!
            ShowWindow(hFull, SW_SHOWNOACTIVATE);
            if (!isWindowFullscreen(hFull)) fsTestOk = false;
            DestroyWindow(hFull);
        }
    }

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc));

    std::ofstream log(std::filesystem::path{getExeDir() + L"\\test.log"}, std::ios::trunc);
    log << "status=ok"
        << " sprite=" << app.catWin.width() << "x" << app.catWin.height()
        << " dpi=" << app.dpiScale
        << " visible_pixels=" << visible
        << " click_through=" << (clickThrough ? "true" : "false")
        << " sleep_tier=" << sleepTier
        << " fs_detect=" << (fsTestOk ? "true" : "false")
        << " gdi_delta=" << static_cast<long>(gdiAfter - gdiBefore)
        << " user_delta=" << static_cast<long>(usrAfter - usrBefore)
        << " private_kb=" << (pmc.PrivateUsage / 1024)
        << " working_set_kb=" << (pmc.WorkingSetSize / 1024)
        << "\n";

    if (!app.drawn || visible < 100 || !clickThrough || sleepTier != 2 || !fsTestOk) return 3;
    return 0;
}

#include "feature_test.inc"
#include "motion_check.inc"
#include "window_check.inc"

int runBench(HINSTANCE hInst, int seconds) {
    App app;
    app.hInst = hInst;
    app.selfTest = true;

    WNDCLASSW sc{};
    sc.lpfnWndProc = spriteWndProc;
    sc.hInstance = hInst;
    sc.lpszClassName = L"CatCursorSpriteBench";
    RegisterClassW(&sc);

    if (!app.catWin.create(hInst, sc.lpszClassName) || !app.yarnWin.create(hInst, sc.lpszClassName)) return 1;

    POINT center{GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2};
    app.updateMonitorFor(center);


    double start = nowMs();
    double end = start + seconds * 1000.0;
    std::vector<double> renderTimes;
    renderTimes.reserve(static_cast<size_t>(seconds) * 140);
    int frames = 0;
    double cur = start;

    app.coat = cat::CatCoat::Orange; // worst-case coat (with tabby stripes + clip!)
    while ((cur = nowMs()) < end) {
        double phase = (cur - start) / 1000.0;
        POINT p{
            center.x + static_cast<LONG>(std::cos(phase * 2.5) * 360.0),
            center.y + static_cast<LONG>(std::sin(phase * 1.9) * 220.0)
        };
        double t0 = nowMs();
        app.pollPointer(p, t0);
        if (frames == 60) {
            app.beginYarn((p.x - app.monRect.left) / app.dpiScale, (p.y - app.monRect.top) / app.dpiScale);
        } else if (frames == 180) {
            app.releaseYarn(t0);
        }
        app.renderFrame(t0);
        double dtRender = nowMs() - t0;
        renderTimes.push_back(dtRender);
        frames++;

        // Pace to 120 Hz
        Sleep(7);
    }

    std::sort(renderTimes.begin(), renderTimes.end());
    double sum = 0;
    for (double v : renderTimes) sum += v;
    double avg = renderTimes.empty() ? 0 : sum / renderTimes.size();
    double p50 = renderTimes.empty() ? 0 : renderTimes[renderTimes.size() / 2];
    double p95 = renderTimes.empty() ? 0 : renderTimes[static_cast<size_t>(renderTimes.size() * 0.95)];
    double mx  = renderTimes.empty() ? 0 : renderTimes.back();

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc));

    std::ofstream log(std::filesystem::path{getExeDir() + L"\\bench.log"}, std::ios::trunc);
    log << "surface_px=" << app.surface.side << " logical_px=" << app.surface.logical
        << " full_retries=" << app.surface.fallbacks
        << " cat_dib_bytes=" << app.catWin.width()*app.catWin.height()*4
        << " scratch_bytes=" << app.sharedScratch.cover.capacity()*4+app.sharedScratch.clipMask.capacity()
        << " grid_bytes=" << app.rig.storage()
        << " frames=" << frames
        << " avg_ms=" << avg
        << " p50_ms=" << p50
        << " p95_ms=" << p95
        << " max_ms=" << mx
        << " private_kb=" << (pmc.PrivateUsage / 1024)
        << " working_set_kb=" << (pmc.WorkingSetSize / 1024)
        << " peak_ws_kb=" << (pmc.PeakWorkingSetSize / 1024)
        << "\n";
    return 0;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    auto freeArgs = [&]() { if (argv) LocalFree(argv); };

    if (argc >= 2 && wcscmp(argv[1], L"--restore") == 0) {
        freeArgs();
        return cat::LaserCursor::restore() ? 0 : 1;
    }
    if (argc >= 3 && wcscmp(argv[1], L"--guard") == 0) {
        DWORD pid = static_cast<DWORD>(_wtoi(argv[2]));
        freeArgs();
        return runGuard(pid);
    }
    if(argc>=2 && wcscmp(argv[1],L"--v9-fixture")==0){freeArgs();return v9Fixture(hInst);}
    if(argc>=2 && wcscmp(argv[1],L"--v9-test")==0){freeArgs();return runV9Check(hInst);}
    if(argc>=2 && wcscmp(argv[1],L"--ime-diagnostic")==0){freeArgs();return catime::runDiagnostic(getExeDir()+L"\\ime-diagnostic.log");}
    if(argc>=2 && wcscmp(argv[1],L"--v101-test")==0){freeArgs();return runMotionContinuityCheck(hInst);}
    if(argc>=2 && wcscmp(argv[1],L"--v8-test")==0){freeArgs();return runFeatureTest(hInst);}
    if (argc >= 2 && wcscmp(argv[1], L"--self-test") == 0) {
        freeArgs();
        return runSelfTest(hInst);
    }
    // Offline diagnostic: exercises the same strict file reader and the full
    // native renderer without changing saved prefs, the cursor, or any skin file.
    if (argc >= 4 && wcscmp(argv[1], L"--render-photo") == 0) {
        const std::wstring skin=argv[2],dir=argv[3];
        freeArgs();
        if(!loadPhotoFrom(skin,false,nullptr))return 4;
        return runRenderSamples(dir);
    }
    if (argc >= 3 && wcscmp(argv[1], L"--render-samples") == 0) {
        std::wstring dir = argv[2];
        freeArgs();
        return runRenderSamples(dir);
    }
    if (argc >= 3 && wcscmp(argv[1], L"--render-cursors") == 0) {
        std::wstring outPath = argv[2];
        freeArgs();
        return runRenderCursors(outPath);
    }
    if (argc >= 2 && wcscmp(argv[1], L"--bench") == 0) {
        int sec = (argc >= 3) ? std::max(1, _wtoi(argv[2])) : 4;
        freeArgs();
        return runBench(hInst, sec);
    }
    freeArgs();

    // Single-instance mutex
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\CatCursor.Windows");
    if (!mutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (mutex) CloseHandle(mutex);
        MessageBoxW(nullptr,L"请先退出已运行的猫猫光标。",L"CatCursor Profile",MB_OK);
        return 2;
    }

    App app;
    g_app = &app;
    app.hInst = hInst;
    app.loadPrefs();
    loadPhotoFrom(activePhotoPath(),false,nullptr);
    app.habits.next=3; // let the first quiet spell show a new behavior
    app.hole.seed(static_cast<uint32_t>(GetTickCount64())^GetCurrentProcessId());
    app.taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");

    DWORD selfPid = GetCurrentProcessId();
    std::wstring evName = activeEventName(selfPid);
    std::wstring readyName = evName + L".Ready";
    app.activeEvent = CreateEventW(nullptr, TRUE, FALSE, evName.c_str());
    HANDLE hReady = CreateEventW(nullptr, TRUE, FALSE, readyName.c_str());

    // Register window classes
    WNDCLASSW mc{};
    mc.lpfnWndProc = msgWndProc;
    mc.hInstance = hInst;
    mc.lpszClassName = L"CatCursorMsgWnd";
    RegisterClassW(&mc);

    WNDCLASSW sc{};
    sc.lpfnWndProc = spriteWndProc;
    sc.hInstance = hInst;
    sc.lpszClassName = L"CatCursorSpriteWnd";
    RegisterClassW(&sc);

    app.msgHwnd = CreateWindowExW(0, mc.lpszClassName, L"CatCursor", 0, 0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!app.msgHwnd || !app.catWin.create(hInst, sc.lpszClassName) || !app.yarnWin.create(hInst, sc.lpszClassName)) {
        CloseHandle(hReady);
        CloseHandle(app.activeEvent);
        CloseHandle(mutex);
        return 1;
    }

    // Spawn lightweight crash-recovery guard process
    {
        std::wstring cmd = L"\"" + getExePath() + L"\" --guard " + std::to_wstring(selfPid);
        std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
        cmdBuf.push_back(L'\0');
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(hReady);
            CloseHandle(app.activeEvent);
            CloseHandle(mutex);
            return 1;
        }
        CloseHandle(pi.hThread);
        app.guardProc = pi.hProcess;
        if (WaitForSingleObject(hReady, 5000) != WAIT_OBJECT_0) {
            TerminateProcess(app.guardProc, 1);
            CloseHandle(app.guardProc);
            CloseHandle(hReady);
            CloseHandle(app.activeEvent);
            CloseHandle(mutex);
            return 1;
        }
        CloseHandle(hReady);
        app.guardWaitThread = CreateThread(nullptr, 0, guardWatcherProc, &app, 0, nullptr);
    }

    app.addTrayIcon();
    SetTimer(app.msgHwnd, IDT_FULLSCREEN_CHECK, 500, nullptr);

    // High-resolution waitable timer (Windows 10 1803+ / Windows 11)
    app.waitTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!app.waitTimer) {
        app.waitTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }

    // Check if already in fullscreen/game at startup before hooking/replacing cursor
    app.autoPaused = app.autoPauseFullscreen ? isFullscreenOrGameActive() : false;
    if (app.autoPaused) {
        app.suspended = true;
        app.updateTrayTip(L"猫猫光标 · 全屏自动静默中");
    } else {
        if (!app.installMouseHook()) {
            app.closing = true;
            KillTimer(app.msgHwnd, IDT_FULLSCREEN_CHECK);
            app.removeTrayIcon();
            TerminateProcess(app.guardProc, 0);
            CloseHandle(app.guardProc);
            CloseHandle(app.activeEvent);
            CloseHandle(mutex);
            return 1;
        }
        POINT pt{};
        GetCursorPos(&pt);
        double tNow = nowMs();
        app.pollPointer(pt, tNow);
        app.renderFrame(tNow);
        app.armNextTimer(tNow);
    }


    app.setupWatch();app.syncImeTimer();

    // Event-driven high-res message + animation loop
    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        if (app.suspended) {
            if (GetMessageW(&msg, nullptr, 0, 0) <= 0) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }

        DWORD waitRes = MsgWaitForMultipleObjects(1, &app.waitTimer, FALSE, INFINITE, QS_ALLINPUT);
        if (waitRes == WAIT_OBJECT_0) {
            double now = nowMs();
            app.handleMouseEvents(now);
            POINT curPt{};
            GetCursorPos(&curPt);
            app.pollPointer(curPt, now);
            app.renderFrame(now);
            app.armNextTimer(now);
        }
    }

    // Clean teardown & restore cursor
    app.closing = true;
    app.watch.shutdown();app.nativeIme.stop();
    KillTimer(app.msgHwnd, IDT_IME_CHECK);
    KillTimer(app.msgHwnd, IDT_FULLSCREEN_CHECK);
    if (app.waitTimer) { CancelWaitableTimer(app.waitTimer); CloseHandle(app.waitTimer); }
    app.uninstallMouseHook();
    app.restoreCursor();
    cat::LaserCursor::cleanupCache();
    app.removeTrayIcon();
    app.yarnWin.destroy();
    app.catWin.destroy();
    if (app.guardWaitThread) { CloseHandle(app.guardWaitThread); }
    if (app.guardProc) { CloseHandle(app.guardProc); }
    if (app.activeEvent) { CloseHandle(app.activeEvent); }
    CloseHandle(mutex);
    g_app = nullptr;
    return 0;
}
