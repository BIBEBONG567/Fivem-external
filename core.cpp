#include "core.h"

ComPtr<ID3D11Device>         g_d3d;
ComPtr<ID2D1Factory1>        g_d2dFactory;
ComPtr<ID2D1DeviceContext>   g_dc;
ComPtr<ID2D1SolidColorBrush> g_brush;
ComPtr<IDCompositionDevice>  g_comp;
ComPtr<IDWriteFactory5>      g_dw;
ComPtr<IDWriteTextFormat>    f11caps, f11, f12, f13, f14, f15, f16, f19, fcode;
HWND  g_hwnd = nullptr;
bool  g_visible = true;
float g_dt = 0.016f, g_time = 0.f;
Input g_in;

D2D1_COLOR_F D2(const Col& c) { return D2D1::ColorF(c.r, c.g, c.b, c.a); }
D2D1_RECT_F  RXYWH(float x, float y, float w, float h) { return D2D1::RectF(x, y, x + w, y + h); }

bool Hit(const D2D1_RECT_F& r) {
    return g_in.x >= r.left && g_in.x <= r.right && g_in.y >= r.top && g_in.y <= r.bottom;
}
void Fill(const D2D1_RECT_F& r, const Col& c) {
    g_brush->SetColor(D2(c));
    g_dc->FillRectangle(r, g_brush.Get());
}
void FillRR(const D2D1_RECT_F& r, float rad, const Col& c) {
    g_brush->SetColor(D2(c));
    g_dc->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), g_brush.Get());
}
void StrokeRR(const D2D1_RECT_F& r, float rad, const Col& c, float w) {
    g_brush->SetColor(D2(c));
    D2D1_RECT_F in = D2D1::RectF(r.left + w * .5f, r.top + w * .5f, r.right - w * .5f, r.bottom - w * .5f);
    g_dc->DrawRoundedRectangle(D2D1::RoundedRect(in, rad, rad), g_brush.Get(), w);
}
void Line(float x1, float y1, float x2, float y2, const Col& c, float w) {
    g_brush->SetColor(D2(c));
    g_dc->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), g_brush.Get(), w);
}
void Circle(float cx, float cy, float r, const Col& c) {
    g_brush->SetColor(D2(c));
    g_dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), g_brush.Get());
}
void CircleStroke(float cx, float cy, float r, const Col& c, float w) {
    g_brush->SetColor(D2(c));
    g_dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), g_brush.Get(), w);
}
void Arc(float cx, float cy, float rad, float a0, float a1, const Col& c, float w) {
    ComPtr<ID2D1PathGeometry> g;
    g_d2dFactory->CreatePathGeometry(&g);
    ComPtr<ID2D1GeometrySink> s;
    g->Open(&s);
    const float d0 = a0 * 3.14159265f / 180.f, d1 = a1 * 3.14159265f / 180.f;
    s->BeginFigure(D2D1::Point2F(cx + cosf(d0) * rad, cy + sinf(d0) * rad), D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT seg{};
    seg.point = D2D1::Point2F(cx + cosf(d1) * rad, cy + sinf(d1) * rad);
    seg.size = D2D1::SizeF(rad, rad);
    seg.sweepDirection = (a1 > a0) ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE;
    seg.arcSize = (fabsf(a1 - a0) > 180.f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL;
    s->AddArc(seg);
    s->EndFigure(D2D1_FIGURE_END_OPEN);
    s->Close();
    g_brush->SetColor(D2(c));
    g_dc->DrawGeometry(g.Get(), g_brush.Get(), w);
}
void TriFill(float x1, float y1, float x2, float y2, float x3, float y3, const Col& c) {
    ComPtr<ID2D1PathGeometry> g;
    g_d2dFactory->CreatePathGeometry(&g);
    ComPtr<ID2D1GeometrySink> s;
    g->Open(&s);
    s->BeginFigure(D2D1::Point2F(x1, y1), D2D1_FIGURE_BEGIN_FILLED);
    s->AddLine(D2D1::Point2F(x2, y2));
    s->AddLine(D2D1::Point2F(x3, y3));
    s->EndFigure(D2D1_FIGURE_END_CLOSED);
    s->Close();
    g_brush->SetColor(D2(c));
    g_dc->FillGeometry(g.Get(), g_brush.Get());
}

void Txt(const wchar_t* s, const D2D1_RECT_F& r, IDWriteTextFormat* f,
         const Col& c, Align a, float spacing) {
    g_brush->SetColor(D2(c));
    const DWRITE_TEXT_ALIGNMENT al = a == AL_L ? DWRITE_TEXT_ALIGNMENT_LEADING
                                   : a == AL_C ? DWRITE_TEXT_ALIGNMENT_CENTER
                                               : DWRITE_TEXT_ALIGNMENT_TRAILING;
    if (spacing <= 0.f) {
        f->SetTextAlignment(al);
        g_dc->DrawTextW(s, (UINT32)wcslen(s), f, r, g_brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
        return;
    }
    ComPtr<IDWriteTextLayout> layout;
    g_dw->CreateTextLayout(s, (UINT32)wcslen(s), f, r.right - r.left, r.bottom - r.top, &layout);
    ComPtr<IDWriteTextLayout1> l1;
    if (SUCCEEDED(layout.As(&l1)))
        l1->SetCharacterSpacing(0.f, spacing, 0.f, { 0, (UINT32)wcslen(s) });
    layout->SetTextAlignment(al);
    g_dc->DrawTextLayout(D2D1::Point2F(r.left, r.top), layout.Get(), g_brush.Get(),
                         D2D1_DRAW_TEXT_OPTIONS_CLIP);
}
float TextW(const wchar_t* s, IDWriteTextFormat* f) {
    ComPtr<IDWriteTextLayout> l;
    g_dw->CreateTextLayout(s, (UINT32)wcslen(s), f, 4000.f, 100.f, &l);
    DWRITE_TEXT_METRICS m{};
    l->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}

Col Mix(const Col& a, const Col& b, float t) {
    return { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
             a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t };
}
Col Alpha(const Col& c, float a) { return { c.r, c.g, c.b, a }; }

// -------------------------------------------------------------- animasyon --
namespace {
    struct Slot { const void* key; float v; };
    Slot g_slots[512]{};
}
float& Anim(const void* key) {
    for (auto& s : g_slots) {
        if (s.key == key) return s.v;
        if (!s.key) { s.key = key; s.v = 0.f; return s.v; }
    }
    return g_slots[0].v;
}
float Approach(float& v, float target, float speed) {
    v += (target - v) * (1.f - expf(-speed * g_dt));
    return v;
}
float EaseOut(float t) {
    if (t < 0) t = 0; if (t > 1) t = 1;
    return 1.f - powf(1.f - t, 3.f);
}
void ApproachRect(RectAnim& a, const D2D1_RECT_F& t, float speed) {
    const float tx = t.left, ty = t.top, tw = t.right - t.left, th = t.bottom - t.top;
    if (!a.init) { a.x = tx; a.y = ty; a.w = tw; a.h = th; a.init = true; return; }
    Approach(a.x, tx, speed); Approach(a.y, ty, speed);
    Approach(a.w, tw, speed); Approach(a.h, th, speed);
}

// ----------------------------------------------------------------- ikonlar --
// Dolgu tabanlı sembol seti: gövdeler dolu, halkalar kalın, ikincil parçalar
// düşük alfa. Hepsi 24x24 kutuya göre ölçekleniyor.
// id → assets\icons\<ad>.png. Beyaz/alfa PNG bekler; renk opaklığa çevrilir.
static const wchar_t* IconFile(IconId id) {
    switch (id) {
    case IC_AIM: return L"icons\\aim.png";
    case IC_VISUALS: return L"icons\\visuals.png";
    case IC_RADAR: return L"icons\\radar.png";
    case IC_PLAYER: return L"icons\\player.png";
    case IC_VEHICLE: return L"icons\\vehicle.png";
    case IC_SETTINGS: return L"icons\\settings.png";
    case IC_AIMBOT: return L"icons\\aimbot.png";
    case IC_SILENT: return L"icons\\silent.png";
    case IC_TRIGGER: return L"icons\\trigger.png";
    case IC_ESP: return L"icons\\esp.png";
    case IC_COLORS: return L"icons\\colors.png";
    case IC_FRIENDS: return L"icons\\friends.png";
    case IC_MARKERS: return L"icons\\markers.png";
    case IC_LIST: return L"icons\\list.png";
    case IC_TELEPORT: return L"icons\\teleport.png";
    case IC_WEAPON: return L"icons\\weapon.png";
    case IC_GUI: return L"icons\\gui.png";
    case IC_CONFIG: return L"icons\\config.png";
    case IC_RESOURCE: return L"icons\\resource.png";
    case IC_CODE: return L"icons\\code.png";
    case IC_BLOCK: return L"icons\\block.png";
    case IC_WATCH: return L"icons\\watch.png";
    case IC_REFRESH: return L"icons\\refresh.png";
    case IC_CHEVRON: return L"icons\\chevron.png";
    case IC_X: return L"icons\\close.png";
    case IC_RAIL: return L"icons\\rail.png";
    case IC_KEY: return L"icons\\key.png";
    case IC_FILE: return L"icons\\file.png";
    case IC_BRUSH: return L"icons\\brush.png";
    case IC_PLAY: return L"icons\\play.png";
    case IC_SAVE: return L"icons\\save.png";
    case IC_TRASH: return L"icons\\trash.png";
    case IC_STOP: return L"icons\\stop.png";
    case IC_PLUS: return L"icons\\plus.png";
    default: return nullptr;
    }
}

bool DrawSvgIcon(const wchar_t* name, float x, float y, float size, const Col& c);

void Icon(IconId id, float x, float y, float size, const Col& c, float sw) {
    if (const wchar_t* file = IconFile(id)) {
        std::wstring svg = file;
        svg.replace(svg.size() - 3, 3, L"svg");
        if (DrawSvgIcon(svg.c_str(), x, y, size, c)) return;
        if (ID2D1Bitmap* bmp = LoadImage(file)) {
            float lum = c.r > c.g ? c.r : c.g;
            if (c.b > lum) lum = c.b;
            g_dc->DrawBitmap(bmp, RXYWH(x, y, size, size), lum * c.a,
                             D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            return;
        }
    }
    const float k = size / 24.f;
    auto X = [&](float v) { return x + v * k; };
    auto Y = [&](float v) { return y + v * k; };
    const float w = (sw < 2.f ? 2.3f : sw) * k;
    auto L2 = [&](float a, float b, float cc, float d) { Line(X(a), Y(b), X(cc), Y(d), c, w); };
    auto Box = [&](float a, float b, float ww, float hh, float r, const Col& col) {
        FillRR(RXYWH(X(a), Y(b), ww * k, hh * k), r * k, col);
    };
    auto Tri = [&](float x1, float y1, float x2, float y2, float x3, float y3, const Col& col) {
        TriFill(X(x1), Y(y1), X(x2), Y(y2), X(x3), Y(y3), col);
    };
    auto Quad = [&](float x1, float y1, float x2, float y2, float x3, float y3,
                    float x4, float y4, const Col& col) {
        TriFill(X(x1), Y(y1), X(x2), Y(y2), X(x3), Y(y3), col);
        TriFill(X(x1), Y(y1), X(x3), Y(y3), X(x4), Y(y4), col);
    };
    const Col dim = Alpha(c, c.a * 0.42f);

    switch (id) {

    case IC_AIM:            // dürbün halkası
        CircleStroke(X(12), Y(12), 8.4f * k, c, 2.6f * k);
        CircleStroke(X(12), Y(12), 4.4f * k, dim, 2.f * k);
        Circle(X(12), Y(12), 1.9f * k, c);
        Box(11.1f, 1.2f, 1.8f, 3.4f, .9f, c);
        Box(11.1f, 19.4f, 1.8f, 3.4f, .9f, c);
        Box(1.2f, 11.1f, 3.4f, 1.8f, .9f, c);
        Box(19.4f, 11.1f, 3.4f, 1.8f, .9f, c);
        break;

    case IC_VISUALS:        // dürbün (binocular)
        Box(2.6f, 7.2f, 7.4f, 13.2f, 3.4f, c);
        Box(14.f, 7.2f, 7.4f, 13.2f, 3.4f, c);
        Box(9.4f, 10.4f, 5.2f, 3.2f, 1.4f, dim);
        Box(4.2f, 3.4f, 4.2f, 4.6f, 1.6f, dim);
        Box(15.6f, 3.4f, 4.2f, 4.6f, 1.6f, dim);
        Circle(X(6.3f), Y(15.2f), 2.f * k, Alpha(C::page, .75f));
        Circle(X(17.7f), Y(15.2f), 2.f * k, Alpha(C::page, .75f));
        break;

    case IC_RADAR:          // pusula
        CircleStroke(X(12), Y(12), 8.6f * k, c, 2.4f * k);
        Tri(12, 5.6f, 15.4f, 13.4f, 12, 11.6f, c);
        Tri(12, 18.4f, 8.6f, 10.6f, 12, 12.4f, dim);
        break;

    case IC_PLAYER:         // yelekli figür
        Circle(X(12), Y(6.6f), 3.4f * k, c);
        Quad(6.4f, 11.2f, 17.6f, 11.2f, 19.f, 20.8f, 5.f, 20.8f, c);
        Box(10.9f, 11.2f, 2.2f, 9.6f, 0.f, Alpha(C::page, .55f));
        Box(5.f, 14.4f, 14.f, 1.6f, .8f, Alpha(C::page, .45f));
        break;

    case IC_VEHICLE:        // araba
        Box(2.6f, 12.4f, 18.8f, 5.6f, 2.2f, c);
        Quad(5.6f, 12.4f, 8.6f, 7.4f, 15.4f, 7.4f, 18.4f, 12.4f, dim);
        Circle(X(7.2f), Y(18.6f), 2.4f * k, c);
        Circle(X(16.8f), Y(18.6f), 2.4f * k, c);
        Circle(X(7.2f), Y(18.6f), 1.f * k, Alpha(C::page, .7f));
        Circle(X(16.8f), Y(18.6f), 1.f * k, Alpha(C::page, .7f));
        break;

    case IC_SETTINGS:
        Box(3.6f, 5.4f, 16.8f, 2.4f, 1.2f, dim); Circle(X(8.6f), Y(6.6f), 2.9f * k, c);
        Box(3.6f, 10.8f, 16.8f, 2.4f, 1.2f, dim); Circle(X(15.6f), Y(12), 2.9f * k, c);
        Box(3.6f, 16.2f, 16.8f, 2.4f, 1.2f, dim); Circle(X(11), Y(17.4f), 2.9f * k, c);
        break;

    case IC_AIMBOT:
        CircleStroke(X(12), Y(12), 7.2f * k, c, w);
        Box(11.f, 1.6f, 2.f, 3.6f, 1.f, c);  Box(11.f, 18.8f, 2.f, 3.6f, 1.f, c);
        Box(1.6f, 11.f, 3.6f, 2.f, 1.f, c);  Box(18.8f, 11.f, 3.6f, 2.f, 1.f, c);
        Circle(X(12), Y(12), 2.6f * k, c);
        break;

    case IC_SILENT:
        CircleStroke(X(12), Y(12), 7.2f * k, dim, w);
        Circle(X(12), Y(12), 2.6f * k, c);
        Box(11.f, 1.6f, 2.f, 3.2f, 1.f, dim); Box(11.f, 19.2f, 2.f, 3.2f, 1.f, dim);
        Box(1.6f, 11.f, 3.2f, 2.f, 1.f, dim); Box(19.2f, 11.f, 3.2f, 2.f, 1.f, dim);
        Line(X(5.6f), Y(18.4f), X(18.4f), Y(5.6f), c, 3.f * k);
        break;

    case IC_TRIGGER:
        CircleStroke(X(12), Y(12), 7.4f * k, c, w);
        Quad(13.8f, 5.8f, 15.2f, 11.2f, 10.2f, 18.2f, 9.2f, 12.6f, c);
        break;

    case IC_ESP: {
        const float t = 2.3f, len = 5.6f;
        Box(4.4f, 3.4f, len, t, 1.f, c);  Box(4.4f, 3.4f, t, len, 1.f, c);
        Box(14.f, 3.4f, len, t, 1.f, c);  Box(17.3f, 3.4f, t, len, 1.f, c);
        Box(4.4f, 18.3f, len, t, 1.f, c); Box(4.4f, 15.f, t, len, 1.f, c);
        Box(14.f, 18.3f, len, t, 1.f, c); Box(17.3f, 15.f, t, len, 1.f, c);
        Circle(X(12), Y(9.6f), 2.f * k, c);
        Box(10.9f, 12.4f, 2.2f, 5.4f, 1.1f, c);
    } break;

    case IC_COLORS:
        Box(3.2f, 10.4f, 10.2f, 10.2f, 3.2f, dim);
        Box(7.4f, 6.2f, 10.2f, 10.2f, 3.2f, Alpha(c, c.a * .7f));
        Box(12.6f, 11.8f, 8.2f, 8.2f, 2.6f, c);
        break;

    case IC_FRIENDS:
        Circle(X(8.4f), Y(7.8f), 3.2f * k, c);
        Tri(3.4f, 19.6f, 8.4f, 12.4f, 13.4f, 19.6f, c);
        Circle(X(17.f), Y(9.4f), 2.5f * k, dim);
        Tri(13.4f, 19.6f, 17.f, 14.2f, 20.6f, 19.6f, dim);
        break;

    case IC_MARKERS:
        Circle(X(12), Y(9.2f), 5.4f * k, c);
        Tri(7.4f, 12.4f, 16.6f, 12.4f, 12, 20.8f, c);
        Circle(X(12), Y(9.2f), 1.9f * k, Alpha(C::page, 0.85f));
        break;

    case IC_LIST:
        Circle(X(5.2f), Y(6.8f), 1.9f * k, c);  Box(9.2f, 5.8f, 11.2f, 2.f, 1.f, dim);
        Circle(X(5.2f), Y(12), 1.9f * k, c);    Box(9.2f, 11.f, 11.2f, 2.f, 1.f, dim);
        Circle(X(5.2f), Y(17.2f), 1.9f * k, c); Box(9.2f, 16.2f, 11.2f, 2.f, 1.f, dim);
        break;

    case IC_TELEPORT:
        Box(3.4f, 17.4f, 6.4f, 2.4f, 1.1f, dim);
        Box(14.2f, 17.4f, 6.4f, 2.4f, 1.1f, dim);
        Arc(X(12), Y(16.4f), 7.4f * k, 202.f, 338.f, c, w);
        Tri(19.4f, 9.4f, 21.2f, 14.4f, 15.8f, 13.6f, c);
        break;

    case IC_WEAPON:
        Box(3.2f, 9.2f, 13.2f, 4.8f, 1.6f, c);
        Box(16.f, 10.6f, 5.2f, 2.2f, 1.1f, c);
        Quad(6.4f, 13.8f, 9.f, 13.8f, 6.8f, 19.6f, 4.6f, 19.6f, c);
        Box(11.2f, 13.8f, 2.4f, 4.6f, 1.f, dim);
        break;

    case IC_GUI:
        Box(3.2f, 4.4f, 17.6f, 15.2f, 3.4f, dim);
        Box(3.2f, 4.4f, 6.2f, 15.2f, 3.4f, c);
        Box(11.4f, 8.6f, 7.2f, 1.8f, .9f, c);
        Box(11.4f, 12.2f, 7.2f, 1.8f, .9f, c);
        break;

    case IC_CONFIG:
        Box(3.6f, 3.6f, 16.8f, 16.8f, 3.4f, dim);
        Box(8.f, 3.6f, 8.f, 6.2f, 1.4f, c);
        Box(7.2f, 12.6f, 9.6f, 7.8f, 1.6f, c);
        break;

    case IC_RESOURCE:
        Box(3.4f, 3.4f, 17.2f, 5.2f, 1.8f, c);
        Box(3.4f, 9.4f, 17.2f, 5.2f, 1.8f, Alpha(c, c.a * .7f));
        Box(3.4f, 15.4f, 17.2f, 5.2f, 1.8f, dim);
        Circle(X(6.8f), Y(6.f), 1.1f * k, Alpha(C::page, .8f));
        Circle(X(6.8f), Y(12.f), 1.1f * k, Alpha(C::page, .8f));
        break;

    case IC_CODE:
        Quad(8.6f, 5.4f, 10.4f, 7.2f, 5.6f, 12.f, 3.2f, 12.f, c);
        Quad(3.2f, 12.f, 5.6f, 12.f, 10.4f, 16.8f, 8.6f, 18.6f, c);
        Quad(15.4f, 5.4f, 20.8f, 12.f, 18.4f, 12.f, 13.6f, 7.2f, c);
        Quad(18.4f, 12.f, 20.8f, 12.f, 15.4f, 18.6f, 13.6f, 16.8f, c);
        Quad(13.2f, 4.2f, 15.f, 4.6f, 10.8f, 19.8f, 9.f, 19.4f, dim);
        break;

    case IC_BLOCK:
        CircleStroke(X(12), Y(12), 8.2f * k, c, w);
        Circle(X(12), Y(12), 8.2f * k, Alpha(c, c.a * .15f));
        Line(X(6.2f), Y(17.8f), X(17.8f), Y(6.2f), c, 2.8f * k);
        break;

    case IC_WATCH:
        CircleStroke(X(12), Y(12), 8.2f * k, c, w);
        Box(11.f, 6.4f, 2.f, 6.2f, 1.f, c);
        Box(11.4f, 11.2f, 4.6f, 2.f, 1.f, c);
        break;

    case IC_REFRESH:
        Arc(X(12), Y(12), 8.2f * k, -20.f, 250.f, c, w);
        Tri(16.4f, 2.6f, 21.6f, 6.6f, 15.8f, 8.6f, c);
        break;

    case IC_CHEVRON:
        Quad(5.4f, 9.f, 12, 14.4f, 18.6f, 9.f, 12, 17.2f, c);
        break;

    case IC_X:
        Line(X(5.8f), Y(5.8f), X(18.2f), Y(18.2f), c, w);
        Line(X(18.2f), Y(5.8f), X(5.8f), Y(18.2f), c, w);
        break;

    case IC_RAIL:
        Box(3.2f, 4.4f, 17.6f, 15.2f, 3.4f, dim);
        Box(3.2f, 4.4f, 6.4f, 15.2f, 3.4f, c);
        break;

    case IC_KEY:
        Box(2.8f, 6.2f, 18.4f, 11.6f, 3.f, c);
        Circle(X(7.4f), Y(10.6f), 1.2f * k, Alpha(C::page, .85f));
        Circle(X(12), Y(10.6f), 1.2f * k, Alpha(C::page, .85f));
        Circle(X(16.6f), Y(10.6f), 1.2f * k, Alpha(C::page, .85f));
        Box(7.2f, 13.4f, 9.6f, 1.8f, .9f, Alpha(C::page, .85f));
        break;

    case IC_FILE:
        Quad(4.8f, 2.8f, 14.2f, 2.8f, 14.2f, 8.2f, 4.8f, 8.2f, c);
        Box(4.8f, 2.8f, 14.4f, 18.4f, 2.4f, c);
        Tri(14.4f, 2.8f, 19.2f, 7.6f, 14.4f, 7.6f, Alpha(C::page, .85f));
        Box(7.6f, 12.f, 8.8f, 1.8f, .9f, Alpha(C::page, .8f));
        Box(7.6f, 15.4f, 6.2f, 1.8f, .9f, Alpha(C::page, .8f));
        break;

    case IC_BRUSH:
        Quad(14.2f, 2.8f, 21.f, 6.4f, 11.4f, 14.6f, 8.2f, 11.2f, c);
        Tri(7.4f, 12.4f, 11.2f, 15.8f, 4.2f, 20.4f, c);
        break;

    case IC_PLAY:
        Tri(7.4f, 4.6f, 19.4f, 12.f, 7.4f, 19.4f, c);
        break;

    case IC_SAVE:
        Box(3.6f, 3.6f, 16.8f, 16.8f, 3.f, c);
        Box(8.f, 3.6f, 8.f, 6.4f, 1.4f, Alpha(C::page, .85f));
        Box(7.2f, 13.f, 9.6f, 7.4f, 1.6f, Alpha(C::page, .85f));
        break;

    case IC_TRASH:
        Box(4.6f, 6.4f, 14.8f, 2.4f, 1.2f, c);
        Box(9.2f, 3.4f, 5.6f, 2.4f, 1.2f, c);
        Quad(6.2f, 9.4f, 17.8f, 9.4f, 16.4f, 20.6f, 7.6f, 20.6f, c);
        break;

    case IC_STOP:
        Box(5.6f, 5.6f, 12.8f, 12.8f, 2.6f, c);
        break;

    case IC_PLUS:
        Box(10.6f, 4.4f, 2.8f, 15.2f, 1.4f, c);
        Box(4.4f, 10.6f, 15.2f, 2.8f, 1.4f, c);
        break;

    case IC_NONE:
    default:
        break;
    }
}

// Vortex markası: tek parça açılı V.
void LogoV(float x, float y, float size, const Col& c) {
    const float k = size / 40.f;
    auto P = [&](float a, float b) { return D2D1::Point2F(x + a * k, y + b * k); };
    ComPtr<ID2D1PathGeometry> g;
    g_d2dFactory->CreatePathGeometry(&g);
    ComPtr<ID2D1GeometrySink> s;
    g->Open(&s);
    s->BeginFigure(P(2.5f, 2.0f), D2D1_FIGURE_BEGIN_FILLED);
    s->AddLine(P(14.5f, 2.0f));
    s->AddLine(P(20.0f, 15.0f));
    s->AddLine(P(25.5f, 2.0f));
    s->AddLine(P(37.5f, 2.0f));
    s->AddLine(P(20.0f, 38.0f));
    s->EndFigure(D2D1_FIGURE_END_CLOSED);
    s->Close();

    const float pulse = 0.5f + 0.5f * sinf(g_time * 1.6f);
    Circle(x + size * .5f, y + size * .45f, size * (0.52f + 0.05f * pulse),
           Alpha(C::accent, 0.05f + 0.05f * pulse));

    g_brush->SetColor(D2(c));
    g_dc->FillGeometry(g.Get(), g_brush.Get());

    ComPtr<ID2D1Layer> layer;
    g_dc->CreateLayer(nullptr, &layer);
    g_dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), g.Get()), layer.Get());
    const float span = size * 2.4f;
    const float sweep = fmodf(g_time * 0.55f, 1.0f) * span - span * 0.35f;
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.f,  D2D1::ColorF(1, 1, 1, 0.f) },
        { 0.5f, D2D1::ColorF(1, 1, 1, 0.55f) },
        { 1.f,  D2D1::ColorF(1, 1, 1, 0.f) }
    };
    ComPtr<ID2D1GradientStopCollection> stops;
    static_cast<ID2D1RenderTarget*>(g_dc.Get())->CreateGradientStopCollection(gs, 3, &stops);
    ComPtr<ID2D1LinearGradientBrush> lg;
    g_dc->CreateLinearGradientBrush(
        D2D1::LinearGradientBrushProperties(D2D1::Point2F(x + sweep, y),
                                            D2D1::Point2F(x + sweep + size * 0.45f, y + size)),
        stops.Get(), &lg);
    g_dc->FillRectangle(RXYWH(x - size, y - size, size * 3.f, size * 3.f), lg.Get());
    g_dc->PopLayer();
}

// ------------------------------------------------------------------ görsel --
#include <wincodec.h>
#include <d2d1_3.h>
#include <shlwapi.h>
#include <cstdio>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "shlwapi.lib")

// --- SVG ikon: assets\<ad>.svg, tek renk çizim beklenir ---
namespace {
    // bx..bh: çizimin viewport içindeki gerçek sınırları (0..1). Figma dışa
    // aktarımlarında içerik kutuyu farklı dolduruyor; hepsini aynı optik
    // boyuta getirmek için ölçülüyor.
    struct SvgSlot {
        std::wstring name;
        ComPtr<ID2D1SvgDocument> doc;
        float bx = 0.f, by = 0.f, bw = 1.f, bh = 1.f;
        bool  measured = false;
    };
    std::vector<SvgSlot> g_svgs;

    // Figma dışa aktarımındaki sabit gri → beyaz (renklendirmeyi biz yapıyoruz)
    void Whiten(std::string& s) {
        static const char* kFrom[] = { "#9A9AA3", "#9a9aa3", "#6A6A73", "#6a6a73" };
        for (const char* f : kFrom) {
            size_t p = 0;
            while ((p = s.find(f, p)) != std::string::npos) {
                s.replace(p, 7, "#FFFFFF");
                p += 7;
            }
        }
    }

    // Kökteki width/height, viewport ölçeğini eziyor: viewBox kalsın, onlar gitsin.
    void StripRootSize(std::string& s) {
        const size_t tag = s.find("<svg");
        if (tag == std::string::npos) return;
        const size_t end = s.find('>', tag);
        if (end == std::string::npos) return;

        for (const char* attr : { "width=", "height=" }) {
            size_t p = s.find(attr, tag);
            if (p == std::string::npos || p > end) continue;
            size_t q = s.find('"', p);
            if (q == std::string::npos || q > end) continue;
            size_t r = s.find('"', q + 1);
            if (r == std::string::npos || r > end) continue;
            s.erase(p, r - p + 1);
        }
    }
}

static ID2D1SvgDocument* LoadSvgIcon(const wchar_t* name) {
    for (auto& s : g_svgs)
        if (s.name == name) return s.doc.Get();

    g_svgs.push_back({ name, nullptr });
    SvgSlot& slot = g_svgs.back();

    ComPtr<ID2D1DeviceContext5> dc5;
    if (FAILED(g_dc.As(&dc5))) return nullptr;

    const std::wstring path = std::wstring(L"assets\\") + name;
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) return nullptr;
    fseek(f, 0, SEEK_END);
    const long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::string data((size_t)sz, '\0');
    fread(&data[0], 1, (size_t)sz, f);
    fclose(f);
    Whiten(data);
    StripRootSize(data);

    IStream* st = SHCreateMemStream((const BYTE*)data.data(), (UINT)data.size());
    if (!st) return nullptr;
    dc5->CreateSvgDocument(st, D2D1::SizeF(24.f, 24.f), &slot.doc);
    st->Release();
    return slot.doc.Get();
}

// Tek seferlik: ikonu 64x64'e çizip alfa sınırlarını bulur.
static void MeasureSvg(SvgSlot& s) {
    s.measured = true;
    ComPtr<ID2D1DeviceContext5> dc5;
    if (!s.doc || FAILED(g_dc.As(&dc5))) return;

    const UINT32 S = 64;
    D2D1_BITMAP_PROPERTIES1 tp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    D2D1_BITMAP_PROPERTIES1 cp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));

    ComPtr<ID2D1Bitmap1> target, cpu;
    if (FAILED(g_dc->CreateBitmap(D2D1::SizeU(S, S), nullptr, 0, &tp, &target))) return;
    if (FAILED(g_dc->CreateBitmap(D2D1::SizeU(S, S), nullptr, 0, &cp, &cpu))) return;

    ComPtr<ID2D1Image> old;
    g_dc->GetTarget(&old);
    g_dc->SetTarget(target.Get());
    g_dc->BeginDraw();
    g_dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    s.doc->SetViewportSize(D2D1::SizeF((float)S, (float)S));
    dc5->DrawSvgDocument(s.doc.Get());
    const HRESULT hr = g_dc->EndDraw();
    g_dc->SetTarget(old.Get());
    if (FAILED(hr)) return;

    if (FAILED(cpu->CopyFromBitmap(nullptr, target.Get(), nullptr))) return;
    D2D1_MAPPED_RECT mr{};
    if (FAILED(cpu->Map(D2D1_MAP_OPTIONS_READ, &mr))) return;

    UINT32 minX = S, minY = S, maxX = 0, maxY = 0;
    for (UINT32 yy = 0; yy < S; ++yy) {
        const BYTE* row = mr.bits + (size_t)yy * mr.pitch;
        for (UINT32 xx = 0; xx < S; ++xx) {
            if (row[xx * 4 + 3] > 12) {
                if (xx < minX) minX = xx;
                if (yy < minY) minY = yy;
                if (xx > maxX) maxX = xx;
                if (yy > maxY) maxY = yy;
            }
        }
    }
    cpu->Unmap();
    if (minX > maxX || minY > maxY) return;

    s.bx = minX / (float)S;
    s.by = minY / (float)S;
    s.bw = (maxX - minX + 1) / (float)S;
    s.bh = (maxY - minY + 1) / (float)S;
}

bool DrawSvgIcon(const wchar_t* name, float x, float y, float size, const Col& c) {
    ID2D1SvgDocument* doc = LoadSvgIcon(name);
    if (!doc) return false;
    ComPtr<ID2D1DeviceContext5> dc5;
    if (FAILED(g_dc.As(&dc5))) return false;

    SvgSlot* slot = nullptr;
    for (auto& s : g_svgs)
        if (s.name == name) { slot = &s; break; }
    if (slot && !slot->measured) return false;      // ölçüm karenin dışında yapılır

    float lum = c.r > c.g ? c.r : c.g;
    if (c.b > lum) lum = c.b;

    // içeriği kutunun %92'sine oturt ve ortala
    const float big = slot->bw > slot->bh ? slot->bw : slot->bh;
    float k = (big > 0.05f) ? (0.92f / big) : 1.f;
    if (k < 0.6f) k = 0.6f;
    if (k > 1.6f) k = 1.6f;
    const float cxN = slot->bx + slot->bw * .5f;
    const float cyN = slot->by + slot->bh * .5f;
    const float tx = size * (0.5f - cxN * k);
    const float ty = size * (0.5f - cyN * k);

    doc->SetViewportSize(D2D1::SizeF(size, size));
    D2D1_MATRIX_3X2_F old{};
    g_dc->GetTransform(&old);
    g_dc->SetTransform(D2D1::Matrix3x2F::Scale(k, k) *
                       D2D1::Matrix3x2F::Translation(x + tx, y + ty) * old);

    ComPtr<ID2D1Layer> lay;
    g_dc->CreateLayer(nullptr, &lay);
    g_dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), nullptr,
                    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(),
                    lum * c.a), lay.Get());
    dc5->DrawSvgDocument(doc);
    g_dc->PopLayer();
    g_dc->SetTransform(old);
    return true;
}

namespace {
    struct Cached { std::wstring name; ComPtr<ID2D1Bitmap> bmp; bool tried; };
    std::vector<Cached> g_images;
}

ID2D1Bitmap* LoadImage(const wchar_t* name) {
    for (auto& c : g_images)
        if (c.name == name) return c.bmp.Get();

    g_images.push_back({ name, nullptr, true });
    Cached& slot = g_images.back();

    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&wic))))
        return nullptr;

    const std::wstring path = std::wstring(L"assets\\") + name;
    ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                              WICDecodeMetadataCacheOnLoad, &dec)))
        return nullptr;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(dec->GetFrame(0, &frame))) return nullptr;
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(&conv))) return nullptr;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                WICBitmapDitherTypeNone, nullptr, 0.0,
                                WICBitmapPaletteTypeMedianCut)))
        return nullptr;
    if (FAILED(g_dc->CreateBitmapFromWicBitmap(conv.Get(), nullptr, &slot.bmp)))
        return nullptr;
    return slot.bmp.Get();
}

// Tüm ikonları yükleyip ölçer. Kare çiziminin dışında, açılışta çağrılır.
void PrepareIcons() {
    for (int i = 0; i < (int)IC_NONE; ++i) {
        const wchar_t* f = IconFile((IconId)i);
        if (!f) continue;
        std::wstring svg = f;
        svg.replace(svg.size() - 3, 3, L"svg");
        if (!LoadSvgIcon(svg.c_str())) continue;
        for (auto& s : g_svgs)
            if (s.name == svg && !s.measured) MeasureSvg(s);
    }
}

// ---------------------------------------------------------------- yıldızlar --
namespace {
    struct Star { float x, y, r, sp, ph; };
    Star g_stars[120];
    unsigned g_seed = 0x5EED1234u;
    float Rnd() { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) / 16777216.f; }
}
void StarsInit() {
    for (auto& s : g_stars) {
        s.x = Rnd() * M::WinW;
        s.y = Rnd() * M::WinH;
        s.r = 0.5f + Rnd() * 1.3f;
        s.sp = 2.f + Rnd() * 13.f;
        s.ph = Rnd() * 6.283f;
    }
}
void StarsDraw(float w, float h) {
    for (auto& s : g_stars) {
        s.y -= s.sp * g_dt;
        if (s.y < -3.f) { s.y = h + 3.f; s.x = Rnd() * w; }
        const float tw = 0.5f + 0.5f * sinf(g_time * 1.7f + s.ph);
        Circle(s.x, s.y, s.r, Alpha(C::white, 0.05f + 0.16f * tw));
        if (s.r > 1.5f)
            Circle(s.x, s.y, s.r * 2.6f, Alpha(C::accent, 0.025f + 0.03f * tw));
    }
}
