#include "cat.h"
#include "config.h"
#include <cmath>

namespace {

enum State { WALK, SIT, SLEEP, LIE, FOLLOW, STRETCH };

struct Cat {
    float x = 420.f, y = 0.f;
    float targetX = 420.f;
    float dir = 1.f;
    State st = SIT;
    float t = 0.f;          // duruma giriş süresi
    float dwell = 3.f;      // ne kadar kalacak
    float step = 0.f;       // yürüme fazı
    float blink = 0.f;
    float wake = 0.f;       // dürtülme sonrası takip süresi
    float ear = 0.f;        // kulak seğirmesi
    bool  init = false;
} g;

unsigned g_seed = 0xC0FFEEu;
float Rnd() { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) / 16777216.f; }
float RndRange(float a, float b) { return a + Rnd() * (b - a); }

const Col kFur   = Hex(0xBFC6D4);
const Col kFurHi = Hex(0xE4E9F2);
const Col kDark  = Hex(0x2A2F3A);

void PickState(float leftBound, float winW) {
    const float r = Rnd();
    if (r < 0.42f) {
        g.st = WALK;
        g.targetX = RndRange(leftBound + 30.f, winW - 70.f);
        g.dwell = 6.f;
    } else if (r < 0.62f) {
        g.st = SIT;
        g.dwell = RndRange(2.5f, 6.f);
    } else if (r < 0.80f) {
        g.st = SLEEP;
        g.dwell = RndRange(7.f, 14.f);
    } else if (r < 0.93f) {
        g.st = LIE;
        g.dwell = RndRange(5.f, 10.f);
    } else {
        g.st = STRETCH;
        g.dwell = 1.6f;
    }
    g.t = 0.f;
}

// ---------------------------------------------------------------- çizim --
void Tail(float bx, float by, float s, float wag) {
    ComPtr<ID2D1PathGeometry> geo;
    g_d2dFactory->CreatePathGeometry(&geo);
    ComPtr<ID2D1GeometrySink> sink;
    geo->Open(&sink);
    const float d = -g.dir;
    sink->BeginFigure(D2D1::Point2F(bx + 16.f * s * d, by - 2.f * s), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddBezier({ D2D1::Point2F(bx + 30.f * s * d, by - 4.f * s + wag * 3.f),
                      D2D1::Point2F(bx + 34.f * s * d, by - 20.f * s + wag * 6.f),
                      D2D1::Point2F(bx + 24.f * s * d, by - 26.f * s + wag * 8.f) });
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    ComPtr<ID2D1StrokeStyle> ss;
    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties();
    sp.startCap = sp.endCap = D2D1_CAP_STYLE_ROUND;
    g_d2dFactory->CreateStrokeStyle(sp, nullptr, 0, &ss);
    g_brush->SetColor(D2(kFur));
    g_dc->DrawGeometry(geo.Get(), g_brush.Get(), 5.f * s, ss.Get());
}

void Head(float hx, float hy, float s, bool asleep, float lookX, float lookY) {
    // kulaklar
    TriFill(hx - 11.f * s, hy - 6.f * s, hx - 4.f * s, hy - 15.f * s - g.ear * 2.f,
            hx - 1.f * s, hy - 5.f * s, kFur);
    TriFill(hx + 11.f * s, hy - 6.f * s, hx + 4.f * s, hy - 15.f * s,
            hx + 1.f * s, hy - 5.f * s, kFur);
    TriFill(hx - 9.f * s, hy - 6.5f * s, hx - 5.f * s, hy - 12.f * s - g.ear * 1.6f,
            hx - 3.f * s, hy - 6.f * s, Alpha(kDark, 0.5f));
    TriFill(hx + 9.f * s, hy - 6.5f * s, hx + 5.f * s, hy - 12.f * s,
            hx + 3.f * s, hy - 6.f * s, Alpha(kDark, 0.5f));

    Circle(hx, hy, 11.5f * s, kFur);
    Circle(hx - 3.f * s * g.dir, hy - 3.f * s, 7.f * s, Alpha(kFurHi, 0.35f));

    const float ex = 4.2f * s, ey = -1.2f * s;
    if (asleep || g.blink > 0.f) {
        Arc(hx - ex, hy + ey, 2.6f * s, 200.f, 340.f, kDark, 1.6f * s);
        Arc(hx + ex, hy + ey, 2.6f * s, 200.f, 340.f, kDark, 1.6f * s);
    } else {
        Circle(hx - ex, hy + ey, 2.4f * s, kDark);
        Circle(hx + ex, hy + ey, 2.4f * s, kDark);
        Circle(hx - ex + lookX, hy + ey + lookY, 1.0f * s, Alpha(C::white, 0.9f));
        Circle(hx + ex + lookX, hy + ey + lookY, 1.0f * s, Alpha(C::white, 0.9f));
    }
    // burun + ağız
    TriFill(hx - 1.6f * s, hy + 3.2f * s, hx + 1.6f * s, hy + 3.2f * s, hx, hy + 5.f * s,
            Hex(0xE79AAE));
    Line(hx, hy + 5.f * s, hx - 2.6f * s, hy + 6.8f * s, Alpha(kDark, .7f), 1.f * s);
    Line(hx, hy + 5.f * s, hx + 2.6f * s, hy + 6.8f * s, Alpha(kDark, .7f), 1.f * s);
    // bıyık
    for (int i = -1; i <= 1; ++i) {
        const float yy = hy + 3.4f * s + i * 2.4f * s;
        Line(hx - 7.f * s, yy, hx - 16.f * s, yy - i * 1.6f * s, Alpha(kFurHi, .45f), 1.f);
        Line(hx + 7.f * s, yy, hx + 16.f * s, yy - i * 1.6f * s, Alpha(kFurHi, .45f), 1.f);
    }
}

void Zzz(float x, float y, float s) {
    const float ph = fmodf(g_time * 0.6f, 1.f);
    for (int i = 0; i < 3; ++i) {
        const float k = fmodf(ph + i * 0.33f, 1.f);
        const float a = (1.f - k) * 0.5f;
        const float sz = (7.f + i * 2.f) * s;
        const float px = x + k * 16.f * s, py = y - k * 26.f * s;
        Line(px - sz * .3f, py - sz * .3f, px + sz * .3f, py - sz * .3f, Alpha(kFurHi, a), 1.6f);
        Line(px + sz * .3f, py - sz * .3f, px - sz * .3f, py + sz * .3f, Alpha(kFurHi, a), 1.6f);
        Line(px - sz * .3f, py + sz * .3f, px + sz * .3f, py + sz * .3f, Alpha(kFurHi, a), 1.6f);
    }
}

} // namespace

void CatTick(float winW, float floorY, float leftBound) {
    if (!g_cfg.catOn) return;
    if (!g.init) {
        g.init = true;
        g.x = RndRange(leftBound + 60.f, winW - 120.f);
        g.targetX = g.x;
    }
    g.y = floorY;

    const float s = 1.0f;
    const float dt = g_dt;
    g.t += dt;
    g.blink -= dt;
    g.ear = (fmodf(g_time, 4.2f) < 0.12f) ? 1.f : 0.f;
    if (g.blink < -3.f && Rnd() < 0.02f) g.blink = 0.12f;

    // dürtme: gövdeye tıkla
    const D2D1_RECT_F hit = RXYWH(g.x - 34.f, g.y - 46.f, 68.f, 52.f);
    const bool hovered = Hit(hit);
    if (hovered && g_in.Clicked()) {
        g.wake = 7.f;
        g.st = FOLLOW;
        g.t = 0.f;
        g.dwell = 7.f;
    }
    if (g.wake > 0.f) g.wake -= dt;

    if (g.t > g.dwell) {
        if (g.st == FOLLOW && g.wake > 0.f) g.t = 0.f;
        else PickState(leftBound, winW);
    }

    float lookX = 0.f, lookY = 0.f;
    bool walking = false;

    if (g.st == WALK || g.st == FOLLOW) {
        const float goal = (g.st == FOLLOW) ? g_in.x : g.targetX;
        const float d = goal - g.x;
        if (fabsf(d) > 6.f) {
            const float sp = (g.st == FOLLOW ? 150.f : 52.f) * dt;
            g.x += (d > 0.f ? 1.f : -1.f) * (fabsf(d) < sp ? fabsf(d) : sp);
            g.dir = d > 0.f ? 1.f : -1.f;
            g.step += dt * (g.st == FOLLOW ? 13.f : 7.f);
            walking = true;
        } else if (g.st == WALK) {
            g.t = g.dwell;      // vardı, yeni duruma geç
        }
    }
    if (g.x < leftBound + 24.f) g.x = leftBound + 24.f;
    if (g.x > winW - 40.f) g.x = winW - 40.f;

    if (g.st != SLEEP) {
        const float dx = g_in.x - g.x, dy = g_in.y - (g.y - 40.f);
        const float len = sqrtf(dx * dx + dy * dy);
        if (len > 1.f && len < 520.f) {
            lookX = dx / len * 1.3f;
            lookY = dy / len * 1.1f;
        }
    }

    const float bob = walking ? sinf(g.step) * 1.4f : 0.f;
    const float bx = g.x, by = g.y + bob;

    // gölge
    g_brush->SetColor(D2(Alpha(Hex(0x000000), 0.28f)));
    g_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bx, g.y + 3.f), 26.f * s, 5.f * s), g_brush.Get());

    switch (g.st) {
    case SLEEP: {
        Tail(bx, by - 6.f, s, sinf(g_time * 0.8f) * .4f);
        g_brush->SetColor(D2(kFur));
        g_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bx, by - 9.f * s), 27.f * s, 14.f * s), g_brush.Get());
        const float breathe = sinf(g_time * 1.6f) * 0.6f;
        Head(bx - 15.f * s * g.dir, by - 12.f * s + breathe, s * 0.88f, true, 0, 0);
        Zzz(bx + 14.f * s, by - 26.f * s, s);
    } break;

    case LIE: {
        Tail(bx + 6.f, by - 4.f, s, sinf(g_time * 1.4f) * .8f);
        g_brush->SetColor(D2(kFur));
        g_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bx, by - 8.f * s), 30.f * s, 11.f * s), g_brush.Get());
        FillRR(RXYWH(bx - 26.f * s * g.dir, by - 6.f * s, 16.f * s * g.dir, 5.f * s), 2.5f * s, kFur);
        Head(bx - 20.f * s * g.dir, by - 16.f * s, s * 0.92f, false, lookX, lookY);
    } break;

    case STRETCH: {
        const float k = sinf((g.t / g.dwell) * 3.14159f);
        Tail(bx, by - 10.f, s, 1.2f);
        g_brush->SetColor(D2(kFur));
        g_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bx, by - 12.f * s),
                                        (24.f + k * 8.f) * s, (10.f - k * 2.f) * s), g_brush.Get());
        FillRR(RXYWH(bx + 12.f * s * g.dir, by - 7.f * s, 14.f * s * g.dir, 5.f * s), 2.5f * s, kFur);
        Head(bx - 18.f * s * g.dir, by - 18.f * s - k * 3.f, s * 0.95f, false, lookX, lookY);
    } break;

    default: {  // WALK / SIT / FOLLOW
        const bool sitting = (g.st == SIT) || (!walking && g.st == FOLLOW);
        Tail(bx, by - 14.f, s, sinf(g_time * (sitting ? 1.6f : 4.2f)) * (sitting ? .6f : 1.f));

        if (sitting) {
            g_brush->SetColor(D2(kFur));
            g_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bx, by - 13.f * s), 15.f * s, 17.f * s), g_brush.Get());
            FillRR(RXYWH(bx - 11.f * s, by - 5.f * s, 8.f * s, 5.f * s), 2.5f * s, kFurHi);
            FillRR(RXYWH(bx + 3.f * s, by - 5.f * s, 8.f * s, 5.f * s), 2.5f * s, kFurHi);
            Head(bx + 1.f * s * g.dir, by - 31.f * s, s, false, lookX, lookY);
        } else {
            g_brush->SetColor(D2(kFur));
            g_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(bx, by - 17.f * s), 21.f * s, 12.f * s), g_brush.Get());
            for (int i = 0; i < 4; ++i) {
                const float ph = g.step + i * 1.57f;
                const float lx = bx + (-13.f + i * 9.f) * s;
                const float ly = by - 8.f * s + sinf(ph) * 2.2f * s;
                FillRR(RXYWH(lx - 2.f * s, ly, 4.5f * s, 10.f * s), 2.f * s, kFur);
            }
            Head(bx + 19.f * s * g.dir, by - 24.f * s, s * 0.95f, false, lookX, lookY);
        }
    } break;
    }

    if (hovered) {
        const float a = 0.5f + 0.3f * sinf(g_time * 4.f);
        Txt(g.st == SLEEP ? L"zzz…" : L"miyav", RXYWH(bx - 40.f, g.y - 72.f, 80.f, 16.f),
            f11.Get(), Alpha(C::textMid, a), AL_C);
    }
}
