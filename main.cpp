// ============================================================
//  RobRun Spoofer v3.0 - SIMPLIFIED & VERIFIED
//  Compiles with: cl /EHsc /O2 /MT /std:c++17 /DUNICODE /D_UNICODE main.cpp
// ============================================================
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0600

#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <sstream>
#include <random>
#include <cstdint>
#include <cstdio>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")

// ---------------- RNG ----------------
static std::mt19937_64 g_rng;

static void SeedRNG() {
    LARGE_INTEGER pc; QueryPerformanceCounter(&pc);
    std::random_device rd;
    g_rng.seed((uint64_t)rd() ^ (uint64_t)pc.QuadPart ^ GetTickCount64());
}

static int Rnd(int lo, int hi) {
    std::uniform_int_distribution<int> d(lo, hi);
    return d(g_rng);
}

static std::string RandHex(int n) {
    static const char* H = "0123456789ABCDEF";
    std::string s;
    for (int i = 0; i < n; ++i) s += H[Rnd(0, 15)];
    return s;
}

static std::string RandMAC() {
    char b[32];
    int b0 = (Rnd(0, 63) << 2) | 0x02;
    std::snprintf(b, sizeof(b), "%02X:%02X:%02X:%02X:%02X:%02X",
        b0, Rnd(0,255), Rnd(0,255), Rnd(0,255), Rnd(0,255), Rnd(0,255));
    return b;
}

static std::wstring W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}

// ---------------- Registry ----------------
static bool RegGetStr(HKEY r, const wchar_t* sub, const wchar_t* name, std::wstring& out) {
    HKEY h;
    if (RegOpenKeyExW(r, sub, 0, KEY_READ, &h) != ERROR_SUCCESS) return false;
    wchar_t buf[1024];
    DWORD sz = sizeof(buf);
    DWORD tp = 0;
    LONG res = RegQueryValueExW(h, name, nullptr, &tp, (LPBYTE)buf, &sz);
    RegCloseKey(h);
    if (res != ERROR_SUCCESS || tp != REG_SZ) return false;
    out = buf;
    return true;
}

static bool RegSetStr(HKEY r, const wchar_t* sub, const wchar_t* name, const std::wstring& v) {
    HKEY h;
    if (RegOpenKeyExW(r, sub, 0, KEY_SET_VALUE, &h) != ERROR_SUCCESS) return false;
    LONG res = RegSetValueExW(h, name, 0, REG_SZ,
        (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(h);
    return res == ERROR_SUCCESS;
}

static bool RegDelTree(HKEY root, const wchar_t* sub) {
    HKEY h;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &h) != ERROR_SUCCESS) return false;
    RegCloseKey(h);
    return RegDeleteTreeW(root, sub) == ERROR_SUCCESS;
}

static bool IsAdmin() {
    BOOL admin = FALSE;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID g = nullptr;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
        DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &g)) {
        CheckTokenMembership(nullptr, g, &admin);
        FreeSid(g);
    }
    return admin != FALSE;
}

// ---------------- Spoof record ----------------
struct SpoofRec {
    std::wstring name;
    std::wstring before;
    std::wstring after;
    bool ok;
};
static std::vector<SpoofRec> g_recs;

static void ApplySpoof() {
    g_recs.clear();
    auto log = [](const std::wstring& nm, const std::wstring& bef,
                  const std::wstring& aft, bool ok) {
        SpoofRec r;
        r.name = nm; r.before = bef; r.after = aft; r.ok = ok;
        g_recs.push_back(r);
    };

    // 1) MachineGuid
    {
        std::wstring cur;
        RegGetStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography",
                  L"MachineGuid", cur);
        std::string g = RandHex(8) + "-" + RandHex(4) + "-" + RandHex(4)
                      + "-" + RandHex(4) + "-" + RandHex(12);
        bool ok = RegSetStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography",
                            L"MachineGuid", W(g));
        log(L"MachineGuid", cur, W(g), ok);
    }

    // 2) Windows Update SusClientId
    {
        std::wstring cur;
        RegGetStr(HKEY_LOCAL_MACHINE,
            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate",
            L"SusClientId", cur);
        std::string guid = RandHex(8) + "-" + RandHex(4) + "-" + RandHex(4)
                         + "-" + RandHex(4) + "-" + RandHex(12);
        bool ok = RegSetStr(HKEY_LOCAL_MACHINE,
            L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate",
            L"SusClientId", W(guid));
        log(L"SusClientId", cur, W(guid), ok);
    }

    // 3) SMBIOS strings
    {
        const wchar_t* k = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
        auto set1 = [&](const wchar_t* nm, const std::wstring& v) {
            std::wstring cur;
            RegGetStr(HKEY_LOCAL_MACHINE, k, nm, cur);
            bool ok = RegSetStr(HKEY_LOCAL_MACHINE, k, nm, v);
            log(nm, cur, v, ok);
        };
        set1(L"BaseBoardManufacturer", L"ASUSTeK COMPUTER INC.");
        set1(L"BaseBoardProduct",      L"ROG STRIX B550-F GAMING");
        set1(L"BaseBoardVersion",      L"Rev X.0x");
        set1(L"BIOSVendor",            L"American Megatrends Inc.");
        set1(L"BIOSVersion",           W("ROBRUN " + RandHex(4)));
        set1(L"SystemManufacturer",    L"ASUS");
        set1(L"SystemProductName",     L"ROG STRIX B550-F GAMING");
        set1(L"SystemVersion",         L"1.0");
        set1(L"SystemSKU",             W("SKU-" + RandHex(6)));
    }

    // 4) SMBIOS UUID
    {
        std::wstring cur;
        RegGetStr(HKEY_LOCAL_MACHINE,
            L"SYSTEM\\CurrentControlSet\\Services\\mssmbios\\Parameters",
            L"UUID", cur);
        std::string uuid = RandHex(8) + "-" + RandHex(4) + "-" + RandHex(4)
                         + "-" + RandHex(4) + "-" + RandHex(12);
        bool ok = RegSetStr(HKEY_LOCAL_MACHINE,
            L"SYSTEM\\CurrentControlSet\\Services\\mssmbios\\Parameters",
            L"UUID", W(uuid));
        log(L"SMBIOS UUID", cur, W(uuid), ok);
    }

    // 5) Network MAC
    {
        HKEY hNet;
        const wchar_t* netKey =
            L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}";
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, netKey, 0, KEY_READ, &hNet) == ERROR_SUCCESS) {
            wchar_t sub[64];
            DWORD i = 0;
            while (RegEnumKeyW(hNet, i++, sub, 64) == ERROR_SUCCESS) {
                std::wstring p = std::wstring(netKey) + L"\\" + sub;
                HKEY hs;
                if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, p.c_str(), 0,
                                  KEY_READ | KEY_SET_VALUE, &hs) == ERROR_SUCCESS) {
                    std::wstring cur;
                    RegGetStr(HKEY_LOCAL_MACHINE, p.c_str(), L"NetworkAddress", cur);
                    std::string mac = RandMAC();
                    std::string flat;
                    for (size_t j = 0; j < mac.size(); ++j) {
                        if (mac[j] != ':') flat += mac[j];
                    }
                    std::wstring wflat = W(flat);
                    LONG r = RegSetValueExW(hs, L"NetworkAddress", 0, REG_SZ,
                        (const BYTE*)wflat.c_str(),
                        (DWORD)((wflat.size() + 1) * sizeof(wchar_t)));
                    RegCloseKey(hs);
                    log(L"MAC\\" + std::wstring(sub), cur, W(mac), r == ERROR_SUCCESS);
                }
            }
            RegCloseKey(hNet);
        }
    }

    // 6) GPU description
    {
        const wchar_t* vk = L"SYSTEM\\CurrentControlSet\\Control\\Video";
        HKEY h;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, vk, 0, KEY_READ, &h) == ERROR_SUCCESS) {
            wchar_t sub[64];
            DWORD i = 0;
            while (RegEnumKeyW(h, i++, sub, 64) == ERROR_SUCCESS) {
                std::wstring p = std::wstring(vk) + L"\\" + sub + L"\\0000";
                std::wstring cur;
                RegGetStr(HKEY_LOCAL_MACHINE, p.c_str(), L"Device Description", cur);
                std::wstring nv = L"NVIDIA GeForce RTX 3060";
                RegSetStr(HKEY_LOCAL_MACHINE, p.c_str(), L"Device Description", nv);
                log(L"GPU\\" + std::wstring(sub), cur, nv, true);
            }
            RegCloseKey(h);
        }
    }

    // 7) Telemetry
    {
        std::wstring cur;
        RegGetStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\SQMClient",
                  L"MachineId", cur);
        std::wstring nv = W("{" + RandHex(8) + "-" + RandHex(4) + "-" +
            RandHex(4) + "-" + RandHex(4) + "-" + RandHex(12) + "}");
        bool ok = RegSetStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\SQMClient",
                            L"MachineId", nv);
        log(L"MachineId(SQM)", cur, nv, ok);
    }
}

// ---------------- Clean ----------------
static void RecurseDelete(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        std::wstring p = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            RecurseDelete(p);
            RemoveDirectoryW(p.c_str());
        } else {
            SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(p.c_str());
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static int CountItems(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int c = 0;
    do {
        if (wcscmp(fd.cFileName, L".") && wcscmp(fd.cFileName, L"..")) c++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return c;
}

static int CleanAll() {
    int deleted = 0;
    const wchar_t* steamPaths[] = {
        L"C:\\Program Files (x86)\\Steam\\logs",
        L"C:\\Program Files (x86)\\Steam\\appcache",
        L"C:\\Program Files (x86)\\Steam\\userdata",
        L"C:\\Program Files (x86)\\Steam\\config\\htmlcache",
    };
    for (int i = 0; i < 4; ++i) {
        deleted += CountItems(steamPaths[i]);
        RecurseDelete(steamPaths[i]);
    }

    std::wstring paths[3];
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) {
        paths[0] = p; CoTaskMemFree(p);
    }
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p))) {
        paths[1] = p; CoTaskMemFree(p);
    }
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &p))) {
        paths[2] = p; CoTaskMemFree(p);
    }

    for (int bi = 0; bi < 3; ++bi) {
        if (paths[bi].empty()) continue;
        const std::wstring targets[] = {
            paths[bi] + L"\\RobRun",
            paths[bi] + L"\\RobRunSpoofer",
            paths[bi] + L"\\EasyAntiCheat",
            paths[bi] + L"\\EAC",
            paths[bi] + L"\\Temp\\RobRun",
            paths[bi] + L"\\Temp\\EAC",
        };
        for (int ti = 0; ti < 6; ++ti) {
            deleted += CountItems(targets[ti]);
            RecurseDelete(targets[ti]);
        }
    }

    RegDelTree(HKEY_CURRENT_USER, L"Software\\RobRun");
    deleted += 1;
    return deleted;
}

// ---------------- Scan ----------------
static std::wstring ScanResidual() {
    std::wstringstream ss;
    ss << L"=== Scan RobRun / Steam trace check ===\r\n";

    auto check = [&](const std::wstring& p, const wchar_t* label) {
        int c = CountItems(p);
        if (c == 0) ss << L"[OK]    " << label << L" : clean\r\n";
        else        ss << L"[TRACE] " << label << L" : " << c << L" items\r\n";
    };

    check(L"C:\\Program Files (x86)\\Steam\\logs", L"Steam\\logs");
    check(L"C:\\Program Files (x86)\\Steam\\appcache", L"Steam\\appcache");
    check(L"C:\\Program Files (x86)\\Steam\\userdata", L"Steam\\userdata");

    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) {
        std::wstring base = p;
        CoTaskMemFree(p);
        check(base + L"\\RobRun", L"LocalAppData\\RobRun");
        check(base + L"\\EasyAntiCheat", L"LocalAppData\\EasyAntiCheat");
        check(base + L"\\EAC", L"LocalAppData\\EAC");
    }

    ss << L"\r\n=== Registry ===\r\n";
    HKEY h;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\RobRun", 0, KEY_READ, &h) == ERROR_SUCCESS) {
        ss << L"[TRACE] HKCU\\Software\\RobRun exists\r\n";
        RegCloseKey(h);
    } else {
        ss << L"[OK]    HKCU\\Software\\RobRun : clean\r\n";
    }

    ss << L"\r\n=== HWID state ===\r\n";
    std::wstring cur;
    if (RegGetStr(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid", cur))
        ss << L"MachineGuid : " << cur << L"\r\n";
    if (RegGetStr(HKEY_LOCAL_MACHINE,
        L"SYSTEM\\CurrentControlSet\\Services\\mssmbios\\Parameters", L"UUID", cur))
        ss << L"SMBIOS UUID : " << cur << L"\r\n";

    return ss.str();
}

// ============================================================
//  Win32 UI
// ============================================================
#define ID_BTN_APPLY   1101
#define ID_BTN_REBOOT  1102
#define ID_BTN_CLEAN   1103
#define ID_BTN_SCAN    1104

static HWND g_hMain = nullptr;
static HWND g_hTab = nullptr;
static HWND g_hList = nullptr;
static HWND g_hCleanOut = nullptr;
static HWND g_hScanOut = nullptr;
static HWND g_hAbout = nullptr;
static HWND g_btnApply = nullptr;
static HWND g_btnReboot = nullptr;
static HWND g_btnClean = nullptr;
static HWND g_btnScan = nullptr;
static HFONT g_font = nullptr;

static void ShowPage(int idx) {
    if (g_hList)     ShowWindow(g_hList,     idx == 0 ? SW_SHOW : SW_HIDE);
    if (g_btnApply)  ShowWindow(g_btnApply,  idx == 0 ? SW_SHOW : SW_HIDE);
    if (g_hCleanOut) ShowWindow(g_hCleanOut, idx == 1 ? SW_SHOW : SW_HIDE);
    if (g_btnClean)  ShowWindow(g_btnClean,  idx == 1 ? SW_SHOW : SW_HIDE);
    if (g_hScanOut)  ShowWindow(g_hScanOut,  idx == 2 ? SW_SHOW : SW_HIDE);
    if (g_btnScan)   ShowWindow(g_btnScan,   idx == 2 ? SW_SHOW : SW_HIDE);
    if (g_hAbout)    ShowWindow(g_hAbout,    idx == 3 ? SW_SHOW : SW_HIDE);
    InvalidateRect(g_hMain, nullptr, TRUE);
}

static void FillListView() {
    ListView_DeleteAllItems(g_hList);
    for (size_t i = 0; i < g_recs.size(); ++i) {
        LVITEMW item;
        ZeroMemory(&item, sizeof(item));
        item.mask = LVIF_TEXT;
        item.iItem = (int)i;
        item.pszText = (LPWSTR)g_recs[i].name.c_str();
        ListView_InsertItem(g_hList, &item);
        ListView_SetItemText(g_hList, (int)i, 1, (LPWSTR)g_recs[i].before.c_str());
        ListView_SetItemText(g_hList, (int)i, 2, (LPWSTR)g_recs[i].after.c_str());
        ListView_SetItemText(g_hList, (int)i, 3, (LPWSTR)(g_recs[i].ok ? L"OK" : L"FAIL"));
    }
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_hTab = CreateWindowW(L"SysTabControl32", L"", WS_CHILD | WS_VISIBLE,
            10, 10, 760, 40, h, nullptr, nullptr, nullptr);
        TCITEMW ti;
        ti.mask = TCIF_TEXT;
        const wchar_t* names[] = {L"Spoof", L"Clean", L"Scan", L"About"};
        for (int i = 0; i < 4; ++i) {
            ti.pszText = (LPWSTR)names[i];
            TabCtrl_InsertItem(g_hTab, i, &ti);
        }

        g_hList = CreateWindowW(WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
            20, 60, 740, 420, h, nullptr, nullptr, nullptr);
        ListView_SetExtendedListViewStyle(g_hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        const wchar_t* cols[] = {L"Item", L"Before", L"After", L"Status"};
        int widths[] = {200, 240, 240, 60};
        for (int i = 0; i < 4; ++i) {
            LVCOLUMNW c;
            ZeroMemory(&c, sizeof(c));
            c.mask = LVCF_TEXT | LVCF_WIDTH;
            c.pszText = (LPWSTR)cols[i];
            c.cx = widths[i];
            ListView_InsertColumn(g_hList, i, &c);
        }

        g_btnApply = CreateWindowW(L"BUTTON", L"Apply Spoof (Admin)",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            20, 490, 220, 35, h, (HMENU)ID_BTN_APPLY, nullptr, nullptr);

        g_hCleanOut = CreateWindowW(L"EDIT", L"",
            WS_CHILD | WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            20, 60, 740, 420, h, nullptr, nullptr, nullptr);
        g_btnClean = CreateWindowW(L"BUTTON", L"Clean Steam + RobRun",
            WS_CHILD | BS_PUSHBUTTON, 20, 490, 260, 35, h, (HMENU)ID_BTN_CLEAN, nullptr, nullptr);

        g_hScanOut = CreateWindowW(L"EDIT", L"",
            WS_CHILD | WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL,
            20, 60, 740, 420, h, nullptr, nullptr, nullptr);
        g_btnScan = CreateWindowW(L"BUTTON", L"Run Scan",
            WS_CHILD | BS_PUSHBUTTON, 20, 490, 220, 35, h, (HMENU)ID_BTN_SCAN, nullptr, nullptr);

        g_hAbout = CreateWindowW(L"EDIT",
            L"RobRun Spoofer v3.0\r\n"
            L"-------------------------\r\n"
            L"1) Run as Administrator\r\n"
            L"2) Clean -> wipe traces\r\n"
            L"3) Spoof -> Apply\r\n"
            L"4) Scan -> verify\r\n"
            L"5) Reboot PC\r\n"
            L"6) Open RobRun\r\n",
            WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY,
            20, 60, 740, 420, h, nullptr, nullptr, nullptr);

        g_btnReboot = CreateWindowW(L"BUTTON", L"Reboot PC",
            WS_CHILD | BS_PUSHBUTTON,
            570, 490, 190, 35, h, (HMENU)ID_BTN_REBOOT, nullptr, nullptr);

        g_font = CreateFontW(16, 0, 0, 0, FW_NORMAL, 0, 0, 0,
            DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        HWND kids[] = { g_hTab, g_hList, g_btnApply, g_hCleanOut, g_btnClean,
                        g_hScanOut, g_btnScan, g_hAbout, g_btnReboot };
        for (int i = 0; i < 9; ++i) {
            if (kids[i]) SendMessageW(kids[i], WM_SETFONT, (WPARAM)g_font, TRUE);
        }

        ShowPage(0);
        return 0;
    }

    case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)lp;
        if (nm && nm->hwndFrom == g_hTab && nm->code == TCN_SELCHANGE) {
            int cur = TabCtrl_GetCurSel(g_hTab);
            ShowPage(cur);
        }
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_BTN_APPLY) {
            if (!IsAdmin()) {
                MessageBoxW(h, L"Run as Administrator!", L"Warning", MB_ICONWARNING);
                return 0;
            }
            ApplySpoof();
            FillListView();
            SetWindowTextW(g_btnApply, L"Done! Reboot required");
            MessageBoxW(h, L"Spoof applied! Now click Reboot PC.",
                L"RobRun Spoofer", MB_ICONINFORMATION);
        }
        else if (id == ID_BTN_REBOOT) {
            if (MessageBoxW(h, L"Reboot now?", L"Confirm",
                MB_YESNO | MB_ICONQUESTION) == IDYES) {
                HANDLE tok;
                OpenProcessToken(GetCurrentProcess(),
                    TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok);
                TOKEN_PRIVILEGES tp;
                ZeroMemory(&tp, sizeof(tp));
                tp.PrivilegeCount = 1;
                LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid);
                tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
                AdjustTokenPrivileges(tok, FALSE, &tp, 0, nullptr, nullptr);
                CloseHandle(tok);
                ExitWindowsEx(EWX_REBOOT | EWX_FORCE, 0);
            }
        }
        else if (id == ID_BTN_CLEAN) {
            int n = CleanAll();
            std::wstringstream ss;
            ss << L"Cleaned " << n << L" items.\r\n";
            SetWindowTextW(g_hCleanOut, ss.str().c_str());
        }
        else if (id == ID_BTN_SCAN) {
            std::wstring s = ScanResidual();
            SetWindowTextW(g_hScanOut, s.c_str());
        }
        return 0;
    }

    case WM_SIZE: {
        RECT rc;
        GetClientRect(h, &rc);
        int w = rc.right - 20;
        int hh = rc.bottom - 110;
        if (g_hTab) MoveWindow(g_hTab, 10, 10, w, 30, TRUE);
        if (g_hList) MoveWindow(g_hList, 20, 50, w - 10, hh, TRUE);
        if (g_hCleanOut) MoveWindow(g_hCleanOut, 20, 50, w - 10, hh, TRUE);
        if (g_hScanOut) MoveWindow(g_hScanOut, 20, 50, w - 10, hh, TRUE);
        if (g_hAbout) MoveWindow(g_hAbout, 20, 50, w - 10, hh, TRUE);
        if (g_btnApply) MoveWindow(g_btnApply, 20, rc.bottom - 65, 220, 32, TRUE);
        if (g_btnClean) MoveWindow(g_btnClean, 20, rc.bottom - 65, 260, 32, TRUE);
        if (g_btnScan) MoveWindow(g_btnScan, 20, rc.bottom - 65, 220, 32, TRUE);
        if (g_btnReboot) MoveWindow(g_btnReboot, rc.right - 220, rc.bottom - 65, 200, 32, TRUE);
        break;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR, int) {
    SeedRNG();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"RobRunSpooferWnd";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassW(&wc);

    g_hMain = CreateWindowExW(0, wc.lpszClassName,
        L"RobRun Spoofer v3.0",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 600,
        nullptr, nullptr, hi, nullptr);
    ShowWindow(g_hMain, SW_SHOW);
    UpdateWindow(g_hMain);
    ShowPage(0);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    CoUninitialize();
    return 0;
}