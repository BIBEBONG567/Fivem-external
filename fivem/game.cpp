#include "game.h"
#include <cmath>
#include <unordered_map>

namespace game {

const unsigned kBoneMask[B_COUNT] = {
    SKEL_Head, SKEL_Neck, SKEL_Spine3, SKEL_Pelvis,
    SKEL_L_UpperArm, SKEL_R_UpperArm, SKEL_L_Forearm, SKEL_R_Forearm,
    SKEL_L_Hand, SKEL_R_Hand, SKEL_L_Calf, SKEL_R_Calf, SKEL_L_Foot, SKEL_R_Foot
};

namespace {

const BuildOffsets* g_off = nullptr;
uintptr_t g_world = 0, g_replay = 0, g_viewport = 0, g_camera = 0, g_aimingAt = 0;
bool      g_ready = false;
int       g_score = 0;


// ped → (maske → kemik indeksi). Hash araması pahalı, bir kez yapılır.
std::unordered_map<uintptr_t, std::unordered_map<unsigned, unsigned>> g_boneCache;
// ped → önceki kafa konumu (tahmin için)
std::unordered_map<uintptr_t, Vec3> g_prevHead;

inline bool Plausible(uintptr_t p) { return p > 0x10000 && p < 0x7FFFFFFFFFFFull; }

Vec3 ReadVec(uintptr_t a) {
    float f[3]{};
    mem::ReadRaw(a, f, sizeof(f));
    return { f[0], f[1], f[2] };
}
float Dist(const Vec3& a, const Vec3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

// Bir build satırının pointer zinciri gerçekten okunuyor mu?
int Score(const BuildOffsets& b) {
    const uintptr_t base = mem::Base();
    int s = 0;

    const uintptr_t world = mem::Read<uintptr_t>(base + b.world);
    if (Plausible(world)) {
        ++s;
        const uintptr_t local = mem::Read<uintptr_t>(world + OFF_WORLD_LOCAL);
        if (Plausible(local)) {
            ++s;
            const Vec3 p = ReadVec(local + OFF_COORDS);
            if (std::isfinite(p.x) && std::isfinite(p.z) && fabsf(p.x) < 20000.f) s += 2;
        }
    }
    const uintptr_t vp = mem::Read<uintptr_t>(base + b.viewPort);
    if (Plausible(vp)) {
        ++s;
        float m[16]{};
        if (mem::ReadRaw(vp + OFF_VIEW_MTX, m, sizeof(m)) && std::isfinite(m[0]) && m[15] != 0.f) ++s;
    }
    const uintptr_t replay = mem::Read<uintptr_t>(base + b.replayInterface);
    if (Plausible(replay)) {
        ++s;
        const uintptr_t pi = mem::Read<uintptr_t>(replay + OFF_PED_IFACE);
        if (Plausible(pi)) {
            ++s;
            const uintptr_t list = mem::Read<uintptr_t>(pi + OFF_PED_LIST);
            if (Plausible(list)) ++s;
        }
    }
    return s;
}

// crSkeletonData üzerinden maske → kemik indeksi (referans projedeki hash tablosu)
bool BoneIndex(uintptr_t skelHolder, unsigned mask, unsigned& out) {
    const uintptr_t skel = mem::Read<uintptr_t>(skelHolder);
    if (!Plausible(skel)) return false;

    if (mem::Read<int16_t>(skel + 0x1A)) {
        const uint16_t mod = mem::Read<uint16_t>(skel + 0x18);
        if (!mod) return false;
        const int64_t table = mem::Read<int64_t>(skel + 0x10);
        if (!Plausible((uintptr_t)table)) return false;
        int guard = 0;
        for (int64_t it = mem::Read<int64_t>(table + 0x8 * (mask % mod)); ;
             it = mem::Read<int64_t>(it + 0x8)) {
            if (!it || (uint64_t)it >= 0xCCCCCCCCCCCCCCull || ++guard > 4) return false;
            if (mem::Read<unsigned>((uintptr_t)it) == mask) {
                out = mem::Read<unsigned>((uintptr_t)it + 0x4);
                return true;
            }
        }
    }
    if (mask < mem::Read<uint64_t>(skel + 0x5E)) { out = mask; return true; }
    return false;
}

// Kemik dünya konumu: global matris * yerel kemik ötelemesi
bool BonePos(uintptr_t skelHolder, unsigned boneId, Vec3& out) {
    float g[16]{}, b[16]{};
    const uintptr_t gm = mem::Read<uintptr_t>(skelHolder + 0x8);
    const uintptr_t bm = mem::Read<uintptr_t>(skelHolder + 0x18);
    if (!Plausible(gm) || !Plausible(bm)) return false;
    if (!mem::ReadRaw(gm, g, sizeof(g))) return false;
    if (!mem::ReadRaw(bm + ((uintptr_t)boneId << 6), b, sizeof(b))) return false;

    const float bx = b[12], by = b[13], bz = b[14];
    out.x = g[0] * bx + g[4] * by + g[8]  * bz + g[12];
    out.y = g[1] * bx + g[5] * by + g[9]  * bz + g[13];
    out.z = g[2] * bx + g[6] * by + g[10] * bz + g[14];
    return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z);
}

bool ReadBones(uintptr_t ped, Entity& e) {
    const uintptr_t frag = mem::Read<uintptr_t>(ped + g_off->fragInstNmGta);
    if (!Plausible(frag)) return false;
    const uintptr_t inner = mem::Read<uintptr_t>(frag + 0x68);
    if (!Plausible(inner)) return false;
    const uintptr_t skelHolder = mem::Read<uintptr_t>(inner + 0x178);
    if (!Plausible(skelHolder)) return false;

    auto& cache = g_boneCache[ped];
    bool any = false;
    for (int i = 0; i < B_COUNT; ++i) {
        unsigned idx = 0;
        auto it = cache.find(kBoneMask[i]);
        if (it != cache.end()) idx = it->second;
        else if (BoneIndex(skelHolder, kBoneMask[i], idx)) cache[kBoneMask[i]] = idx;
        else continue;
        if (BonePos(skelHolder, idx, e.bones[i])) { e.boneOk[i] = true; any = true; }
    }
    return any;
}

} // namespace

Resolved Info() {
    return { g_off ? g_off->build : 0, g_score, g_world, g_replay, g_viewport, g_camera, g_aimingAt };
}
bool Ready() { return g_ready && mem::Attached(); }
uintptr_t AimingAt() { return g_aimingAt ? mem::Read<uintptr_t>(g_aimingAt) : 0; }

void Shutdown() {
    g_off = nullptr;
    g_world = g_replay = g_viewport = g_camera = g_aimingAt = 0;
    g_ready = false;
    g_boneCache.clear();
    g_prevHead.clear();
    mem::Detach();
}

bool Init() {
    if (!mem::Attach()) return false;

    const BuildOffsets* best = nullptr;
    int bestScore = 0;

    // 1) Süreç adındaki build numarası kesin bilgi: FiveM_b3407_GTAProcess.exe
    const int named = mem::BuildFromName();
    if (named) {
        for (int i = 0; i < kBuildCount; ++i) {
            if (kBuilds[i].build != named) continue;
            best = &kBuilds[i];
            bestScore = Score(kBuilds[i]);
            break;
        }
    }
    // 2) Yoksa tabloyu tarayıp en iyi tutanı al
    if (!best) {
        for (int i = 0; i < kBuildCount; ++i) {
            const int s = Score(kBuilds[i]);
            if (s > bestScore) { bestScore = s; best = &kBuilds[i]; }
            if (s >= 8) break;
        }
    }
    g_score = bestScore;

    // Menüdeyken local ped ve ped havuzu boş olur; world + viewport tutuyorsa
    // adresleri kabul edip oyuna girilmesini bekleriz.
    if (!best || bestScore < 3) { g_ready = false; return false; }

    g_off = best;
    const uintptr_t base = mem::Base();
    g_world = base + best->world;
    g_replay = base + best->replayInterface;
    g_viewport = base + best->viewPort;
    g_camera = base + best->camera;
    g_aimingAt = base + best->playerAimingAt;
    g_ready = true;
    return true;
}

// Matris viewport'ta transpoze saklanıyor: x/y/w satırları 1,2,3.
// Oyunun view-projection matrisi bu build'de güvenilir yerde değil; projeksiyonu
// kamera tabanından kuruyoruz: cam+0x30'ta right/fwd/up/pos ortonormal duruyor.
bool W2S(const Snapshot& s, const Vec3& p, Vec2& out) {
    if (s.screenW <= 0 || s.screenH <= 0) return false;
    const float rx = p.x - s.cam[12], ry = p.y - s.cam[13], rz = p.z - s.cam[14];
    const float fz = rx * s.cam[4] + ry * s.cam[5] + rz * s.cam[6];
    if (fz < 0.15f) return false;
    const float rr = rx * s.cam[0] + ry * s.cam[1] + rz * s.cam[2];
    const float uu = rx * s.cam[8] + ry * s.cam[9] + rz * s.cam[10];

    const float tanY = tanf(s.fovY * 0.5f * 3.14159265f / 180.f);
    const float aspect = (float)s.screenW / (float)s.screenH;
    out.x = s.screenW * 0.5f * (1.f + (rr / fz) / (tanY * aspect));
    out.y = s.screenH * 0.5f * (1.f - (uu / fz) / tanY);
    return std::isfinite(out.x) && std::isfinite(out.y);
}

static uintptr_t WeaponTarget(uintptr_t ped) {
    if (!g_off || !Plausible(ped)) return 0;
    const uintptr_t wm = mem::Read<uintptr_t>(ped + g_off->weaponManager);
    if (!Plausible(wm)) return 0;
    const uintptr_t wobj = mem::Read<uintptr_t>(wm + 0x78);
    if (!Plausible(wobj)) return 0;
    const uintptr_t weapon = mem::Read<uintptr_t>(wobj + 0x320);
    if (!Plausible(weapon)) return 0;
    return weapon + 0x20;
}

bool AimPointReady(uintptr_t localPed) {
    return mem::CanWrite() && WeaponTarget(localPed) != 0;
}

bool SetAimPoint(uintptr_t localPed, const Vec3& p) {
    const uintptr_t addr = WeaponTarget(localPed);
    if (!addr) return false;
    const float v[3] = { p.x, p.y, p.z };
    return mem::WriteRaw(addr, v, sizeof(v));
}

bool RefreshCamera(Snapshot& s) {
    if (!g_ready) return false;
    const uintptr_t camObj = mem::Read<uintptr_t>(g_camera);
    if (!Plausible(camObj)) return false;
    if (!mem::ReadRaw(camObj + OFF_CAM_MATRIX, s.cam, sizeof(s.cam))) return false;
    const float lf = sqrtf(s.cam[4]*s.cam[4] + s.cam[5]*s.cam[5] + s.cam[6]*s.cam[6]);
    return lf > 0.9f && lf < 1.1f;
}

bool CameraForward(Vec3& out) {
    if (!g_camera) return false;
    const uintptr_t cam = mem::Read<uintptr_t>(g_camera);
    if (!Plausible(cam)) return false;
    float m[16]{};
    if (!mem::ReadRaw(cam + 0x60, m, sizeof(m))) return false;
    out = { m[8], m[9], m[10] };
    return std::isfinite(out.x);
}

uint32_t ArmorOffset() { return g_off ? g_off->armor : 0; }

uintptr_t BlipList() {
    if (!g_off) return 0;
    const uintptr_t a = mem::Base() + g_off->blipList;
    return Plausible(a) ? a : 0;
}

uintptr_t LocalWeaponInfo(uintptr_t ped) {
    if (!g_off || !Plausible(ped)) return 0;
    const uintptr_t wm = mem::Read<uintptr_t>(ped + g_off->weaponManager);
    if (!Plausible(wm)) return 0;
    const uintptr_t info = mem::Read<uintptr_t>(wm + OFF_WM_INFO);
    return Plausible(info) ? info : 0;
}

bool Tick(Snapshot& out, float maxDistance, bool wantBones, bool wantWeapon) {
    out.ents.clear();
    out.attached = mem::Attached() && mem::Alive();
    out.resolved = g_ready;
    out.build = g_off ? g_off->build : 0;

    if (!out.attached) { out.status = L"oyun bulunamadı"; return false; }
    if (!g_ready)      { out.status = L"build eşleşmedi"; return false; }

    if (HWND h = mem::Window()) {
        RECT r{};
        GetClientRect(h, &r);
        out.screenW = r.right - r.left;
        out.screenH = r.bottom - r.top;
    }
    if (out.screenW <= 0) {
        out.screenW = GetSystemMetrics(SM_CXSCREEN);
        out.screenH = GetSystemMetrics(SM_CYSCREEN);
    }

    const uintptr_t world = mem::Read<uintptr_t>(g_world);
    out.localPed = Plausible(world) ? mem::Read<uintptr_t>(world + OFF_WORLD_LOCAL) : 0;
    if (!Plausible(out.localPed)) { out.status = L"sunucuda değilsin (spawn bekleniyor)"; return false; }
    out.localPos = ReadVec(out.localPed + OFF_COORDS);
    out.localFwd = ReadVec(out.localPed + OFF_ENT_FWD);

    const uintptr_t camObj = mem::Read<uintptr_t>(g_camera);
    if (!Plausible(camObj) || !mem::ReadRaw(camObj + OFF_CAM_MATRIX, out.cam, sizeof(out.cam))) {
        out.status = L"kamera okunamadı";
        return false;
    }
    {   // taban ortonormal mi?
        const float lf = sqrtf(out.cam[4]*out.cam[4] + out.cam[5]*out.cam[5] + out.cam[6]*out.cam[6]);
        if (!(lf > 0.9f && lf < 1.1f)) { out.status = L"kamera matrisi geçersiz"; return false; }
    }
    out.fovY = mem::Read<float>(camObj + OFF_CAM_FOV);
    if (!(out.fovY > 20.f && out.fovY < 130.f)) out.fovY = 60.f;

    const uintptr_t replay = mem::Read<uintptr_t>(g_replay);
    const uintptr_t pedIface = Plausible(replay) ? mem::Read<uintptr_t>(replay + OFF_PED_IFACE) : 0;
    const uintptr_t pedList = Plausible(pedIface) ? mem::Read<uintptr_t>(pedIface + OFF_PED_LIST) : 0;
    if (!Plausible(pedList)) { out.status = L"ped havuzu yok"; return false; }

    // Havuz seyrek: bildirilen sayı küçük gelse de slotları tarıyoruz.
    int maxPeds = mem::Read<int>(pedIface + OFF_PED_MAX);
    if (maxPeds < 256 || maxPeds > 512) maxPeds = 256;

    out.ents.reserve(32);
    for (int i = 0; i < maxPeds; ++i) {
        const uintptr_t ped = mem::Read<uintptr_t>(pedList + (uintptr_t)i * OFF_PED_STRIDE);
        if (!Plausible(ped) || ped == out.localPed) continue;

        Entity e;
        e.ped = ped;
        e.pos = ReadVec(ped + OFF_COORDS);
        if (!std::isfinite(e.pos.x) || (e.pos.x == 0.f && e.pos.y == 0.f)) continue;

        e.distance = Dist(e.pos, out.localPos);
        if (maxDistance > 0.f && e.distance > maxDistance) continue;

        e.fwd = ReadVec(ped + OFF_ENT_FWD);

        // Silah hash'i: kapalıysa üç ek okuma yapmıyoruz, ped başına pahalı.
        if (wantWeapon) {
            const uintptr_t wm = mem::Read<uintptr_t>(ped + g_off->weaponManager);
            if (Plausible(wm)) {
                const uintptr_t info = mem::Read<uintptr_t>(wm + OFF_WM_INFO);
                if (Plausible(info)) e.weaponHash = mem::Read<unsigned>(info + OFF_WINFO_HASH);
            }
        }

        const uintptr_t pInfo = mem::Read<uintptr_t>(ped + g_off->playerInfo);
        e.isPlayer = Plausible(pInfo);
        if (e.isPlayer) e.netId = mem::Read<int>(pInfo + g_off->playerNetId);

        e.health = mem::Read<float>(ped + OFF_HEALTH);
        e.maxHealth = mem::Read<float>(ped + g_off->maxHealth);
        e.armor = mem::Read<float>(ped + g_off->armor);
        if (!(e.maxHealth > 1.f && e.maxHealth < 10000.f)) e.maxHealth = 200.f;
        if (!std::isfinite(e.health) || e.health < 0.f) e.health = 0.f;
        e.dead = e.health <= 0.f;
        e.visible = mem::Read<uint8_t>(ped + g_off->visibleFlag) != 0;

        // kamera arkasındaki pedler için kemik okuma: gereksiz ve pahalı
        bool inFront = true;
        {
            const float rx = e.pos.x - out.cam[12], ry = e.pos.y - out.cam[13], rz = e.pos.z - out.cam[14];
            inFront = (rx * out.cam[4] + ry * out.cam[5] + rz * out.cam[6]) > 0.15f;
        }
        if (wantBones && inFront) ReadBones(ped, e);

        auto pit = g_prevHead.find(ped);
        if (pit != g_prevHead.end()) { e.prevHead = pit->second; e.hasPrev = true; }
        if (e.boneOk[B_HEAD]) g_prevHead[ped] = e.bones[B_HEAD];

        out.ents.push_back(e);
    }

    if (g_boneCache.size() > 512) g_boneCache.clear();
    if (g_prevHead.size() > 512) g_prevHead.clear();

    out.status.clear();
    return true;
}

} // namespace game
