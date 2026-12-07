// Radar: tepeden bakış, salt okunur. Snapshot'taki dünya konumlarını radar
// düzlemine çevirir; oyun belleğine hiçbir şey yazmaz.
//
// Eksen düzeni GTA'nın kendi düzeni: +X doğu, +Y kuzey, +Z yukarı. Ekranın
// Y'si aşağı baktığı için radar düzlemine geçerken ey'i ters çeviriyoruz.
#include "radar.h"
#include "../config.h"

namespace radar {
namespace {

constexpr float kPi     = 3.14159265f;
constexpr float kMargin = 22.f;         // radarın ekran kenarına uzaklığı

struct Frame {
    float cx, cy;       // radar merkezi (ekran px)
    float r;            // yarıçap / yarım kenar
    float ppm;          // piksel / metre
    float sin, cos;     // dünya → radar dönüşü
    bool  square;
    float a;            // genel opaklık
};

// Dünya deltasını radar düzlemine taşır. Kuzey kilitliyse dönüş yok,
// değilse karakterin baktığı yön yukarı gelir.
inline void ToRadar(const Frame& f, float dx, float dy, float& ex, float& ey) {
    ex = dx * f.cos - dy * f.sin;
    ey = dx * f.sin + dy * f.cos;
}

// Nokta radar yüzeyinin içinde mi, değilse kenara nasıl oturur.
// Dönen değer: çizilsin mi. clamped, kenara yapıştırıldıysa true olur.
bool Place(const Frame& f, float ex, float ey, float& px, float& py, bool& clamped) {
    clamped = false;
    if (f.square) {
        const float m = (fabsf(ex) > fabsf(ey)) ? fabsf(ex) : fabsf(ey);
        if (m > f.r) {
            if (!g_cfg.rdOffscreen) return false;
            const float k = f.r / m;
            ex *= k; ey *= k;
            clamped = true;
        }
    } else {
        const float d = sqrtf(ex * ex + ey * ey);
        if (d > f.r) {
            if (!g_cfg.rdOffscreen) return false;
            const float k = f.r / (d > 0.0001f ? d : 1.f);
            ex *= k; ey *= k;
            clamped = true;
        }
    }
    px = f.cx + ex;
    py = f.cy - ey;
    return true;
}

// Daire içinde yatay/dikey çizgi: kenarda kesilsin diye kiriş uzunluğu.
void ClippedLine(const Frame& f, float off, bool horizontal, const Col& c, float w) {
    float half;
    if (f.square) {
        if (fabsf(off) > f.r) return;
        half = f.r;
    } else {
        const float s = f.r * f.r - off * off;
        if (s <= 1.f) return;
        half = sqrtf(s);
    }
    if (horizontal) Line(f.cx - half, f.cy + off, f.cx + half, f.cy + off, c, w);
    else            Line(f.cx + off, f.cy - half, f.cx + off, f.cy + half, c, w);
}

void DrawShell(const Frame& f) {
    const Col bg   = Alpha(Hex(0x05060A), 0.68f * f.a);
    const Col edge = Alpha(C::white, 0.14f * f.a);
    const Col soft = Alpha(C::white, 0.055f * f.a);

    if (f.square) {
        const D2D1_RECT_F r = RXYWH(f.cx - f.r, f.cy - f.r, f.r * 2.f, f.r * 2.f);
        FillRR(r, 10.f, bg);
        StrokeRR(r, 10.f, edge, 1.2f);
    } else {
        Circle(f.cx, f.cy, f.r, bg);
        CircleStroke(f.cx, f.cy, f.r, edge, 1.2f);
    }

    if (g_cfg.rdRing) {
        // üçe bölünmüş menzil halkaları + en dıştakine metre etiketi
        for (int i = 1; i <= 2; ++i) {
            const float rr = f.r * (float)i / 3.f;
            if (f.square) StrokeRR(RXYWH(f.cx - rr, f.cy - rr, rr * 2.f, rr * 2.f), 8.f, soft, 1.f);
            else          CircleStroke(f.cx, f.cy, rr, soft, 1.f);
        }
        wchar_t lbl[24];
        swprintf_s(lbl, L"%.0fm", f.r / (f.ppm > 0.0001f ? f.ppm : 1.f));
        Txt(lbl, RXYWH(f.cx - 50.f, f.cy + f.r - 17.f, 100.f, 16.f), f11.Get(),
            Alpha(C::textLow, f.a), AL_C);
    }

    if (g_cfg.rdGrid) {
        ClippedLine(f, 0.f, true,  soft, 1.f);
        ClippedLine(f, 0.f, false, soft, 1.f);
        const float q = f.r * 0.5f;
        ClippedLine(f, -q, true,  Alpha(C::white, 0.03f * f.a), 1.f);
        ClippedLine(f,  q, true,  Alpha(C::white, 0.03f * f.a), 1.f);
        ClippedLine(f, -q, false, Alpha(C::white, 0.03f * f.a), 1.f);
        ClippedLine(f,  q, false, Alpha(C::white, 0.03f * f.a), 1.f);
    }

    // Kuzey işareti: kuzey kilitliyken sabit tepede, serbest modda döner.
    float nx, ny;
    ToRadar(f, 0.f, 1.f, nx, ny);
    const float nlen = f.r - 11.f;
    Txt(L"N", RXYWH(f.cx + nx * nlen - 10.f, f.cy - ny * nlen - 9.f, 20.f, 18.f),
        f11caps.Get(), Alpha(C::textMid, f.a), AL_C, 1.1f);
}

// Merkezdeki kendi işaretimiz. Aynı dönüşümden geçiyor: kuzey kilitliyken
// bakış yönüne döner, serbest modda radar döndüğü için hep yukarı bakar.
void DrawSelf(const Frame& f, const game::Vec3& fwd) {
    const float s = 7.f;
    float dx, dy;
    ToRadar(f, fwd.x, fwd.y, dx, dy);
    const float len = sqrtf(dx * dx + dy * dy);
    if (len > 0.0001f) { dx /= len; dy /= len; }
    else               { dx = 0.f;  dy = 1.f; }
    const float px = dx, py = -dy;              // ekran yönü
    const float qx = -py, qy = px;              // dik

    const Col c = Alpha(C::white, 0.95f * f.a);
    TriFill(f.cx + px * s * 1.5f,            f.cy + py * s * 1.5f,
            f.cx - px * s + qx * s * 0.75f,  f.cy - py * s + qy * s * 0.75f,
            f.cx - px * s - qx * s * 0.75f,  f.cy - py * s - qy * s * 0.75f, c);
}

// Yükseklik farkı göstergesi: hedef bizden belirgin yukarıdaysa yukarı,
// aşağıdaysa aşağı bakan küçük bir çentik.
void DrawHeight(float px, float py, float dz, float dot, const Col& c) {
    if (fabsf(dz) < 2.f) return;
    const float s = dot * 0.62f;
    const float oy = py - dot - s - 1.f;
    if (dz > 0.f) TriFill(px, oy - s, px - s, oy + s * 0.4f, px + s, oy + s * 0.4f, c);
    else          TriFill(px, oy + s, px - s, oy - s * 0.4f, px + s, oy - s * 0.4f, c);
}

struct Mark { bool on; Col col; };

Mark Classify(const game::Entity& e) {
    if (!e.isPlayer) return { g_cfg.rdNpc, g_cfg.rdNpcCol };
    if (IsFriend(e.netId)) return { g_cfg.rdTeam, g_cfg.rdTeamCol };
    return { g_cfg.rdEnemy, g_cfg.rdEnemyCol };
}

} // namespace

bool Wanted() {
    if (!g_cfg.rdEnable) return false;
    return g_cfg.rdEnemy || g_cfg.rdTeam || g_cfg.rdNpc;
}

float Range() {
    const float z = (g_cfg.rdZoom > 0.1f) ? g_cfg.rdZoom : 1.f;
    return g_cfg.rdDist / z;
}

void Draw(const game::Snapshot& s, int sw, int sh) {
    if (!Wanted() || sw <= 0 || sh <= 0) return;

    Frame f{};
    f.square = (g_cfg.rdShape == 1);
    f.r      = g_cfg.rdSize * 0.5f;
    f.a      = g_cfg.rdOpacity;
    if (f.r < 40.f || f.a <= 0.02f) return;

    const float range = Range();
    f.ppm = f.r / (range > 1.f ? range : 1.f);

    switch (g_cfg.rdPos) {                       // OPT_CORNER sırası
    case 1:  f.cx = sw - kMargin - f.r; f.cy = kMargin + f.r;      break;  // sağ üst
    case 2:  f.cx = kMargin + f.r;      f.cy = sh - kMargin - f.r; break;  // sol alt
    case 3:  f.cx = sw - kMargin - f.r; f.cy = sh - kMargin - f.r; break;  // sağ alt
    default: f.cx = kMargin + f.r;      f.cy = kMargin + f.r;      break;  // sol üst
    }

    // Serbest modda radar karakterin bakışıyla döner: yaw kadar geri çeviriyoruz.
    if (g_cfg.rdLockNorth) {
        f.sin = 0.f; f.cos = 1.f;
    } else {
        const float fx = s.localFwd.x, fy = s.localFwd.y;
        const float len = sqrtf(fx * fx + fy * fy);
        if (len < 0.0001f) { f.sin = 0.f; f.cos = 1.f; }
        else {
            const float yaw = atan2f(fx / len, fy / len);
            f.sin = sinf(yaw); f.cos = cosf(yaw);
        }
    }

    DrawShell(f);

    const float dot = g_cfg.rdDot;
    for (const auto& e : s.ents) {
        const Mark m = Classify(e);
        if (!m.on) continue;
        if (g_cfg.ignoreDead && e.dead) continue;
        if (e.distance > range && !g_cfg.rdOffscreen) continue;

        float ex, ey;
        ToRadar(f, e.pos.x - s.localPos.x, e.pos.y - s.localPos.y, ex, ey);
        ex *= f.ppm; ey *= f.ppm;

        float px, py;
        bool clamped = false;
        if (!Place(f, ex, ey, px, py, clamped)) continue;

        const Col c = Alpha(m.col, (clamped ? 0.55f : 1.f) * f.a);

        if (g_cfg.rdArrowDir && !clamped) {
            // Yön oku: entity matrisinin ileri vektörü, radar düzleminde.
            float ax, ay;
            ToRadar(f, e.fwd.x, e.fwd.y, ax, ay);
            const float al = sqrtf(ax * ax + ay * ay);
            if (al > 0.0001f) {
                ax /= al; ay /= al;
                const float hx = ax, hy = -ay;      // ekran yönü
                const float qx = -hy, qy = hx;
                TriFill(px + hx * dot * 1.45f,            py + hy * dot * 1.45f,
                        px - hx * dot * .8f + qx * dot * .8f, py - hy * dot * .8f + qy * dot * .8f,
                        px - hx * dot * .8f - qx * dot * .8f, py - hy * dot * .8f - qy * dot * .8f,
                        c);
            } else {
                Circle(px, py, dot, c);
            }
        } else if (clamped) {
            Circle(px, py, dot * 0.65f, c);         // kenara yapışan hedef sönük
        } else {
            Circle(px, py, dot, c);
            Circle(px, py, dot * 0.45f, Alpha(C::white, 0.5f * f.a));
        }

        if (g_cfg.rdHeight && !clamped)
            DrawHeight(px, py, e.pos.z - s.localPos.z, dot, c);
    }

    DrawSelf(f, s.localFwd);
}

} // namespace radar
