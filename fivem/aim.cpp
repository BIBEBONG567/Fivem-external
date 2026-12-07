#include "aim.h"
#include "../core.h"
#include "../config.h"
#include "../preview.h"
#include "silent.h"
#include <cmath>
#include <cstdlib>

namespace aim {
namespace {

Status    g_status;
float     g_remX = 0.f, g_remY = 0.f;
// Kilitli hedefin ekran konumu. Run() hesaplıyor, DrawFov() bir sonraki
// karede çiziyor — ikisi aynı overlay karesinde sırayla çağrılıyor.
float     g_lineX = 0.f, g_lineY = 0.f;
bool      g_lineOn = false;
ULONGLONG g_triggerSince = 0;
ULONGLONG g_lastShot = 0;

void MoveMouse(float dx, float dy) {
    g_remX += dx;
    g_remY += dy;
    const int ix = (int)g_remX;
    const int iy = (int)g_remY;
    g_remX -= ix;
    g_remY -= iy;
    if (!ix && !iy) return;

    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = ix;
    in.mi.dy = iy;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof(in));
}

void Click() {
    INPUT in[2]{};
    in[0].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].type = INPUT_MOUSE;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, in, sizeof(INPUT));
}

game::BoneId MapBone(int slot) {
    using namespace game;
    static const BoneId m[14] = {
        B_HEAD, B_NECK, B_SPINE, B_UARM_L, B_FARM_L, B_HAND_L,
        B_UARM_R, B_FARM_R, B_HAND_R, B_PELVIS,
        B_CALF_L, B_FOOT_L, B_CALF_R, B_FOOT_R
    };
    return m[(slot < 0 || slot > 13) ? 0 : slot];
}

// Dropdown'daki tek kemik (OPT_BONE: Head/Neck/Chest/Pelvis). Yan paneldeki
// 14'lü seçim boşsa buna düşüyoruz, yoksa aimbot hiç hedef bulamıyor.
game::BoneId PrimaryBone() {
    using namespace game;
    switch (g_cfg.aimBone) {
    case 1:  return B_NECK;
    case 2:  return B_SPINE;
    case 3:  return B_PELVIS;
    default: return B_HEAD;
    }
}

bool BestBone(const game::Entity& e, const game::Snapshot& s,
              float cx, float cy, game::Vec3& out, float& screenDist) {
    const int n = AimBoneCount();
    bool found = false;
    screenDist = 1e9f;

    if (n == 0) {
        const game::BoneId pb = PrimaryBone();
        if (e.boneOk[pb]) {
            game::Vec2 p{};
            if (game::W2S(s, e.bones[pb], p)) {
                const float dx = p.x - cx, dy = p.y - cy;
                screenDist = sqrtf(dx * dx + dy * dy);
                out = e.bones[pb];
                return true;
            }
        }
    }

    for (int i = 0; i < n; ++i) {
        const game::BoneId b = MapBone(AimBoneAt(i));
        if (!e.boneOk[b]) continue;
        game::Vec2 p{};
        if (!game::W2S(s, e.bones[b], p)) continue;
        const float dx = p.x - cx, dy = p.y - cy;
        const float d = sqrtf(dx * dx + dy * dy);
        if (d < screenDist) { screenDist = d; out = e.bones[b]; found = true; }
    }
    if (!found) {
        out = e.pos;
        out.z += 0.55f;
        game::Vec2 p{};
        if (!game::W2S(s, out, p)) return false;
        const float dx = p.x - cx, dy = p.y - cy;
        screenDist = sqrtf(dx * dx + dy * dy);
        found = true;
    }
    return found;
}

bool Filtered(const game::Entity& e, bool ignoreNpc, bool ignoreDead, bool ignoreInvis,
              bool ignoreFriend) {
    if (ignoreDead && e.dead) return true;
    if (ignoreNpc && !e.isPlayer) return true;
    if (ignoreInvis && !e.visible) return true;
    if (ignoreFriend && e.isPlayer && IsFriend(e.netId)) return true;
    return false;
}

// Yere serilmiş (knocked) hedef: hâlâ hayatta ama canı dibe vurmuş. Ayrı bir
// bayrak okumadan, maksimumun %15'i altını "serilmiş" sayıyoruz.
bool Knocked(const game::Entity& e) {
    if (e.dead || e.maxHealth <= 0.f) return false;
    return (e.health / e.maxHealth) < 0.15f;
}

bool Firing() { return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0; }

// Nişan tuşu basılı mı (sağ tık): scoped trigger ve lock-on-fire için.
bool Aiming() { return (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0; }

} // namespace

Status Info() { return g_status; }

void DrawFov(float sw, float sh) {
    const float cx = sw * .5f, cy = sh * .5f;
    if (g_cfg.aimFovCircle)
        CircleStroke(cx, cy, g_cfg.aimFov, Alpha(g_cfg.aimFovCol, g_cfg.aimEnable ? 0.85f : 0.4f),
                     g_cfg.aimEnable ? 1.6f : 1.2f);
    if (g_cfg.slFovCircle)
        CircleStroke(cx, cy, g_cfg.slFov, Alpha(g_cfg.aimFovCol, g_cfg.slEnable ? 0.6f : 0.25f), 1.1f);

    if (!g_lineOn) return;

    // Silent aim göstergesi kendi stilini seçiyor; normal aimbot çizgisi
    // her zaman merkezden.
    if (g_cfg.slEnable && g_cfg.slShowBone) {
        switch (g_cfg.slIndicator) {
        case 1:  Line(cx, sh, g_lineX, g_lineY, g_cfg.aimLineCol, 1.2f); break;  // alt orta
        case 2:  break;                                                          // sadece nokta
        default: Line(cx, cy, g_lineX, g_lineY, g_cfg.aimLineCol, 1.2f); break;
        }
        Circle(g_lineX, g_lineY, 3.2f, g_cfg.aimLineCol);
        return;
    }
    if (g_cfg.aimTargetLine) Line(cx, cy, g_lineX, g_lineY, g_cfg.aimLineCol, 1.2f);
}

void Run(const game::Snapshot& snap) {
    g_status = Status{};
    g_lineOn = false;
    if (!snap.resolved || snap.screenW <= 0) return;

    const float cx = snap.screenW * .5f, cy = snap.screenH * .5f;

    // ---------------------------------------------------------- triggerbot --
    if (g_cfg.trEnable && (!g_cfg.trScoped || Aiming())) {
        bool ok = false;
        const game::Entity* trTarget = nullptr;

        if (g_cfg.trTarget == 0 || g_cfg.trTarget == 1) {
            // Nearest / Lowest HP: nişan altındaki pedle sınırlı değil, FOV
            // içindeki adaylardan seçiyoruz.
            float bestKey = 1e9f;
            for (const auto& e : snap.ents) {
                if (e.distance > g_cfg.trDist) continue;
                if (Filtered(e, g_cfg.trIgnoreNpc, g_cfg.trIgnoreDead, g_cfg.trIgnoreInvis,
                             g_cfg.frIgnoreTrigger || g_cfg.trTeamCheck)) continue;
                game::Vec3 bone{};
                float d = 0.f;
                if (!BestBone(e, snap, cx, cy, bone, d)) continue;
                if (d > 12.f) continue;                 // nişangâhın üstünde olmalı
                const float key = (g_cfg.trTarget == 1)
                                ? (e.maxHealth > 0.f ? e.health / e.maxHealth : 1.f)
                                : e.distance;
                if (key < bestKey) { bestKey = key; trTarget = &e; }
            }
            ok = trTarget != nullptr;
        } else {
            // Crosshair: oyunun kendi "aiming at" global'ı, en güveniliri.
            const uintptr_t aimed = game::AimingAt();
            if (aimed) {
                for (const auto& e : snap.ents) {
                    if (e.ped != aimed) continue;
                    ok = !Filtered(e, g_cfg.trIgnoreNpc, g_cfg.trIgnoreDead, g_cfg.trIgnoreInvis,
                                   g_cfg.frIgnoreTrigger || g_cfg.trTeamCheck) &&
                         e.distance <= g_cfg.trDist;
                    break;
                }
            }
        }
        g_status.triggerArmed = ok;
        const ULONGLONG now = GetTickCount64();
        if (ok) {
            if (!g_triggerSince) g_triggerSince = now;
            const ULONGLONG wait = (ULONGLONG)g_cfg.trDelay;
            const ULONGLONG gap = (ULONGLONG)(1000.f / (g_cfg.trBurst > 0.f ? g_cfg.trBurst * 4.f : 4.f));
            if (now - g_triggerSince >= wait && now - g_lastShot >= gap) {
                Click();
                g_lastShot = now;
            }
        } else {
            g_triggerSince = 0;
        }
    } else {
        g_triggerSince = 0;     // scoped modda nişan bırakılınca gecikme sıfırlansın
    }

    // ------------------------------------------------------------- aimbot --
    const bool doSilent = g_cfg.slEnable;
    const bool doNormal = g_cfg.aimEnable;

    // WaveShield bypass: anticheat'ten once aktif olmali
    if (doSilent && g_cfg.slBypass && !waveshield::Active())
        waveshield::Install();
    if ((!doSilent || !g_cfg.slBypass) && waveshield::Active())
        waveshield::Remove();

    // Silent aim resolve (bir kez)
    if (doSilent && !silent::Resolved())
        silent::Resolve();

    if (!doNormal && !doSilent) return;

    const float fov = doNormal ? g_cfg.aimFov : g_cfg.slFov;
    const float maxDist = doNormal ? g_cfg.aimDist : g_cfg.slDist;
    const bool  ignoreNpc = doNormal ? g_cfg.aimIgnoreNpc : g_cfg.slIgnoreNpc;
    const bool  ignoreDead = doNormal ? g_cfg.aimIgnoreDead : g_cfg.slIgnoreDead;
    const bool  ignoreInvis = doNormal ? g_cfg.aimIgnoreInvis : g_cfg.slIgnoreInvis;
    const float miss = doNormal ? g_cfg.aimMiss : g_cfg.slMiss;

    const game::Entity* best = nullptr;
    game::Vec3 bestBone{};
    float bestDist = fov;

    const bool visOnly = doNormal ? g_cfg.aimVisible : g_cfg.slVisible;

    for (const auto& e : snap.ents) {
        if (e.distance > maxDist) continue;
        if (Filtered(e, ignoreNpc, ignoreDead, ignoreInvis, g_cfg.frIgnoreAim)) continue;
        if (visOnly && !e.visible) continue;
        if (doNormal && g_cfg.aimIgnoreKnocked && Knocked(e)) continue;

        game::Vec3 bone{};
        float d = 0.f;
        if (!BestBone(e, snap, cx, cy, bone, d)) continue;
        if (d < bestDist) { bestDist = d; best = &e; bestBone = bone; }
    }

    if (!best) {
        // Hedef yok: hook'u hemen geri al (quantix yaklaşımı)
        if (doSilent && silent::Resolved()) silent::Restore();
        return;
    }
    g_status.hasTarget = true;
    g_status.targetDist = best->distance;
    g_status.targetNetId = best->netId;

    // ---- silent aim: her frame yaz, hedef yoksa hemen restore (quantix) ----
    if (doSilent && silent::Resolved())
        g_status.magicOk = silent::Apply(bestBone);

    // Hedef çizgisi: kilitli hedefi göster, aimbot fareyi oynatmasa bile.
    if (g_cfg.aimTargetLine || (doSilent && g_cfg.slShowBone)) {
        game::Vec2 tp{};
        if (game::W2S(snap, bestBone, tp)) {
            g_lineX = tp.x; g_lineY = tp.y; g_lineOn = true;
        }
    }

    if (!doNormal) return;

    // Lock on fire: ateş etmedikçe fareye dokunma. Hedef seçimi yine çalışıyor,
    // yalnızca MoveMouse atlanıyor — çizgi ve silent aim etkilenmiyor.
    if (g_cfg.aimLockOnFire && !Firing()) return;

    // ---------------------------------------------------------- normal aimbot --
    game::Vec3 target = bestBone;
    if (best->hasPrev && best->boneOk[game::B_HEAD]) {
        const float k = 20.f;
        target.x += (best->bones[game::B_HEAD].x - best->prevHead.x) * k * 0.05f;
        target.y += (best->bones[game::B_HEAD].y - best->prevHead.y) * k * 0.05f;
        target.z += (best->bones[game::B_HEAD].z - best->prevHead.z) * k * 0.05f;
    }
    game::Vec2 s{};
    if (!game::W2S(snap, target, s)) return;

    float dx = s.x - cx, dy = s.y - cy;

    if (miss > 0.f && (rand() % 100) < (int)miss) {
        dx += (float)((rand() % 60) - 30);
        dy += (float)((rand() % 60) - 30);
    }

    const float sm = g_cfg.aimSmooth < 1.f ? 1.f : g_cfg.aimSmooth;
    const float sens = (g_cfg.aimSens > 0.01f) ? g_cfg.aimSens : 0.35f;
    float mx = dx * sens / sm;
    float my = dy * sens / sm;

    const float cap = (g_cfg.aimMaxStep > 1.f) ? g_cfg.aimMaxStep : 55.f;
    const float len = sqrtf(mx * mx + my * my);
    if (len > cap) { mx = mx / len * cap; my = my / len * cap; }

    if (fabsf(dx) < 2.f) mx = 0.f;
    if (fabsf(dy) < 2.f) my = 0.f;

    MoveMouse(mx, my);
}

} // namespace aim
