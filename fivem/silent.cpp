#include "silent.h"
#include <cstring>

// ------------------------------------------------------------------ Silent aim
// Quantix yaklaşımı: her frame cave+jmp yaz, hedef yoksa hemen restore et.
// Kalıcı hook yok — sadece ateş anında aktif.

namespace silent {
namespace {

const uint8_t kOriginal[17] = {
    0xF3, 0x41, 0x0F, 0x10, 0x19,
    0xF3, 0x41, 0x0F, 0x10, 0x41, 0x04,
    0xF3, 0x41, 0x0F, 0x10, 0x51, 0x08
};
const uint8_t kZeroCave[33]{};

constexpr uintptr_t kCaveRva  = 0x34E;

bool       g_resolved = false;
uintptr_t  g_hookAddr = 0;       // HandleBullet absolute address
uintptr_t  g_caveAddr = 0;       // PE header cave absolute address
std::wstring g_status = L"kurulmadi";

uint32_t Rel32(uintptr_t from, uintptr_t to, int instrLen = 5) {
    return static_cast<uint32_t>(static_cast<intptr_t>(to - (from + instrLen)));
}

} // namespace

bool Resolved() { return g_resolved; }
const wchar_t* Status() { return g_status.c_str(); }

bool Resolve() {
    if (g_resolved) return true;
    if (!mem::CanWrite()) { g_status = L"yazma hakki yok"; return false; }

    const game::Resolved r = game::Info();
    if (!r.build) { g_status = L"build cozulmedi"; return false; }

    const game::BuildOffsets* b = nullptr;
    for (int i = 0; i < game::kBuildCount; ++i)
        if (game::kBuilds[i].build == r.build) { b = &game::kBuilds[i]; break; }
    if (!b || !b->handleBullet) { g_status = L"HandleBullet adresi yok"; return false; }

    g_hookAddr = mem::Base() + b->handleBullet;
    g_caveAddr = mem::Base() + kCaveRva;

    uint8_t cur[sizeof(kOriginal)]{};
    if (!mem::ReadRaw(g_hookAddr, cur, sizeof(cur))) { g_status = L"kod okunamadi"; return false; }
    if (std::memcmp(cur, kOriginal, sizeof(kOriginal)) != 0) {
        g_status = L"kod baytlari uyusmadi";
        g_hookAddr = 0;
        return false;
    }

    g_resolved = true;
    g_status = L"hazir";
    return true;
}

bool Apply(const game::Vec3& target) {
    if (!g_resolved) return false;

    union { float f; uint32_t i; } x{ target.x }, y{ target.y }, z{ target.z };

    // Cave: write target into [r9], execute original first insn, jmp back
    uint8_t cave[33] = {
        0x41, 0xC7, 0x01,
            static_cast<uint8_t>(x.i), static_cast<uint8_t>(x.i >> 8),
            static_cast<uint8_t>(x.i >> 16), static_cast<uint8_t>(x.i >> 24),
        0x41, 0xC7, 0x41, 0x04,
            static_cast<uint8_t>(y.i), static_cast<uint8_t>(y.i >> 8),
            static_cast<uint8_t>(y.i >> 16), static_cast<uint8_t>(y.i >> 24),
        0x41, 0xC7, 0x41, 0x08,
            static_cast<uint8_t>(z.i), static_cast<uint8_t>(z.i >> 8),
            static_cast<uint8_t>(z.i >> 16), static_cast<uint8_t>(z.i >> 24),
        0xF3, 0x41, 0x0F, 0x10, 0x19,              // movss xmm3, [r9]
        0xE9, 0x00, 0x00, 0x00, 0x00                // jmp HandleBullet+5
    };
    uint32_t back = Rel32(g_caveAddr + 28, g_hookAddr + 5);
    std::memcpy(cave + 29, &back, sizeof(back));

    // Write cave to PE header
    mem::WriteRaw(g_caveAddr, cave, sizeof(cave));

    // 5-byte jmp: HandleBullet -> cave
    uint8_t jmp[5] = { 0xE9, 0x00, 0x00, 0x00, 0x00 };
    uint32_t fwd = Rel32(g_hookAddr, g_caveAddr);
    std::memcpy(jmp + 1, &fwd, sizeof(fwd));
    mem::WriteRaw(g_hookAddr, jmp, sizeof(jmp));

    g_status = L"etkin";
    return true;
}

void Restore() {
    if (!g_resolved) return;
    mem::WriteRaw(g_hookAddr, kOriginal, sizeof(kOriginal));
    mem::WriteRaw(g_caveAddr, kZeroCave, sizeof(kZeroCave));
    g_status = L"hazir";
}

} // namespace silent

// ------------------------------------------------------------------ WaveShield bypass

namespace waveshield {
namespace {

constexpr const char* kPattern =
    "48 83 EC 28 E8 ? ? ? ? 48 85 C0 74 11 48 8B 80 B8 10 00 00";

static const uint8_t kBypass[] = {
    0xB8, 0x63, 0x92, 0x71, 0xA2,  // mov eax, 0xA2719263
    0xC3                            // ret
};

static const uint8_t kJmpTemplate[12] = {
    0x48, 0xB8, 0,0,0,0,0,0,0,0,
    0xFF, 0xE0
};

struct Fallback { int build; uint64_t rva; };
constexpr Fallback kFallbacks[] = {
    { 3570, 0x101A660 }, { 3407, 0x100F5A4 }, { 3323, 0x1003F80 },
    { 3258, 0xFF1B40  }, { 3095, 0xFCE6EC  }, { 2944, 0xFF716C  },
    { 2802, 0xFE2154  }, { 2699, 0xFF9D90  }, { 2612, 0xFF340C  },
    { 2545, 0xFF1B40  }, { 2372, 0xFE7DA4  }, { 2189, 0xFE2154  },
    { 2060, 0xFCE6EC  },
};
constexpr int kFallbackCount = (int)(sizeof(kFallbacks) / sizeof(kFallbacks[0]));
constexpr uint64_t kDefaultRva = 0x102D550;

constexpr uintptr_t kCaveRva = 0x600;

bool       g_active = false;
uintptr_t  g_target = 0;
uintptr_t  g_cave   = 0;
uint8_t    g_savedTarget[12]{};
uint8_t    g_savedCave[sizeof(kBypass)]{};
std::wstring g_status = L"kapali";

bool WsProtect(uintptr_t addr, size_t n, DWORD want, DWORD& old) {
    HANDLE h = OpenProcess(PROCESS_VM_OPERATION, FALSE, mem::Pid());
    if (!h) return false;
    const BOOL ok = VirtualProtectEx(h, reinterpret_cast<LPVOID>(addr), n, want, &old);
    CloseHandle(h);
    return ok != FALSE;
}

bool WsWrite(uintptr_t addr, const void* data, size_t n) {
    DWORD old = 0;
    if (!WsProtect(addr, n, PAGE_EXECUTE_READWRITE, old)) return false;
    const bool ok = mem::WriteRaw(addr, data, n);
    DWORD tmp = 0;
    WsProtect(addr, n, old, tmp);
    return ok;
}

} // anon

bool Active() { return g_active; }
const wchar_t* Status() { return g_status.c_str(); }

bool Install() {
    if (g_active) return true;
    if (!mem::CanWrite()) { g_status = L"yazma hakki yok"; return false; }

    const uintptr_t base = mem::Base();
    if (!base) { g_status = L"modul bulunamadi"; return false; }

    g_target = mem::Scan(kPattern);

    if (!g_target) {
        const int build = mem::BuildFromName();
        uint64_t rva = kDefaultRva;
        for (int i = 0; i < kFallbackCount; ++i)
            if (kFallbacks[i].build == build) { rva = kFallbacks[i].rva; break; }
        g_target = base + rva;
        uint8_t probe[4]{};
        if (!mem::ReadRaw(g_target, probe, sizeof(probe))) {
            g_status = L"weaponCheck okunamadi";
            g_target = 0;
            return false;
        }
    }

    if (!mem::ReadRaw(g_target, g_savedTarget, sizeof(g_savedTarget))) {
        g_status = L"orijinal baytlar okunamadi";
        g_target = 0;
        return false;
    }

    g_cave = base + kCaveRva;
    if (!mem::ReadRaw(g_cave, g_savedCave, sizeof(g_savedCave))) {
        g_status = L"cave okunamadi";
        g_target = 0;
        return false;
    }

    if (!WsWrite(g_cave, kBypass, sizeof(kBypass))) {
        g_status = L"bypass kodu yazilamadi";
        return false;
    }

    uint8_t jmp[12];
    std::memcpy(jmp, kJmpTemplate, sizeof(jmp));
    std::memcpy(jmp + 2, &g_cave, sizeof(uint64_t));

    if (!WsWrite(g_target, jmp, sizeof(jmp))) {
        WsWrite(g_cave, g_savedCave, sizeof(g_savedCave));
        g_status = L"jump yazilamadi";
        return false;
    }

    g_active = true;
    g_status = L"etkin";
    return true;
}

void Remove() {
    if (!g_active) return;
    WsWrite(g_target, g_savedTarget, sizeof(g_savedTarget));
    WsWrite(g_cave, g_savedCave, sizeof(g_savedCave));
    g_active = false;
    g_target = 0;
    g_cave = 0;
    g_status = L"kapali";
}

} // namespace waveshield
