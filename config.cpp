#include "config.h"
#include <cstdio>
#include <unordered_set>

Cfg   g_cfg;
Bind* g_capture = nullptr;

namespace {
    bool g_prevKey[256]{};

    BindInfo* Links(int& n) {
        static BindInfo t[] = {
            { &g_cfg.kAimbot,    &g_cfg.aimEnable,  L"Aimbot"       },
            { &g_cfg.kSilent,    &g_cfg.slEnable,   L"Silent aim"   },
            { &g_cfg.kMagic,     &g_cfg.slBypass,   L"WaveShield bypass" },
            { &g_cfg.kTrigger,   &g_cfg.trEnable,   L"Triggerbot"   },
            { &g_cfg.kEsp,       &g_cfg.enableEsp,  L"ESP"          },
            { &g_cfg.kRapid,     &g_cfg.wRapid,     L"Rapid fire"   },
            { &g_cfg.kGod,       &g_cfg.pGod,       L"God mode"     },
            { &g_cfg.kInvisible, &g_cfg.pInvisible, L"Invisible"    },
            { &g_cfg.kNoclip,    &g_cfg.pNoclip,    L"Noclip"       },
            { &g_cfg.kStrafe,    &g_cfg.pStrafe,    L"Strafe macro" },
        };
        n = (int)(sizeof(t) / sizeof(t[0]));
        return t;
    }
    bool Down(unsigned vk) { return vk && (GetAsyncKeyState((int)vk) & 0x8000) != 0; }
}

int BindCount() { int n = 0; Links(n); return n; }
BindInfo BindAt(int i) {
    int n = 0;
    BindInfo* t = Links(n);
    return (i >= 0 && i < n) ? t[i] : BindInfo{ nullptr, nullptr, L"" };
}

void BindsUpdate() {
    if (g_capture) return;              // atama sırasında tetikleme yok

    bool now[256]{};
    int n = 0;
    BindInfo* l = Links(n);

    for (int i = 0; i < n; ++i) {
        const unsigned vk = l[i].bind->vk;
        if (!vk || vk > 255) continue;
        const bool d = Down(vk);
        now[vk] = d;
        if (l[i].bind->mode == 0) {
            *l[i].value = d;
        } else if (d && !g_prevKey[vk]) {
            *l[i].value = !*l[i].value;
        }
    }

    const unsigned mk = g_cfg.kMenu.vk;
    if (mk && mk < 256) {
        const bool d = Down(mk);
        now[mk] = d;
        if (g_cfg.kMenu.mode == 0) {
            if (d != g_visible) { g_visible = d; ShowWindow(g_hwnd, d ? SW_SHOWNA : SW_HIDE); }
        } else if (d && !g_prevKey[mk]) {
            g_visible = !g_visible;
            ShowWindow(g_hwnd, g_visible ? SW_SHOWNA : SW_HIDE);
        }
    }
    memcpy(g_prevKey, now, sizeof(now));
}

void KeyName(unsigned vk, wchar_t* out, int n) {
    if (!vk) { wcscpy_s(out, n, L"—"); return; }
    switch (vk) {
    case VK_XBUTTON1: wcscpy_s(out, n, L"MOUSE4"); return;
    case VK_XBUTTON2: wcscpy_s(out, n, L"MOUSE5"); return;
    case VK_MBUTTON:  wcscpy_s(out, n, L"MOUSE3"); return;
    case VK_LBUTTON:  wcscpy_s(out, n, L"MOUSE1"); return;
    case VK_RBUTTON:  wcscpy_s(out, n, L"MOUSE2"); return;
    default: break;
    }
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    LONG lp = (LONG)(sc << 16);
    switch (vk) {
    case VK_INSERT: case VK_DELETE: case VK_HOME: case VK_END:
    case VK_PRIOR:  case VK_NEXT:   case VK_LEFT: case VK_RIGHT:
    case VK_UP:     case VK_DOWN:   case VK_DIVIDE: case VK_NUMLOCK:
        lp |= (1 << 24); break;
    default: break;
    }
    if (!GetKeyNameTextW(lp, out, n)) swprintf_s(out, n, L"VK%02X", vk);
    _wcsupr_s(out, n);
}

bool BindCapturing() { return g_capture != nullptr; }
void BindCaptureStart(Bind* b) { g_capture = b; }
void BindCaptureKey(unsigned vk) {
    if (!g_capture) return;
    if (vk == VK_ESCAPE) { g_capture = nullptr; return; }
    if (vk == VK_BACK)   { g_capture->vk = 0; g_capture = nullptr; return; }
    g_capture->vk = vk;
    g_capture = nullptr;
    memset(g_prevKey, 1, sizeof(g_prevKey));   // atama anındaki basış tetiklemesin
}

// ---------------------------------------------------------------- dosya --
namespace {
    constexpr unsigned kMagic = 0x58545256;   // "VRTX"
    constexpr unsigned kVer = 13;   // 13: Cfg.rdDist eklendi

    std::wstring Path(const wchar_t* name) {
        return std::wstring(L"configs\\") + name + L".vcfg";
    }
}

void CfgEnsureDir() { CreateDirectoryW(L"configs", nullptr); }

bool CfgSave(const wchar_t* name) {
    CfgEnsureDir();
    FILE* f = nullptr;
    if (_wfopen_s(&f, Path(name).c_str(), L"wb") != 0 || !f) return false;
    const unsigned hdr[3] = { kMagic, kVer, (unsigned)sizeof(Cfg) };
    fwrite(hdr, sizeof(hdr), 1, f);
    fwrite(&g_cfg, sizeof(Cfg), 1, f);
    fclose(f);
    return true;
}

bool CfgLoad(const wchar_t* name) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, Path(name).c_str(), L"rb") != 0 || !f) return false;
    unsigned hdr[3]{};
    bool ok = fread(hdr, sizeof(hdr), 1, f) == 1 &&
              hdr[0] == kMagic && hdr[1] == kVer && hdr[2] == sizeof(Cfg);
    if (ok) {
        Cfg tmp;
        ok = fread(&tmp, sizeof(Cfg), 1, f) == 1;
        if (ok) g_cfg = tmp;
    }
    fclose(f);
    return ok;
}

void CfgList(std::vector<std::wstring>& out) {
    out.clear();
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(L"configs\\*.vcfg", &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring s = fd.cFileName;
        const size_t dot = s.rfind(L'.');
        if (dot != std::wstring::npos) s.resize(dot);
        out.push_back(s);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

bool CfgDelete(const wchar_t* name) {
    return DeleteFileW(Path(name).c_str()) != 0;
}

// ------------------------------------------------------------ arkadaşlar --
// Liste küçük ama her karede her entity için sorgulanıyor, o yüzden arama
// vector'de değil set'te. Dosya formatı satır başına "netId ad".

namespace {
    std::vector<FriendEnt>   g_friendList;
    std::unordered_set<int>  g_friendIds;

    void FriendsReindex() {
        g_friendIds.clear();
        for (const auto& f : g_friendList) g_friendIds.insert(f.netId);
    }
}

const std::vector<FriendEnt>& Friends() { return g_friendList; }

bool IsFriend(int netId) {
    if (netId <= 0 || g_friendIds.empty()) return false;
    return g_friendIds.find(netId) != g_friendIds.end();
}

void FriendAdd(int netId, const wchar_t* name) {
    if (netId <= 0 || IsFriend(netId)) return;
    g_friendList.push_back({ netId, name ? name : L"" });
    g_friendIds.insert(netId);
    FriendsSave();
}

void FriendRemove(int netId) {
    for (size_t i = 0; i < g_friendList.size(); ++i) {
        if (g_friendList[i].netId != netId) continue;
        g_friendList.erase(g_friendList.begin() + i);
        break;
    }
    FriendsReindex();
    FriendsSave();
}

void FriendClear() {
    g_friendList.clear();
    g_friendIds.clear();
    FriendsSave();
}

void FriendsLoad() {
    g_friendList.clear();
    FILE* f = nullptr;
    if (_wfopen_s(&f, L"configs\\friends.txt", L"rt, ccs=UTF-8") != 0 || !f) {
        FriendsReindex();
        return;
    }
    wchar_t line[320];
    while (fgetws(line, 320, f)) {
        wchar_t* end = nullptr;
        const long id = wcstol(line, &end, 10);
        if (id <= 0 || !end) continue;
        while (*end == L' ' || *end == L'\t') ++end;
        std::wstring nm = end;
        while (!nm.empty() && (nm.back() == L'\n' || nm.back() == L'\r')) nm.pop_back();
        g_friendList.push_back({ (int)id, nm });
    }
    fclose(f);
    FriendsReindex();
}

void FriendsSave() {
    CfgEnsureDir();
    FILE* f = nullptr;
    if (_wfopen_s(&f, L"configs\\friends.txt", L"wt, ccs=UTF-8") != 0 || !f) return;
    for (const auto& fr : g_friendList) fwprintf(f, L"%d %s\n", fr.netId, fr.name.c_str());
    fclose(f);
}
