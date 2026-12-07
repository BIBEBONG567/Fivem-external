#include "process.h"
#include <tlhelp32.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")

namespace mem {
namespace {

HANDLE    g_proc = nullptr;
DWORD     g_pid = 0;
uintptr_t g_base = 0;
size_t    g_size = 0;
HWND      g_wnd = nullptr;

std::wstring g_name;
bool         g_canWrite = false;
DWORD        g_lastErr = 0;
int          g_cands = 0;

// FiveM her build için ayrı exe adı kullanıyor: FiveM_bXXXX_GTAProcess.exe.
// Sabit liste yerine kalıp eşlemesi.
bool NameMatches(const wchar_t* exe) {
    if (_wcsicmp(exe, L"GTA5.exe") == 0) return true;
    if (_wcsicmp(exe, L"GTA5_Enhanced.exe") == 0) return true;
    const size_t n = wcslen(exe);
    const wchar_t* tail = L"GTAProcess.exe";
    const size_t t = wcslen(tail);
    if (n <= t) return false;
    if (_wcsicmp(exe + n - t, tail) != 0) return false;
    return _wcsnicmp(exe, L"FiveM", 5) == 0 || _wcsnicmp(exe, L"RedM", 4) == 0;
}

struct WndSearch { DWORD pid; HWND hit; };

BOOL CALLBACK EnumWnd(HWND h, LPARAM lp) {
    auto* s = reinterpret_cast<WndSearch*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != s->pid || !IsWindowVisible(h)) return TRUE;
    RECT r{};
    GetClientRect(h, &r);
    if (r.right - r.left < 320 || r.bottom - r.top < 240) return TRUE;
    s->hit = h;
    return FALSE;
}

// En büyük bellek ayak izine sahip eşleşmeyi seç (oyun süreci, launcher değil).
DWORD FindPid(std::wstring& nameOut) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) { g_lastErr = GetLastError(); return 0; }
    PROCESSENTRY32W pe{ sizeof(pe) };
    DWORD best = 0;
    SIZE_T bestSize = 0;
    g_cands = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (!NameMatches(pe.szExeFile)) continue;
            ++g_cands;
            SIZE_T sz = 0;
            if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID)) {
                PROCESS_MEMORY_COUNTERS pmc{ sizeof(pmc) };
                if (GetProcessMemoryInfo(h, &pmc, sizeof(pmc))) sz = pmc.WorkingSetSize;
                CloseHandle(h);
            }
            if (sz >= bestSize) { bestSize = sz; best = pe.th32ProcessID; nameOut = pe.szExeFile; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return best;
}

// Modül listesi 64-bit hedefte TH32CS_SNAPMODULE32 ile gelmiyor, doğrudan al.
bool FindModule(DWORD pid, const wchar_t* exe, uintptr_t& base, size_t& size) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W me{ sizeof(me) };
    bool ok = false;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, exe) == 0) {
                base = reinterpret_cast<uintptr_t>(me.modBaseAddr);
                size = me.modBaseSize;
                ok = true;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return ok;
}

bool PatternMatch(const uint8_t* data, const uint8_t* pat, const char* mask, size_t n) {
    for (size_t i = 0; i < n; ++i)
        if (mask[i] == 'x' && data[i] != pat[i]) return false;
    return true;
}

// "48 8B ? ?" → bayt dizisi + maske
void ParsePattern(const char* text, std::vector<uint8_t>& bytes, std::string& mask) {
    bytes.clear();
    mask.clear();
    for (const char* p = text; *p;) {
        if (*p == ' ') { ++p; continue; }
        if (*p == '?') {
            bytes.push_back(0);
            mask.push_back('?');
            ++p;
            if (*p == '?') ++p;
        } else {
            bytes.push_back((uint8_t)strtoul(p, nullptr, 16));
            mask.push_back('x');
            p += 2;
        }
    }
}

} // namespace

bool Attached() { return g_proc != nullptr; }
uintptr_t Base() { return g_base; }
size_t Size() { return g_size; }
HWND Window() { return g_wnd; }
DWORD Pid() { return g_pid; }

void Detach() {
    if (g_proc) CloseHandle(g_proc);
    g_proc = nullptr;
    g_pid = 0;
    g_base = 0;
    g_size = 0;
    g_wnd = nullptr;
    g_canWrite = false;
}

bool Alive() {
    if (!g_proc) return false;
    DWORD code = 0;
    if (!GetExitCodeProcess(g_proc, &code) || code != STILL_ACTIVE) { Detach(); return false; }
    return true;
}

bool Attach(const wchar_t* exe) {
    Detach();
    g_name = exe;
    g_pid = FindPid(g_name);
    if (!g_pid) { g_lastErr = ERROR_FILE_NOT_FOUND; return false; }

    // Önce yazma haklı dene (magic bullet için gerekli), olmazsa salt okunur.
    g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION |
                         PROCESS_QUERY_INFORMATION, FALSE, g_pid);
    g_canWrite = g_proc != nullptr;
    if (!g_proc)
        g_proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, g_pid);
    if (!g_proc) { g_lastErr = GetLastError(); g_pid = 0; return false; }

    if (!FindModule(g_pid, g_name.c_str(), g_base, g_size)) {
        g_lastErr = GetLastError();
        Detach();
        return false;
    }
    g_lastErr = 0;

    WndSearch s{ g_pid, nullptr };
    EnumWindows(EnumWnd, reinterpret_cast<LPARAM>(&s));
    g_wnd = s.hit;
    return true;
}

bool Attach() { return Attach(L""); }

const wchar_t* ProcName() { return g_name.c_str(); }
DWORD LastError() { return g_lastErr; }
int Candidates() { return g_cands; }

int BuildFromName() {
    const size_t p = g_name.find(L"_b");
    if (p == std::wstring::npos) return 0;
    int v = 0;
    for (size_t i = p + 2; i < g_name.size() && iswdigit(g_name[i]); ++i)
        v = v * 10 + (g_name[i] - L'0');
    return (v >= 1000 && v <= 9999) ? v : 0;
}

bool ReadRaw(uintptr_t addr, void* out, size_t n) {
    if (!g_proc || !addr || addr < 0x10000) return false;
    SIZE_T got = 0;
    if (!ReadProcessMemory(g_proc, reinterpret_cast<LPCVOID>(addr), out, n, &got)) return false;
    return got == n;
}

uintptr_t Scan(const char* pattern) {
    if (!g_proc || !g_base || !g_size) return 0;

    std::vector<uint8_t> pat;
    std::string mask;
    ParsePattern(pattern, pat, mask);
    if (pat.empty()) return 0;

    const size_t chunk = 0x100000;              // 1 MB
    std::vector<uint8_t> buf(chunk + pat.size());

    uintptr_t addr = g_base;
    const uintptr_t end = g_base + g_size;
    while (addr < end) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQueryEx(g_proc, reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi))) break;

        const bool readable = (mbi.State == MEM_COMMIT) &&
                              !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
        const uintptr_t regionEnd = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;

        auto mn = [](uintptr_t a, uintptr_t b) { return a < b ? a : b; };
        if (readable) {
            for (uintptr_t p = addr; p < regionEnd && p < end;) {
                const size_t want = (size_t)mn(chunk + pat.size(), mn(regionEnd, end) - p);
                SIZE_T got = 0;
                if (ReadProcessMemory(g_proc, (LPCVOID)p, buf.data(), want, &got) && got >= pat.size()) {
                    const size_t last = got - pat.size();
                    for (size_t i = 0; i <= last; ++i)
                        if (PatternMatch(buf.data() + i, pat.data(), mask.c_str(), pat.size()))
                            return p + i;
                }
                if (want <= pat.size()) break;
                p += want - pat.size();
            }
        }
        addr = regionEnd;
    }
    return 0;
}

bool CanWrite() { return g_canWrite; }

bool WriteRaw(uintptr_t addr, const void* src, size_t n) {
    if (!g_proc || !g_canWrite || !addr || addr < 0x10000) return false;
    SIZE_T done = 0;
    if (!WriteProcessMemory(g_proc, reinterpret_cast<LPVOID>(addr), src, n, &done)) return false;
    return done == n;
}

uintptr_t Rip(uintptr_t at, int opOffset, int instrLen) {
    if (!at) return 0;
    const int32_t rel = Read<int32_t>(at + opOffset);
    if (!rel) return 0;
    return at + instrLen + rel;
}

} // namespace mem
