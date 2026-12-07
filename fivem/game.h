// GTA5 / FiveM okuma katmanı: build tablosu, ped havuzu, kemikler, W2S.
#pragma once
#include "process.h"
#include "builds.h"

namespace game {

struct Vec3 { float x = 0, y = 0, z = 0; };
struct Vec2 { float x = 0, y = 0; };

enum BoneId {
    B_HEAD, B_NECK, B_SPINE, B_PELVIS,
    B_UARM_L, B_UARM_R, B_FARM_L, B_FARM_R, B_HAND_L, B_HAND_R,
    B_CALF_L, B_CALF_R, B_FOOT_L, B_FOOT_R,
    B_COUNT
};
extern const unsigned kBoneMask[B_COUNT];

struct Entity {
    uintptr_t ped = 0;
    Vec3  pos;
    Vec3  fwd;                  // entity matrisinin ileri vektörü (radar yön oku)
    Vec3  bones[B_COUNT];
    Vec3  prevHead;
    bool  hasPrev = false;
    bool  boneOk[B_COUNT]{};
    float health = 0.f, maxHealth = 0.f, armor = 0.f;
    float distance = 0.f;
    bool  visible = false;
    bool  isPlayer = false;
    bool  dead = false;
    int   netId = 0;
    unsigned weaponHash = 0;    // 0 = okunmadı / çözülemedi
};

struct Snapshot {
    bool                attached = false;
    bool                resolved = false;
    int                 build = 0;
    uintptr_t           localPed = 0;
    Vec3                localPos;
    Vec3                localFwd;      // kendi karakterimizin bakış yönü
    float               cam[16]{};      // kamera tabanı: right/fwd/up/pos
    float               fovY = 60.f;
    int                 screenW = 0, screenH = 0;
    std::vector<Entity> ents;
    std::wstring        status;
};

bool  Init();                                   // süreci bulur + build çözer
void  Shutdown();
bool  Ready();
bool  Tick(Snapshot& out, float maxDistance, bool wantBones, bool wantWeapon = false);

struct Resolved {
    int       build = 0, score = 0;
    uintptr_t world = 0, replay = 0, viewport = 0, camera = 0, aimingAt = 0;
    bool ok() const { return world && replay && viewport; }
};
Resolved Info();

// Yazma tarafının (player.cpp) ihtiyaç duyduğu çözülmüş değerler.
uint32_t  ArmorOffset();                        // CPed → float zırh
uintptr_t BlipList();                           // çözülmüş blip listesi adresi
uintptr_t LocalWeaponInfo(uintptr_t ped);       // ped → CWeaponInfo, yoksa 0

// Kamera ileri yönü (aim için). Başarısızsa false.
bool CameraForward(Vec3& out);

// Nişan alınan ped (oyunun kendi "aiming at" global'ı, salt okunur).
uintptr_t AimingAt();

bool W2S(const Snapshot& s, const Vec3& p, Vec2& out);

// Sadece kamera matrisini tazeler (sıçrama döngüsünde ucuz geri besleme).
bool RefreshCamera(Snapshot& s);

// Magic bullet: merminin hedef noktasını silahın kendi alanına yazar.
// ped → WeaponManager → +0x78 → +0x320 (CWeapon) → +0x20 = hedef konum.
// Kod yaması yok, yalnızca veri yazımı.
bool SetAimPoint(uintptr_t localPed, const Vec3& p);
bool AimPointReady(uintptr_t localPed);

} // namespace game
