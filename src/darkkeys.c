// DarkKeys — turns the keyboard backlight off once at sign-in; a small window toggles that autostart.
// No tray, no timers, no polling: after the sign-in run the user is in full control (Fn+Space etc.).
// Build: see build.sh
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <commctrl.h>
#include <winhttp.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include "version.h"

#define IOCTL_ENERGY 0x83102144
#define IOCTL_PM_GET 0x222680
#define IOCTL_PM_SET 0x222684
#define RUN_KEY  L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define RUN_NAME L"DarkKeys"
#define IDC_AUTOSTART 101
#define IDC_UPDATE 102
#define UPDATE_HOST L"gitee.com"
#define UPDATE_PATH L"/api/v5/repos/utitt/lenovo-keyboard-backlight-tool/releases/latest"
#define RELEASE_PAGE "https://gitee.com/utitt/lenovo-keyboard-backlight-tool/releases/tag/"

static int ioctl(HANDLE h, DWORD code, DWORD in, DWORD *out) {
    DWORD b = 0, len = 0;
    if (!DeviceIoControl(h, code, &in, sizeof in, &b, sizeof b, &len, NULL)) return 0;
    if (out) *out = b;
    return 1;
}

/* EnergyDrv (IdeaPad, Xiaoxin, ThinkBook): Off = 0x00033. 1 = it's this keyboard's driver and the backlight is off now */
static int off_energy(HANDLE h) {
    DWORD cap = 0, st = 0, d = 0;
    int capOk = ioctl(h, IOCTL_ENERGY, 0x01, &cap);
    if (!ioctl(h, IOCTL_ENERGY, 0x32, &st)) return 0;
    int lv = (int)((st >> 1) & 0x7fff), top = capOk && (cap & 1) && (cap >> 1) <= 3 ? (int)(cap >> 1) : -1;
    if (!(st & 1) || lv > 3 || top == 0) return 0;         /* not a backlight answer */
    if (top == 3 && !(st & 0x10000)) return 0;             /* models with Auto set 0x8000 */
    if (lv == 0) return 1;
    if (!ioctl(h, IOCTL_ENERGY, 0x00033, &d)) return 0;
    if (!ioctl(h, IOCTL_ENERGY, 0x32, &st)) return 0;
    return (st & 1) && ((st >> 1) & 0x7fff) == 0;
}

/* IBMPmDrv (ThinkPad): set keeps the current answer's flag bits, mode 0 = Off */
static int off_pm(HANDLE h) {
    DWORD st = 0, d = 0;
    if (!ioctl(h, IOCTL_PM_GET, 0, &st)) return 0;
    int lv = (int)(st & 0xF), top = (int)((st >> 8) & 0xF);
    if ((st & 0x80000000) || (st & 0x50000) != 0x50000 || top < 1) return 0;
    if (top > 2) top = 2;
    if (lv > top) return 0;
    if (lv == 0) return 1;
    DWORD v = ((st >> 13) & 0x100) | (st & 0xF0);
    if (!ioctl(h, IOCTL_PM_SET, v, &d) || (d & 0x80000000)) return 0;
    if (!ioctl(h, IOCTL_PM_GET, 0, &st)) return 0;
    return (st & 0xF) == 0;
}

static int turn_off_once(void) {
    HANDLE h = CreateFileW(L"\\\\.\\EnergyDrv", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { int ok = off_energy(h); CloseHandle(h); if (ok) return 1; }
    h = CreateFileW(L"\\\\.\\IBMPmDrv", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { int ok = off_pm(h); CloseHandle(h); if (ok) return 1; }
    return 0;
}

/* sign-in run: the driver may not be ready yet, retry for up to a minute, then give up */
static int run_startup_off(void) {
    for (int i = 0; i < 60; i++) {
        if (turn_off_once()) return 1;
        Sleep(1000);
    }
    return 0;
}

static int set_autostart(int on) {
    HKEY k;
    if (!on) {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_WRITE, &k) == ERROR_SUCCESS) {
            RegDeleteValueW(k, RUN_NAME);
            RegCloseKey(k);
        }
        return 1;
    }
    wchar_t exe[MAX_PATH], cmd[MAX_PATH + 16];
    if (!GetModuleFileNameW(NULL, exe, MAX_PATH)) return 0;
    swprintf(cmd, MAX_PATH + 16, L"\"%ls\" /startup", exe);
    if (RegCreateKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) return 0;
    int ok = RegSetValueExW(k, RUN_NAME, 0, REG_SZ, (BYTE*)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    RegCloseKey(k);
    return ok;
}

static int autostart_enabled(void) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    wchar_t v[8]; DWORD sz = sizeof v, type = 0;
    LONG r = RegQueryValueExW(k, RUN_NAME, NULL, &type, (BYTE*)v, &sz);
    RegCloseKey(k);
    return r == ERROR_SUCCESS || r == ERROR_MORE_DATA;
}

/* ---------- check for updates (Gitee releases API) ---------- */

static HRESULT CALLBACK update_cb(HWND h, UINT msg, WPARAM wp, LPARAM lp, LONG_PTR ref) {
    (void)h; (void)wp; (void)ref;
    if (msg == TDN_HYPERLINK_CLICKED)
        ShellExecuteW(NULL, L"open", (LPCWSTR)lp, NULL, NULL, SW_SHOWNORMAL);
    return S_OK;
}

/* find "key":"value" in compact JSON; on success copy the raw string (no escapes needed for tags/urls) */
static int jfind(const char *from, const char *key, char *out, int cap, const char **next) {
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(from, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return 0;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != '"') return 0;
    p++;
    int i = 0;
    while (*p && *p != '"' && i < cap - 1) {
        if (*p == '\\' && p[1]) p++;
        out[i++] = *p++;
    }
    out[i] = 0;
    if (next) *next = p;
    return i > 0;
}

static int exe_download_url(const char *json, char *out, int cap) {
    const char *p = json, *next;
    char url[512];
    while (jfind(p, "browser_download_url", url, sizeof url, &next)) {
        size_t n = strlen(url);
        if (n > 13 && strcmp(url + n - 13, "/DarkKeys.exe") == 0) {
            snprintf(out, cap, "%s", url);
            return 1;
        }
        p = next;
    }
    return 0;
}

static int parse_ver(const char *s, int v[3]) {
    v[0] = v[1] = v[2] = 0;
    while (*s && (*s < '0' || *s > '9')) s++;
    if (!*s) return 0;
    for (int i = 0; i < 3; i++) {
        if (*s < '0' || *s > '9') break;
        while (*s >= '0' && *s <= '9') v[i] = v[i] * 10 + (*s++ - '0');
        if (*s == '.') s++; else break;
    }
    return 1;
}

static int fetch_latest(char *buf, int cap) {
    HINTERNET hs = WinHttpOpen(L"DarkKeys", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hs) return 0;
    WinHttpSetTimeouts(hs, 3000, 3000, 3000, 3000);
    int ok = 0;
    HINTERNET hc = WinHttpConnect(hs, UPDATE_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    HINTERNET hr = hc ? WinHttpOpenRequest(hc, L"GET", UPDATE_PATH, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    if (hr && WinHttpSendRequest(hr, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(hr, NULL)) {
        DWORD status = 0, sz = sizeof status;
        if (WinHttpQueryHeaders(hr, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX) && status == 200) {
            DWORD total = 0, got = 0;
            while (total < (DWORD)cap - 1 && WinHttpReadData(hr, buf + total, (DWORD)cap - 1 - total, &got) && got > 0) total += got;
            buf[total] = 0;
            ok = total > 0;
        }
    }
    if (hr) WinHttpCloseHandle(hr);
    if (hc) WinHttpCloseHandle(hc);
    WinHttpCloseHandle(hs);
    return ok;
}

static void check_update(HWND owner) {
    static char json[65536];
    char tag[64], url[512];
    HCURSOR old = SetCursor(LoadCursorW(NULL, IDC_WAIT));
    int ok = fetch_latest(json, (int)sizeof json) && jfind(json, "tag_name", tag, sizeof tag, NULL);
    SetCursor(old);
    int tv[3], cv[3] = { DARKKEYS_VER_MAJOR, DARKKEYS_VER_MINOR, DARKKEYS_VER_PATCH };
    if (!ok || !parse_ver(tag, tv)) {
        MessageBoxW(owner, L"检查更新失败，请检查网络连接后重试。", L"检查更新", MB_OK | MB_ICONWARNING);
        return;
    }
    int cmp = 0;
    for (int i = 0; i < 3 && !cmp; i++) if (tv[i] != cv[i]) cmp = tv[i] > cv[i] ? 1 : -1;
    if (cmp <= 0) {
        wchar_t m[128];
        swprintf(m, 128, L"当前已是最新版本（v%hs）。", DARKKEYS_VER_STR);
        MessageBoxW(owner, m, L"检查更新", MB_OK | MB_ICONINFORMATION);
        return;
    }
    wchar_t wtag[64], wurl[512], instr[96], content[1024];
    MultiByteToWideChar(CP_UTF8, 0, tag, -1, wtag, 64);
    if (!exe_download_url(json, url, sizeof url))
        snprintf(url, sizeof url, "%s%s", RELEASE_PAGE, tag);
    MultiByteToWideChar(CP_UTF8, 0, url, -1, wurl, 512);
    swprintf(instr, 96, L"发现新版本 %ls", wtag);
    swprintf(content, 1024, L"当前版本：v%hs\n最新版本：%ls\n\n<a href=\"%ls\">点击下载新版本</a>", DARKKEYS_VER_STR, wtag, wurl);
    TASKDIALOGCONFIG cfg = { sizeof cfg };
    cfg.hwndParent = owner;
    cfg.hInstance = GetModuleHandleW(NULL);
    cfg.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_ALLOW_DIALOG_CANCELLATION;
    cfg.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    cfg.pszWindowTitle = L"检查更新";
    cfg.pszMainInstruction = instr;
    cfg.pszContent = content;
    cfg.pfCallback = update_cb;
    TaskDialogIndirect(&cfg, NULL, NULL, NULL);
}

/* ---------- settings window ---------- */
static HFONT g_font;

static int S(int v) { return MulDiv(v, (int)GetDpiForSystem(), 96); }

static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK) {
            HWND c = GetDlgItem(h, IDC_AUTOSTART);
            set_autostart(SendMessageW(c, BM_GETCHECK, 0, 0) == BST_CHECKED);
            DestroyWindow(h);
        } else if (LOWORD(wp) == IDCANCEL) {
            DestroyWindow(h);
        } else if (LOWORD(wp) == IDC_UPDATE) {
            check_update(h);
        }
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: if (g_font) { DeleteObject(g_font); g_font = NULL; } PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static int settings_window(HINSTANCE inst, int show) {
    WNDCLASSEXW wc = { sizeof wc };
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"DarkKeysSettings";
    if (!RegisterClassExW(&wc)) return 1;

    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU, ex = WS_EX_DLGMODALFRAME;
    RECT rc = { 0, 0, S(380), S(150) };
    AdjustWindowRectEx(&rc, style, FALSE, ex);
    int w = rc.right - rc.left, hgt = rc.bottom - rc.top;
    HWND h = CreateWindowExW(ex, wc.lpszClassName, L"DarkKeys 设置", style,
                             (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - hgt) / 2,
                             w, hgt, NULL, NULL, inst, NULL);
    if (!h) return 1;

    HWND chk = CreateWindowW(L"BUTTON", L"开机自启动", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                             S(16), S(16), S(348), S(22), h, (HMENU)(INT_PTR)IDC_AUTOSTART, inst, NULL);
    SendMessageW(chk, BM_SETCHECK, autostart_enabled() ? BST_CHECKED : BST_UNCHECKED, 0);
    CreateWindowW(L"STATIC", L"开机时运行一次：把键盘背光关闭，然后退出（不常驻）。\n背光随时可用 Fn+Space 手动切换。",
                  WS_CHILD | WS_VISIBLE | SS_LEFT, S(16), S(48), S(348), S(46), h, NULL, inst, NULL);
    CreateWindowW(L"BUTTON", L"确定", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                  S(204), S(106), S(76), S(26), h, (HMENU)(INT_PTR)IDOK, inst, NULL);
    CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                  S(288), S(106), S(76), S(26), h, (HMENU)(INT_PTR)IDCANCEL, inst, NULL);
    CreateWindowW(L"BUTTON", L"检查更新", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                  S(16), S(106), S(88), S(26), h, (HMENU)(INT_PTR)IDC_UPDATE, inst, NULL);

    NONCLIENTMETRICSW ncm = { sizeof ncm };
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0)) g_font = CreateFontIndirectW(&ncm.lfMessageFont);
    if (g_font) for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) SendMessageW(c, WM_SETFONT, (WPARAM)g_font, FALSE);

    ShowWindow(h, show ? show : SW_SHOWNORMAL);
    UpdateWindow(h);
    SetFocus(chk);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show) {
    (void)prev;
    if (cmd) {
        if (wcsstr(cmd, L"/startup")) return run_startup_off() ? 0 : 1;
        if (wcsstr(cmd, L"/autostart on")) return set_autostart(1) ? 0 : 1;
        if (wcsstr(cmd, L"/autostart off")) { set_autostart(0); return 0; }
    }
    return settings_window(inst, show);
}
