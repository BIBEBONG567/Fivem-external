#include "player.h"
#include "../config.h"
#include <cmath>

namespace player {
namespace {

// --------------------------------------------------------------- offsetler --
// Bilinenler builds.h'te. Aşağıdakiler build tablosunda yok; 0 bırakıldığında
// ilgili özellik sessizce hiçbir şey yapmıyor (yanlış adrese yazmaktansa).
//
// CPhysical hız vektörü. GTA5'te uzun süredir 0x320; kendi build'inde
// doğrulamak için: Cheat Engine'de local ped adresini al, +0x320'den üç float
// oku, koşarken değişiyorsa doğru.
constexpr uint32_t OFF_VELOCITY = 0x320;

// FILL: CWeaponInfo içindeki geri tepme / dağılma alanları. Bulma yöntemi:
// 1) Menüdeki Diag ekranından local ped adresini al.
// 2) ped + weaponManager(build tablosunda) → +0x20 = CWeaponInfo adresi.
// 3) Cheat Engine'de o adresten 0x400 bayt dump al, silahı değiştir, tekrar
//    dump al. Sabit kalan float bloğu CWeaponInfo'nun statik alanları.
// 4) Ateş ederken ekranı sarsan değeri bulmak için "unknown initial value →
//    float" taraması yap, tek atışta değişmeyen ama silah değişince değişen
//    0.0–2.0 aralığındaki floatlar aday.
// Bulunca buraya yaz, kod olduğu gibi çalışır.
constexpr uint32_t OFF_WI_RECOIL_SHAKE = 0;   // float, geri tepme sarsıntısı
constexpr uint32_t OFF_WI_RECOIL_ACC   = 0;   // float, geri tepme isabet kaybı
constexpr uint32_t OFF_WI_SPREAD       = 0;   // float, taban dağılma
constexpr uint32_t OFF_WI_DAMAGE       = 0;   // float, hasar
constexpr uint32_t OFF_WI_RATE         = 0;   // float, atışlar arası süre

// FILL: waypoint blip struct'ı. Blip listesinin kendisi build tablosunda
// (blipList) var ama kayıt düzeni yok. Bulma yöntemi: haritaya işaret koy,
// blipList'ten pointer'ları gez, her birinin +0x00..0x60 aralığını dump et,
// işareti kaldırıp tekrar dump al — kaybolan kayıt waypoint'tir; içindeki
// iki anlamlı float çifti x/y, 2 baytlık küçük sayı da sprite id'dir.
constexpr uint32_t OFF_BLIP_POS    = 0;   // float[3] veya float[2]
constexpr uint32_t OFF_BLIP_SPRITE = 0;   // uint16, waypoint = 8
constexpr uint32_t BLIP_WAYPOINT   = 8;
constexpr int      BLIP_MAX        = 1500;

// ------------------------------------------------------------------ durum --
Status    g_st;
bool      g_prevNoclip = false;
game::Vec3 g_ncPos{};
ULONGLONG g_ncLast = 0;

bool      g_tpPending = false;
game::Vec3 g_tpTarget{};
ULONGLONG g_tpAt = 0;

float     g_lastHealth = -1.f;

inline bool Down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

// Oyun önde mi? Menüye yazarken karakterin uçmaması için.
bool GameFocused() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == mem::Pid();
}

bool SaneCoord(const game::Vec3& p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
           fabsf(p.x) < 9000.f && fabsf(p.y) < 9000.f && p.z > -500.f && p.z < 3000.f;
}

void WriteCoords(uintptr_t ped, const game::Vec3& p) {
    const float f[3] = { p.x, p.y, p.z };
    mem::WriteRaw(ped + game::OFF_COORDS, f, sizeof(f));
}

// Noclip'te hızı sıfırlamazsak yerçekimi konumu her karede aşağı çekiyor ve
// yazdığımız değerle çakışıp titriyor.
void ZeroVelocity(uintptr_t ped) {
    const float z[3] = { 0.f, 0.f, 0.f };
    mem::WriteRaw(ped + OFF_VELOCITY, z, sizeof(z));
}

// --------------------------------------------------------------- can / zırh --
void Health(const game::Snapshot& s) {
    const uintptr_t ped = s.localPed;

    float hp = mem::Read<float>(ped + game::OFF_HEALTH);
    if (!std::isfinite(hp)) { g_lastHealth = -1.f; return; }

    // Tam god: her karede tavana yaz. En görünür olan bu.
    if (g_cfg.pGod) {
        const float target = g_cfg.pHealth ? g_cfg.pHealthVal : 200.f;
        if (hp < target) mem::Write<float>(ped + game::OFF_HEALTH, target);
        hp = target;
    }
    // Semi god: yalnızca eşiğin altına düşünce müdahale. Sürekli sabit can
    // yazmadığı için dışarıdan bakınca daha az sırıtıyor.
    else if (g_cfg.pSemiGod && hp > 0.f && hp < g_cfg.pMinHealth) {
        mem::Write<float>(ped + game::OFF_HEALTH, g_cfg.pMinHealth);
        hp = g_cfg.pMinHealth;
    }
    // Hasar emilimi: düşen canın bir kısmını geri ver.
    else if (g_cfg.pAbsorption && g_lastHealth > 0.f && hp > 0.f && hp < g_lastHealth) {
        const float back = (g_lastHealth - hp) * (g_cfg.pAbsorb / 100.f);
        if (back > 0.1f) { hp += back; mem::Write<float>(ped + game::OFF_HEALTH, hp); }
    }
    else if (g_cfg.pHealth) {
        if (fabsf(hp - g_cfg.pHealthVal) > 0.5f)
            mem::Write<float>(ped + game::OFF_HEALTH, g_cfg.pHealthVal);
        hp = g_cfg.pHealthVal;
    }
    g_lastHealth = hp;

    if (g_cfg.pArmor) {
        const uint32_t ao = game::ArmorOffset();
        if (ao) {
            const float cur = mem::Read<float>(ped + ao);
            if (std::isfinite(cur) && fabsf(cur - g_cfg.pArmorVal) > 0.5f)
                mem::Write<float>(ped + ao, g_cfg.pArmorVal);
        }
    }
}

// ------------------------------------------------------------------ noclip --
void Noclip(const game::Snapshot& s) {
    if (!g_cfg.pNoclip) {
        if (g_prevNoclip) { g_prevNoclip = false; g_st.noclipOn = false; }
        return;
    }
    if (!g_prevNoclip) {                 // yeni açıldı: bulunduğu yerden başla
        g_prevNoclip = true;
        g_ncPos = s.localPos;
        g_ncLast = GetTickCount64();
        g_st.noclipOn = true;
    }

    const ULONGLONG now = GetTickCount64();
    float dt = (float)(now - g_ncLast) / 1000.f;
    g_ncLast = now;
    if (dt <= 0.f || dt > 0.25f) dt = 0.016f;

    if (!GameFocused()) {                // menüdeyken tuşlar karaktere gitmesin
        WriteCoords(s.localPed, g_ncPos);
        ZeroVelocity(s.localPed);
        return;
    }

    // Kamera tabanı: right = cam[0..2], fwd = cam[4..6], up = cam[8..10].
    const float rx = s.cam[0], ry = s.cam[1], rz = s.cam[2];
    const float fx = s.cam[4], fy = s.cam[5], fz = s.cam[6];

    float mx = 0.f, my = 0.f, mz = 0.f;
    if (Down('W')) { mx += fx; my += fy; mz += fz; }
    if (Down('S')) { mx -= fx; my -= fy; mz -= fz; }
    if (Down('D')) { mx += rx; my += ry; mz += rz; }
    if (Down('A')) { mx -= rx; my -= ry; mz -= rz; }
    if (Down(VK_SPACE))   mz += 1.f;
    if (Down(VK_CONTROL)) mz -= 1.f;

    const float len = sqrtf(mx * mx + my * my + mz * mz);
    if (len > 0.0001f) {
        float sp = g_cfg.pNoclipSpeed;
        if (Down(VK_SHIFT)) sp *= 2.5f;
        const float k = sp * dt / len;
        g_ncPos.x += mx * k;
        g_ncPos.y += my * k;
        g_ncPos.z += mz * k;
    }

    if (!SaneCoord(g_ncPos)) { g_ncPos = s.localPos; return; }

    // Konumu her karede geri yaz + hızı sıfırla, yoksa yerçekimi aşağı çeker.
    WriteCoords(s.localPed, g_ncPos);
    ZeroVelocity(s.localPed);
}

// ---------------------------------------------------------------- teleport --
bool WaypointPos(game::Vec3& out) {
    if (!OFF_BLIP_POS || !OFF_BLIP_SPRITE) return false;
    const uintptr_t list = game::BlipList();
    if (!list) return false;

    for (int i = 0; i < BLIP_MAX; ++i) {
        const uintptr_t blip = mem::Read<uintptr_t>(list + (uintptr_t)i * 8);
        if (blip < 0x10000) continue;
        if (mem::Read<uint16_t>(blip + OFF_BLIP_SPRITE) != BLIP_WAYPOINT) continue;
        float p[3]{};
        if (!mem::ReadRaw(blip + OFF_BLIP_POS, p, sizeof(p))) continue;
        game::Vec3 v{ p[0], p[1], p[2] };
        if (!SaneCoord(v)) continue;
        out = v;
        return true;
    }
    return false;
}

void Teleport(const game::Snapshot& s) {
    if (!g_tpPending) return;
    g_tpPending = false;

    game::Vec3 t = g_tpTarget;
    t.z += g_cfg.tpHeight;
    if (!SaneCoord(t)) return;

    WriteCoords(s.localPed, t);
    ZeroVelocity(s.localPed);
    if (g_prevNoclip) g_ncPos = t;      // noclip açıksa referansı da taşı
    g_tpAt = GetTickCount64();
}

// ------------------------------------------------------------------ silah --
void Weapon(const game::Snapshot& s) {
    if (!g_cfg.wNoRecoil && !g_cfg.wNoSpread &&
        g_cfg.wDamageMul == 1.0f && g_cfg.wFireRate == 1.0f) return;

    const uintptr_t info = game::LocalWeaponInfo(s.localPed);
    if (!info) return;

    // Offsetler çözülmemişse hiçbir şey yazmıyoruz: yanlış adrese float
    // basmak oyunu anında düşürür.
    if (g_cfg.wNoRecoil && OFF_WI_RECOIL_SHAKE) {
        mem::Write<float>(info + OFF_WI_RECOIL_SHAKE, g_cfg.wRecoilMul);
        if (OFF_WI_RECOIL_ACC) mem::Write<float>(info + OFF_WI_RECOIL_ACC, g_cfg.wRecoilMul);
    }
    if (g_cfg.wNoSpread && OFF_WI_SPREAD)
        mem::Write<float>(info + OFF_WI_SPREAD, g_cfg.wSpreadMul);
    if (g_cfg.wDamageMul != 1.0f && OFF_WI_DAMAGE) {
        static float base = 0.f;
        if (base <= 0.f) base = mem::Read<float>(info + OFF_WI_DAMAGE);
        if (base > 0.f) mem::Write<float>(info + OFF_WI_DAMAGE, base * g_cfg.wDamageMul);
    }
    if (g_cfg.wFireRate != 1.0f && OFF_WI_RATE) {
        static float baseRate = 0.f;
        if (baseRate <= 0.f) baseRate = mem::Read<float>(info + OFF_WI_RATE);
        if (baseRate > 0.f) mem::Write<float>(info + OFF_WI_RATE, baseRate / g_cfg.wFireRate);
    }
}

} // namespace

void RequestTeleport(float x, float y, float z) {
    g_tpTarget = { x, y, z };
    g_tpPending = true;
}

void RequestWaypointTeleport() {
    game::Vec3 p{};
    g_st.waypointOk = WaypointPos(p);
    if (!g_st.waypointOk) {
        g_st.note = OFF_BLIP_POS ? L"waypoint bulunamadı" : L"blip offseti çözülmedi";
        return;
    }
    g_tpTarget = p;
    g_tpPending = true;
}

unsigned SinceTeleport() {
    if (!g_tpAt) return 0xFFFFFFFFu;
    return (unsigned)(GetTickCount64() - g_tpAt);
}

Status Info() { return g_st; }

void Tick(const game::Snapshot& s) {
    g_st.canWrite = mem::CanWrite();
    if (!s.resolved || !s.localPed) return;
    if (!g_st.canWrite) {
        g_st.note = L"yazma hakkı yok — yönetici olarak çalıştır";
        return;
    }
    g_st.note = L"";

    Health(s);
    Teleport(s);        // noclip'ten önce: hedefe taşı, sonra noclip oradan sürsün
    Noclip(s);
    Weapon(s);
}

} // namespace player
