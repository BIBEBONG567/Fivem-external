#include "preview.h"
#include "config.h"

namespace {

struct Slot { D2D1_RECT_F r; bool bar; };

// sürükleme durumu: -1 yok, 0..4 öğe
int   g_drag = -1;
float g_dragDX = 0.f, g_dragDY = 0.f;
float g_dragX = 0.f, g_dragY = 0.f;

struct Item {
    const wchar_t* label;
    bool*  enabled;
    int*   slot;
    Col*   color;
    bool   isBar;
};

float Clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }

// Karakterin en/boy oranı: görsel varsa ondan, yoksa vektör figürden.
float FigureRatio() {
    if (ID2D1Bitmap* b = LoadImage(L"esp_char.png")) {
        const D2D1_SIZE_F s = b->GetSize();
        if (s.height > 0.f) return s.width / s.height;
    }
    return 0.44f;
}

// Manken: assets\esp_char.png varsa onu çiz, yoksa vektör figür.
void Silhouette(float cx, float top, float cw, float ch) {
    if (ID2D1Bitmap* bmp = LoadImage(L"esp_char.png")) {
        const D2D1_SIZE_F s = bmp->GetSize();
        const float w = ch * (s.width / s.height);
        g_dc->DrawBitmap(bmp, RXYWH(cx - w * .5f, top, w, ch), 1.0f,
                         D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        (void)cw;
        return;
    }
    const float u = ch / 306.f;
    auto P = [&](float ox, float oy) { return D2D1::Point2F(cx + ox * u, top + oy * u); };
    const Col body = Alpha(Hex(0x9BA3B4), 0.58f);
    const Col deep = Alpha(Hex(0x767E8E), 0.55f);

    auto limb = [&](float x1, float y1, float x2, float y2, float thick, const Col& c) {
        const D2D1_POINT_2F a = P(x1, y1), b = P(x2, y2);
        ComPtr<ID2D1StrokeStyle> ss;
        D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties();
        sp.startCap = sp.endCap = D2D1_CAP_STYLE_ROUND;
        sp.lineJoin = D2D1_LINE_JOIN_ROUND;
        g_d2dFactory->CreateStrokeStyle(sp, nullptr, 0, &ss);
        g_brush->SetColor(D2(c));
        g_dc->DrawLine(a, b, g_brush.Get(), thick * u, ss.Get());
    };

    // bacaklar (arkada kalsın)
    limb(-14, 150, -17, 222, 26.f, deep);
    limb(-17, 222, -19, 292, 21.f, deep);
    limb(14, 150, 17, 222, 26.f, deep);
    limb(17, 222, 19, 292, 21.f, deep);
    limb(-20, 296, -19, 300, 26.f, deep);     // ayaklar
    limb(20, 296, 19, 300, 26.f, deep);

    // kollar
    limb(-32, 62, -45, 118, 20.f, deep);
    limb(-45, 118, -50, 166, 16.f, deep);
    limb(32, 62, 45, 118, 20.f, deep);
    limb(45, 118, 50, 166, 16.f, deep);

    // gövde
    {
        ComPtr<ID2D1PathGeometry> g;
        g_d2dFactory->CreatePathGeometry(&g);
        ComPtr<ID2D1GeometrySink> s;
        g->Open(&s);
        s->BeginFigure(P(-34, 62), D2D1_FIGURE_BEGIN_FILLED);
        s->AddLine(P(34, 62));
        s->AddLine(P(29, 118));
        s->AddLine(P(31, 158));
        s->AddLine(P(-31, 158));
        s->AddLine(P(-29, 118));
        s->EndFigure(D2D1_FIGURE_END_CLOSED);
        s->Close();
        g_brush->SetColor(D2(body));
        g_dc->FillGeometry(g.Get(), g_brush.Get());
    }
    limb(-28, 60, 28, 60, 26.f, body);        // omuzlar
    limb(-26, 150, 26, 150, 30.f, deep);      // kalça

    // boyun + kafa
    limb(0, 40, 0, 54, 15.f, deep);
    {
        const D2D1_POINT_2F h = P(0, 22);
        g_brush->SetColor(D2(body));
        g_dc->FillEllipse(D2D1::Ellipse(h, 17.f * u, 21.f * u), g_brush.Get());
    }
    (void)cw;
}

void Skeleton(float cx, float top, float ch, const Col& c) {
    const float u = ch / 306.f;
    auto P = [&](float ox, float oy) { return D2D1::Point2F(cx + ox * u, top + oy * u); };
    const D2D1_POINT_2F j[] = {
        P(0, 27), P(0, 51), P(0, 91), P(0, 154),
        P(-33, 73), P(33, 73), P(-59, 103), P(59, 103), P(-94, 130), P(94, 130),
        P(-18, 224), P(20, 224), P(-22, 286), P(22, 286)
    };
    const int b[][2] = { {0,1},{1,2},{2,3},{1,4},{4,6},{6,8},{1,5},{5,7},{7,9},
                         {3,10},{10,12},{3,11},{11,13} };
    for (auto& e : b)
        Line(j[e[0]].x, j[e[0]].y, j[e[1]].x, j[e[1]].y, Alpha(c, 0.8f), 1.4f);
    for (auto& p : j) Circle(p.x, p.y, 2.2f, c);
}

} // namespace

// ------------------------------------------------------------- yan panel --
namespace {

void PanelFrame(float w, float h, const wchar_t* title, const wchar_t* hint) {
    FillRR(RXYWH(0, 0, w, h), 18.f, C::menu);
    StrokeRR(RXYWH(0, 0, w, h), 18.f, C::lineHard);

    D2D1_RECT_F head = RXYWH(12.f, 12.f, w - 24.f, 40.f);
    FillRR(head, 10.f, C::card);
    StrokeRR(head, 10.f, C::lineSoft);
    Txt(title, RXYWH(26.f, 12.f, w - 120.f, 40.f), f11caps.Get(), C::textMid, AL_L, 1.1f);
    Fill(RXYWH(14.f, 24.f, 3.f, 16.f), C::accent);
    if (hint)
        Txt(hint, RXYWH(12.f, 58.f, w - 24.f, 14.f), f11.Get(), C::textLow, AL_L, 1.1f);
}

// 14 kemik noktası (seçici ve iskelet aynı yerleşimi kullanıyor)
struct BonePt { float x, y; };
void BoneLayout(float cx, float top, float ch, BonePt out[14]) {
    const float u = ch / 306.f;
    auto P = [&](float ox, float oy) { return BonePt{ cx + ox * u, top + oy * u }; };
    out[0]  = P(0, 27);     // head
    out[1]  = P(0, 51);     // neck
    out[2]  = P(0, 91);     // chest
    out[3]  = P(-33, 73);   // L shoulder
    out[4]  = P(-59, 103);  // L elbow
    out[5]  = P(-94, 130);  // L hand
    out[6]  = P(33, 73);    // R shoulder
    out[7]  = P(59, 103);   // R elbow
    out[8]  = P(94, 130);   // R hand
    out[9]  = P(0, 154);    // pelvis
    out[10] = P(-18, 224);  // L knee
    out[11] = P(-22, 286);  // L foot
    out[12] = P(20, 224);   // R knee
    out[13] = P(22, 286);   // R foot
}
const int kBoneLinks[][2] = {
    {0,1},{1,2},{1,3},{3,4},{4,5},{1,6},{6,7},{7,8},
    {2,9},{9,10},{10,11},{9,12},{12,13}
};

} // namespace

int AimBoneCount() {
    int n = 0;
    for (bool b : g_cfg.aimBones) if (b) ++n;
    return n;
}
int AimBoneAt(int i) {
    int n = 0;
    for (int k = 0; k < 14; ++k)
        if (g_cfg.aimBones[k] && n++ == i) return k;
    return 0;
}

void PanelEsp(float w, float h) {
    static const wchar_t* PRESETS[] = { L"Full", L"Minimal", L"Box only" };
    PanelFrame(w, h, L"ESP PRESET", L"DRAG TO MOVE");

    D2D1_RECT_F pr = RXYWH(w - 112.f, 20.f, 96.f, 24.f);
    if (Hit(pr) && g_in.Clicked()) {
        g_cfg.espPreset = (g_cfg.espPreset + 1) % 3;
        if (g_cfg.espPreset == 1) { g_cfg.skeleton = true; g_cfg.box = false; }
        if (g_cfg.espPreset == 2) { g_cfg.skeleton = false; g_cfg.box = true; }
        if (g_cfg.espPreset == 0) { g_cfg.skeleton = true; g_cfg.box = true; }
    }
    Txt(PRESETS[g_cfg.espPreset], RXYWH(pr.left, pr.top, pr.right - pr.left - 16.f, 24.f),
        f12.Get(), C::textHi, AL_R);
    Icon(IC_CHEVRON, pr.right - 14.f, pr.top + 5.f, 14.f, C::textLow, 2.f);

    EspPreview(12.f, 78.f, w - 24.f, h - 92.f);
}

void PanelBones(float w, float h) {
    PanelFrame(w, h, L"BONE SELECTOR", L"KEMİĞE TIKLA");

    const float stageY = 78.f;
    const float stageH = h - 92.f;
    D2D1_RECT_F st = RXYWH(12.f, stageY, w - 24.f, stageH);
    FillRR(st, 14.f, C::page);
    StrokeRR(st, 14.f, C::lineSoft);

    const float ratio = FigureRatio();
    float charH = stageH * 0.80f;
    const float maxW = (w - 56.f);                 // eller panele sığsın
    if (charH * ratio > maxW) charH = maxW / ratio;
    const float cx = w * .5f;
    const float top = stageY + (stageH - charH) * 0.45f;

    Silhouette(cx, top, charH * FigureRatio(), charH);

    BonePt pts[14];
    BoneLayout(cx, top, charH, pts);

    for (auto& l : kBoneLinks) {
        const bool on = g_cfg.aimBones[l[0]] && g_cfg.aimBones[l[1]];
        Line(pts[l[0]].x, pts[l[0]].y, pts[l[1]].x, pts[l[1]].y,
             Alpha(on ? C::accent : C::textLow, on ? 0.8f : 0.3f), 1.3f);
    }
    for (int i = 0; i < 14; ++i) {
        const D2D1_RECT_F hit = RXYWH(pts[i].x - 9.f, pts[i].y - 9.f, 18.f, 18.f);
        const bool hot = Hit(hit);
        if (hot && g_in.Clicked()) g_cfg.aimBones[i] = !g_cfg.aimBones[i];

        float& a = Anim(&g_cfg.aimBones[i]);
        Approach(a, g_cfg.aimBones[i] ? 1.f : 0.f, 16.f);

        if (hot) Circle(pts[i].x, pts[i].y, 10.f, Alpha(C::white, 0.08f));
        Circle(pts[i].x, pts[i].y, 7.f + 1.5f * a, Alpha(C::accent, 0.18f * a));
        Circle(pts[i].x, pts[i].y, 4.5f, Mix(C::page, C::accent, a));
        CircleStroke(pts[i].x, pts[i].y, 4.5f,
                     Mix(hot ? C::textMid : C::textLow, C::accent, a), 1.6f);
    }

    wchar_t b[48];
    swprintf_s(b, L"%d kemik seçili", AimBoneCount());
    Txt(b, RXYWH(12.f, h - 30.f, w - 24.f, 18.f), f12.Get(),
        AimBoneCount() ? C::accent : C::red, AL_C);
}

int BarSlotSide(int slot) {
    switch (slot) {
    case BS_L0: case BS_L1: return 0;
    case BS_R0: case BS_R1: return 1;
    default: return 3;
    }
}

void EspPreview(float x, float y, float w, float h) {
    FillRR(RXYWH(x, y, w, h), 14.f, C::page);
    StrokeRR(RXYWH(x, y, w, h), 14.f, C::lineSoft);

    // ızgara zemin
    g_dc->PushAxisAlignedClip(RXYWH(x + 1.f, y + 1.f, w - 2.f, h - 2.f),
                              D2D1_ANTIALIAS_MODE_ALIASED);
    for (float gx = x + 26.f; gx < x + w; gx += 26.f)
        Fill(RXYWH(gx, y, 1.f, h), Alpha(C::accent, 0.035f));
    for (float gy = y + 26.f; gy < y + h; gy += 26.f)
        Fill(RXYWH(x, gy, w, 1.f), Alpha(C::accent, 0.035f));

    const float charH = h * 0.70f;
    const float charW = charH * FigureRatio() * 0.62f;
    const float cx = x + w * 0.5f;
    const float top = y + h * 0.13f;
    const float left = cx - charW * .5f, right = cx + charW * .5f;
    const float bottom = top + charH;

    Silhouette(cx, top, charW, charH);
    if (g_cfg.skeleton) Skeleton(cx, top, charH, g_cfg.skelCol);

    // kutu
    if (g_cfg.box) {
        const float bx = left - 6.f, bw = charW + 12.f;
        switch (g_cfg.boxType) {
        case 1: {
            const float k = bw * .3f, k2 = charH * .2f;
            Line(bx, top, bx + k, top, g_cfg.boxCol, 1.4f);
            Line(bx, top, bx, top + k2, g_cfg.boxCol, 1.4f);
            Line(bx + bw, top, bx + bw - k, top, g_cfg.boxCol, 1.4f);
            Line(bx + bw, top, bx + bw, top + k2, g_cfg.boxCol, 1.4f);
            Line(bx, bottom, bx + k, bottom, g_cfg.boxCol, 1.4f);
            Line(bx, bottom, bx, bottom - k2, g_cfg.boxCol, 1.4f);
            Line(bx + bw, bottom, bx + bw - k, bottom, g_cfg.boxCol, 1.4f);
            Line(bx + bw, bottom, bx + bw, bottom - k2, g_cfg.boxCol, 1.4f);
        } break;
        case 2:
            Line(bx, bottom, bx + bw, bottom, g_cfg.boxCol, 1.6f);
            break;
        default:
            StrokeRR(RXYWH(bx, top, bw, charH), 1.f, g_cfg.boxCol, 1.3f);
            break;
        }
    }
    if (g_cfg.headCircle)
        CircleStroke(cx, top + charH * 0.06f, charW * 0.26f, g_cfg.headCol, 1.4f);
    if (g_cfg.snaplines) {
        float sy = y + h;
        if (g_cfg.snapPos == 0) sy = y;
        else if (g_cfg.snapPos == 1) sy = y + h * .5f;
        Line(x + w * .5f, sy, cx, bottom, Alpha(g_cfg.snapCol, 0.75f), 1.2f);
    }

    // ---------------------------------------------------------- yuvalar --
    const float bw6 = 6.f;
    Slot slots[BS_COUNT + TS_COUNT];
    slots[BS_L0] = { RXYWH(left - 12.f, top, bw6, charH), true };
    slots[BS_L1] = { RXYWH(left - 22.f, top, bw6, charH), true };
    slots[BS_R0] = { RXYWH(right + 6.f, top, bw6, charH), true };
    slots[BS_R1] = { RXYWH(right + 16.f, top, bw6, charH), true };
    slots[BS_B0] = { RXYWH(left, bottom + 8.f, charW, bw6), true };
    slots[BS_B1] = { RXYWH(left, bottom + 18.f, charW, bw6), true };
    slots[BS_COUNT + TS_T0] = { RXYWH(left - 30.f, top - 22.f, charW + 60.f, 16.f), false };
    slots[BS_COUNT + TS_T1] = { RXYWH(left - 30.f, top - 40.f, charW + 60.f, 16.f), false };
    slots[BS_COUNT + TS_B0] = { RXYWH(left - 30.f, bottom + 30.f, charW + 60.f, 16.f), false };
    slots[BS_COUNT + TS_B1] = { RXYWH(left - 30.f, bottom + 48.f, charW + 60.f, 16.f), false };

    Item items[] = {
        { L"health",   &g_cfg.hpBar,    &g_cfg.hpSlot,     &g_cfg.hpCol,    true  },
        { L"armor",    &g_cfg.armorBar, &g_cfg.armorSlot,  &g_cfg.armorCol, true  },
        { L"Pløyer",   &g_cfg.name,     &g_cfg.nameSlot,   &g_cfg.nameCol,  false },
        { L"[42m]",    &g_cfg.distance, &g_cfg.distSlot,   &g_cfg.distCol,  false },
        { L"CARBINE",  &g_cfg.weapon,   &g_cfg.weaponSlot, &g_cfg.wepCol,   false },
    };
    const int kItems = (int)(sizeof(items) / sizeof(items[0]));

    // boş yuvaları göster (sürüklerken)
    if (g_drag >= 0) {
        const bool wantBar = items[g_drag].isBar;
        for (int s = 0; s < BS_COUNT + TS_COUNT; ++s) {
            if (slots[s].bar != wantBar) continue;
            StrokeRR(slots[s].r, 3.f, Alpha(C::accent, 0.35f), 1.f);
        }
    }

    // ------------------------------------------------------------ öğeler --
    for (int i = 0; i < kItems; ++i) {
        if (!*items[i].enabled) continue;
        const int si = items[i].isBar ? *items[i].slot
                                      : BS_COUNT + (*items[i].slot % TS_COUNT);
        D2D1_RECT_F r = slots[si < 0 ? 0 : si].r;

        const bool dragging = (g_drag == i);
        if (dragging) {
            const float rw = r.right - r.left, rh = r.bottom - r.top;
            r = RXYWH(g_dragX, g_dragY, rw, rh);
        }

        if (items[i].isBar) {
            const float t = (i == 0) ? 0.78f : 0.55f;
            const bool vertical = (r.bottom - r.top) > (r.right - r.left);
            FillRR(r, 3.f, Alpha(C::page, 0.85f));
            StrokeRR(r, 3.f, Alpha(C::white, 0.12f));
            if (vertical) {
                const float hh = (r.bottom - r.top) * t;
                FillRR(RXYWH(r.left, r.bottom - hh, r.right - r.left, hh), 3.f, *items[i].color);
            } else {
                FillRR(RXYWH(r.left, r.top, (r.right - r.left) * t, r.bottom - r.top), 3.f,
                       *items[i].color);
            }
        } else {
            Txt(items[i].label, r, f12.Get(), *items[i].color, AL_C);
        }

        // sürükleme yakalama
        D2D1_RECT_F grab = RXYWH(r.left - 4.f, r.top - 4.f,
                                 (r.right - r.left) + 8.f, (r.bottom - r.top) + 8.f);
        if (g_drag < 0 && Hit(grab) && g_in.Clicked()) {
            g_drag = i;
            g_dragDX = g_in.x - r.left;
            g_dragDY = g_in.y - r.top;
            g_dragX = r.left;
            g_dragY = r.top;
        }
        if (g_drag < 0 && Hit(grab))
            StrokeRR(grab, 4.f, Alpha(C::accent, 0.5f), 1.f);
    }

    // sürükleme hareketi / bırakma
    if (g_drag >= 0) {
        g_dragX = g_in.x - g_dragDX;
        g_dragY = g_in.y - g_dragDY;
        if (!g_in.down) {
            const bool wantBar = items[g_drag].isBar;
            int bestSlot = -1;
            float bestD = 1e9f;
            for (int s = 0; s < BS_COUNT + TS_COUNT; ++s) {
                if (slots[s].bar != wantBar) continue;
                const float sx = (slots[s].r.left + slots[s].r.right) * .5f;
                const float sy = (slots[s].r.top + slots[s].r.bottom) * .5f;
                const float dx = sx - (g_dragX + 3.f), dy = sy - (g_dragY + 8.f);
                const float d = dx * dx + dy * dy;
                if (d < bestD) { bestD = d; bestSlot = s; }
            }
            if (bestSlot >= 0) {
                const int target = wantBar ? bestSlot : (bestSlot - BS_COUNT);
                // aynı yuvada başkası varsa yer değiştir
                for (int i = 0; i < kItems; ++i) {
                    if (i == g_drag || items[i].isBar != wantBar) continue;
                    if (*items[i].slot == target) *items[i].slot = *items[g_drag].slot;
                }
                *items[g_drag].slot = target;
                if (wantBar && g_drag == 0) g_cfg.hpPos = BarSlotSide(target);
            }
            g_drag = -1;
        }
    }

    g_dc->PopAxisAlignedClip();

    Txt(L"barları ve etiketleri sürükleyerek yerleştir",
        RXYWH(x, y + h - 22.f, w, 16.f), f11.Get(), C::textLow, AL_C);
}
