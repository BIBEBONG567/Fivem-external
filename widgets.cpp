#include "widgets.h"

float g_cx = 0, g_cy = 0, g_cw = 0;
static float g_cardH = 0;
static const void* g_hotSlider = nullptr;

void SectionHeader(float x, float y, float w, const wchar_t* title) {
    Txt(title, RXYWH(x, y, w - 20.f, 18.f), f11caps.Get(), C::textLow, AL_L, 1.1f);
    D2D1_RECT_F r = RXYWH(x + w - 19.f, y - 2.f, 22.f, 22.f);
    float& h = Anim(title);
    Approach(h, Hit(r) ? 1.f : 0.f, 14.f);
    Icon(IC_REFRESH, x + w - 15.f, y + 1.5f, 15.f, Mix(C::textLow, C::accent, h), 2.f);
}

bool Checkbox(float x, float y, bool& v) {
    D2D1_RECT_F r = RXYWH(x, y, M::CbSize, M::CbSize);
    const bool hot = Hit(r);
    if (hot && g_in.Clicked()) v = !v;

    float& on = Anim(&v);
    Approach(on, v ? 1.f : 0.f, 18.f);
    float& hv = Anim((const char*)&v + 1);
    Approach(hv, hot ? 1.f : 0.f, 16.f);

    const Col off = Mix(C::input, Hex(0x25252C), hv);
    FillRR(r, M::CbR, Mix(off, C::accent, on));
    if (on < 0.99f) StrokeRR(r, M::CbR, Alpha(C::lineHard, 1.f - on));

    if (on > 0.02f) {
        const float cx = x + M::CbSize * .5f, cy = y + M::CbSize * .5f;
        const float k = EaseOut(on);
        ComPtr<ID2D1StrokeStyle> ss;
        D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties();
        sp.startCap = sp.endCap = D2D1_CAP_STYLE_ROUND;
        sp.lineJoin = D2D1_LINE_JOIN_ROUND;
        g_d2dFactory->CreateStrokeStyle(sp, nullptr, 0, &ss);
        g_brush->SetColor(D2(Alpha(C::onAccent, on)));
        const D2D1_POINT_2F a{ cx - 4.2f * k, cy + 0.2f * k };
        const D2D1_POINT_2F b{ cx - 1.4f * k, cy + 2.9f * k };
        const D2D1_POINT_2F c{ cx + 4.4f * k, cy - 3.1f * k };
        g_dc->DrawLine(a, b, g_brush.Get(), 2.6f, ss.Get());
        g_dc->DrawLine(b, c, g_brush.Get(), 2.6f, ss.Get());
    }
    return hot;
}

Col* g_pickRequest = nullptr;

bool Swatch(float x, float y, Col* c) {
    D2D1_RECT_F r = RXYWH(x - 3.f, y - 3.f, M::SwDia + 6.f, M::SwDia + 6.f);
    const bool hot = Hit(r);
    float& hv = Anim(c);
    Approach(hv, hot ? 1.f : 0.f, 16.f);
    if (hv > 0.01f)
        CircleStroke(x + 9.f, y + 9.f, 11.f + hv * 1.5f, Alpha(C::white, 0.28f * hv), 1.4f);
    Circle(x + 9.f, y + 9.f, 9.f + hv * 0.8f, *c);
    if (hot && g_in.Clicked()) { g_pickRequest = c; return true; }
    return false;
}

float BindChipW(const Bind& b) {
    wchar_t k[48];
    if (&b == g_capture) wcscpy_s(k, L"...");
    else KeyName(b.vk, k, 48);
    return TextW(k, f12.Get()) + 18.f;
}

void BindChip(float x, float y, Bind& b) {
    wchar_t k[48];
    const bool cap = (&b == g_capture);
    if (cap) wcscpy_s(k, L"...");
    else KeyName(b.vk, k, 48);

    const float w = TextW(k, f12.Get()) + 18.f;
    D2D1_RECT_F r = RXYWH(x, y, w, 24.f);
    const bool hot = Hit(r);
    if (hot && g_in.Clicked())  BindCaptureStart(&b);
    if (hot && g_in.RClicked()) b.mode ^= 1;

    float& hv = Anim(&b);
    Approach(hv, (hot || cap) ? 1.f : 0.f, 16.f);

    FillRR(r, 6.f, Mix(C::input, Hex(0x272730), hv));
    StrokeRR(r, 6.f, cap ? C::accent : Mix(C::lineHard, C::textLow, hv));
    Txt(k, r, f12.Get(), cap ? C::accent : (b.vk ? C::textMid : C::textLow), AL_C);
}

// ------------------------------------------------------- satır ayar kutusu --
namespace {
    struct Popup {
        const void* id = nullptr;
        RowOpts     o;
        std::wstring title;
        float x = 0, y = 0;
        bool  fresh = false;          // aynı karede dış tık ile kapanmasın
    } g_popup;

    const Col kPresets[12] = {
        Hex(0x32F268), Hex(0x69C8FE), Hex(0xFFFFFF), Hex(0xFF5555),
        Hex(0xFFB454), Hex(0xF5739A), Hex(0x7B8CFF), Hex(0xA6E22E),
        Hex(0xFF7A45), Hex(0x4DD2FF), Hex(0xC792EA), Hex(0x8A8A93)
    };
}

void Row(float x, float y, float w, const wchar_t* label, bool& value, const RowOpts& o) {
    const float cbX = x + w - M::CbSize;
    const float cbY = y + (M::RowH - M::CbSize) * .5f;

    Txt(label, RXYWH(x, y, w - 90.f, M::RowH), f15.Get(), C::textHi);

    if (o.any()) {
        const float gx = cbX - 12.f - 18.f;
        const D2D1_RECT_F gr = RXYWH(gx - 5.f, y + 5.f, 28.f, 28.f);
        const bool hot = Hit(gr);
        const bool open = (g_popup.id == &value);

        float& hv = Anim((const char*)&value + 2);
        Approach(hv, (hot || open) ? 1.f : 0.f, 16.f);
        if (hv > 0.01f || open) FillRR(gr, 9.f, Alpha(C::white, 0.05f + 0.05f * hv));

        if (o.color) {
            Circle(gx - 15.f, y + M::RowH * .5f, 4.5f, *o.color);
            Circle(gx - 15.f, y + M::RowH * .5f, 6.5f, Alpha(*o.color, 0.22f));
        }
        Icon(IC_SETTINGS, gx, y + (M::RowH - 18.f) * .5f, 18.f,
             open ? C::textHi : Mix(C::textLow, C::textHi, hv), 1.8f);

        if (hot && g_in.Clicked()) {
            if (open) {
                g_popup.id = nullptr;
            } else {
                g_popup.fresh = true;
                D2D1_MATRIX_3X2_F m{};
                g_dc->GetTransform(&m);
                g_popup.id = &value;
                g_popup.o = o;
                g_popup.title = label;
                g_popup.x = x * m.m11 + y * m.m21 + m.dx;
                g_popup.y = x * m.m12 + y * m.m22 + m.dy;
            }
        }
    }
    Checkbox(cbX, cbY, value);
}

void Row(float x, float y, float w, const wchar_t* label, bool& value,
         Col* swatchCol, Bind* bind) {
    RowOpts o;
    o.color = swatchCol;
    o.bind = bind;
    Row(x, y, w, label, value, o);
}

void DrawRowPopup() {
    if (!g_popup.id) return;
    const RowOpts& o = g_popup.o;

    float h = 46.f;
    if (o.color) h += 50.f + H_Slider * 3.f + 52.f;
    if (o.bind)  h += 40.f;
    if (o.sel)   h += 54.f;
    if (o.f1)    h += H_Slider;
    if (o.f2)    h += H_Slider;
    h += 10.f;

    const float w = 286.f;
    float px = g_popup.x + 8.f;
    float py = g_popup.y + M::RowH * .5f - h * .5f;
    if (py < 12.f) py = 12.f;
    if (py + h > M::WinH - 12.f) py = M::WinH - 12.f - h;
    if (px + w > M::WinW - 12.f) px = M::WinW - 12.f - w;

    const D2D1_RECT_F box = RXYWH(px, py, w, h);
    FillRR(RXYWH(px + 2.f, py + 4.f, w, h), 14.f, Alpha(Hex(0x000000), 0.35f));
    FillRR(box, 14.f, C::card);
    StrokeRR(box, 14.f, C::lineHard);

    float cy = py + 14.f;
    Fill(RXYWH(px + 16.f, cy + 4.f, 3.f, 14.f), C::accent);
    Txt(g_popup.title.c_str(), RXYWH(px + 28.f, cy, w - 60.f, 22.f), f14.Get(), C::textHi);
    D2D1_RECT_F xr = RXYWH(px + w - 34.f, cy - 2.f, 24.f, 24.f);
    Icon(IC_X, xr.left + 5.f, xr.top + 5.f, 14.f, Hit(xr) ? C::textHi : C::textLow, 2.f);
    if (Hit(xr) && g_in.Clicked()) { g_popup.id = nullptr; return; }
    cy += 32.f;

    const float ix = px + 16.f, iw = w - 32.f;

    if (o.color) {
        D2D1_RECT_F pv = RXYWH(ix, cy, iw, 40.f);
        FillRR(pv, 10.f, *o.color);
        StrokeRR(pv, 10.f, C::lineHard);
        wchar_t hex[16];
        HexOf(*o.color, hex, 16);
        const float lum = o.color->r * .299f + o.color->g * .587f + o.color->b * .114f;
        Txt(hex, RXYWH(pv.left, pv.top, iw - 12.f, 40.f), f13.Get(),
            lum > .55f ? C::onAccent : C::textHi, AL_R);
        cy += 50.f;

        Slider(ix, cy, iw, L"Red", o.color->r, 0.f, 1.f, L"%.0f", 255.f);  cy += H_Slider;
        Slider(ix, cy, iw, L"Green", o.color->g, 0.f, 1.f, L"%.0f", 255.f); cy += H_Slider;
        Slider(ix, cy, iw, L"Blue", o.color->b, 0.f, 1.f, L"%.0f", 255.f);  cy += H_Slider;

        const float cw = (iw - 5.f * 6.f) / 6.f;
        for (int i = 0; i < 12; ++i) {
            const float sx = ix + (i % 6) * (cw + 6.f);
            const float sy = cy + (i / 6) * 22.f;
            D2D1_RECT_F r = RXYWH(sx, sy, cw, 16.f);
            FillRR(r, 5.f, kPresets[i]);
            StrokeRR(r, 5.f, Hit(r) ? C::textMid : C::lineHard);
            if (Hit(r) && g_in.Clicked()) {
                const float a = o.color->a;
                *o.color = kPresets[i];
                o.color->a = a;
            }
        }
        cy += 52.f;
    }

    if (o.bind) {
        Txt(L"Tuş", RXYWH(ix, cy, 80.f, 26.f), f14.Get(), C::textMid);
        BindChip(ix + iw - BindChipW(*o.bind) - 86.f, cy + 1.f, *o.bind);
        const wchar_t* mode = o.bind->mode ? L"Toggle" : L"Hold";
        D2D1_RECT_F mr = RXYWH(ix + iw - 78.f, cy, 78.f, 26.f);
        const bool mhot = Hit(mr);
        FillRR(mr, 7.f, mhot ? Alpha(C::white, 0.08f) : C::input);
        StrokeRR(mr, 7.f, C::lineHard);
        Txt(mode, mr, f12.Get(), o.bind->vk ? C::accent : C::textLow, AL_C);
        if (mhot && g_in.Clicked()) o.bind->mode ^= 1;
        cy += 40.f;
    }

    if (o.sel && o.items && o.itemCount > 0) {
        Txt(o.selLabel ? o.selLabel : L"Tip", RXYWH(ix, cy, iw, 20.f), f13.Get(), C::textMid);
        D2D1_RECT_F sb = RXYWH(ix, cy + 22.f, iw, 30.f);
        const bool shot = Hit(sb);
        if (shot && g_in.Clicked())  *o.sel = (*o.sel + 1) % o.itemCount;
        if (shot && g_in.RClicked()) *o.sel = (*o.sel + o.itemCount - 1) % o.itemCount;
        FillRR(sb, 8.f, shot ? Alpha(C::white, 0.07f) : C::input);
        StrokeRR(sb, 8.f, C::lineHard);
        Txt(o.items[*o.sel % o.itemCount], RXYWH(sb.left + 12.f, sb.top, iw - 40.f, 30.f),
            f13.Get(), C::textHi);
        Icon(IC_CHEVRON, sb.right - 26.f, sb.top + 8.f, 14.f, C::textLow, 2.f);
        cy += 54.f;
    }

    if (o.f1) { Slider(ix, cy, iw, o.f1Label, *o.f1, o.f1Min, o.f1Max, o.f1Fmt, o.f1Scale); cy += H_Slider; }
    if (o.f2) { Slider(ix, cy, iw, o.f2Label, *o.f2, o.f2Min, o.f2Max, o.f2Fmt, o.f2Scale); cy += H_Slider; }

    if (g_popup.fresh) g_popup.fresh = false;
    else if (g_in.Clicked() && !Hit(box)) g_popup.id = nullptr;
}

void Slider(float x, float y, float w, const wchar_t* label,
            float& value, float vmin, float vmax, const wchar_t* fmt, float dispScale) {
    const float headY = y + 8.f;
    wchar_t buf[40];
    swprintf_s(buf, fmt, value * dispScale);
    Txt(label, RXYWH(x, headY, w - 100.f, 20.f), f15.Get(), C::textHi);
    Txt(buf, RXYWH(x + w - 130.f, headY, 130.f, 20.f), f15.Get(), C::textHi, AL_R);

    const float trackY = headY + 34.f;
    D2D1_RECT_F hitR = RXYWH(x, trackY - 9.f, w, 24.f);
    float t = (value - vmin) / (vmax - vmin);
    if (t < 0) t = 0; if (t > 1) t = 1;

    if (Hit(hitR) && g_in.Clicked()) g_hotSlider = &value;
    const bool active = (g_hotSlider == &value);
    if (active) {
        if (g_in.down) {
            t = (g_in.x - x) / w;
            if (t < 0) t = 0; if (t > 1) t = 1;
            value = vmin + t * (vmax - vmin);
        } else g_hotSlider = nullptr;
    }
    float& hv = Anim(&value);
    Approach(hv, (Hit(hitR) || active) ? 1.f : 0.f, 16.f);

    FillRR(RXYWH(x, trackY, w, 6.f), 3.f, C::track);
    if (t > 0.01f)
        FillRR(RXYWH(x, trackY, w * t, 6.f), 3.f, Mix(C::trackFill, C::accent, hv));
    const float kr = 6.f + hv * 1.5f;
    Circle(x + w * t, trackY + 3.f, kr + 3.f, Alpha(C::accent, 0.18f * hv));
    Circle(x + w * t, trackY + 3.f, kr, C::white);
}

void Dropdown(float x, float y, float w, const wchar_t* label,
              int& index, const wchar_t* const* items, int count) {
    Txt(label, RXYWH(x, y + 6.f, w, 20.f), f15.Get(), C::textHi);
    D2D1_RECT_F box = RXYWH(x, y + 36.f, w, 46.f);
    const bool hot = Hit(box);
    if (hot && g_in.Clicked())  index = (index + 1) % count;
    if (hot && g_in.RClicked()) index = (index + count - 1) % count;

    float& hv = Anim(&index);
    Approach(hv, hot ? 1.f : 0.f, 16.f);

    FillRR(box, 10.f, Mix(C::input, Hex(0x20202a), hv));
    StrokeRR(box, 10.f, Mix(C::lineSoft, C::lineHard, hv));
    Txt(items[index], RXYWH(box.left + 16.f, box.top, w - 48.f, 46.f), f15.Get(), C::textHi);
    Icon(IC_CHEVRON, box.right - 32.f, box.top + 14.f, 18.f, Mix(C::textLow, C::textMid, hv), 2.f);
}

bool Button(float x, float y, float w, float h, const wchar_t* label, bool accent, IconId ic) {
    D2D1_RECT_F r = RXYWH(x, y, w, h);
    const bool hot = Hit(r);
    float& hv = Anim((const char*)label + (int)x);
    Approach(hv, hot ? 1.f : 0.f, 16.f);

    Col fg;
    if (accent) {
        FillRR(r, 10.f, Mix(Hex(0xD78DA3), C::accent, hv));
        if (hv > 0.01f) FillRR(r, 10.f, Alpha(C::white, 0.05f * hv));
        fg = C::onAccent;
    } else {
        FillRR(r, 10.f, Mix(C::input, Hex(0x23232b), hv));
        StrokeRR(r, 10.f, Mix(C::lineHard, C::textLow, hv * .6f));
        fg = Mix(C::textHi, C::white, hv);
    }

    if (ic == IC_NONE) {
        Txt(label, r, f14.Get(), fg, AL_C);
    } else {
        const float is = 15.f;
        const float tw = TextW(label, f14.Get());
        const float sx = x + (w - (is + 9.f + tw)) * .5f;
        Icon(ic, sx, y + (h - is) * .5f, is, fg, 2.2f);
        Txt(label, RXYWH(sx + is + 9.f, y, tw + 6.f, h), f14.Get(), fg);
    }
    return hot && g_in.Clicked();
}

bool ListRow(float x, float y, float w, float h, bool selected) {
    D2D1_RECT_F r = RXYWH(x, y, w, h);
    const bool hot = Hit(r);
    float& hv = Anim((const char*)&g_cy + (int)(y * 13.f) + (int)x);
    Approach(hv, (hot && !selected) ? 1.f : 0.f, 18.f);
    if (selected) {
        FillRR(r, 10.f, C::input);
        StrokeRR(r, 10.f, C::lineHard);
        Fill(RXYWH(x + 1.f, y + h * .25f, 2.f, h * .5f), C::accent);
    } else if (hv > 0.01f) {
        FillRR(r, 10.f, Alpha(C::white, 0.035f * hv));
    }
    return hot && g_in.Clicked();
}

void MiniBar(float x, float y, float w, float h, float t, const Col& c) {
    if (t < 0) t = 0; if (t > 1) t = 1;
    FillRR(RXYWH(x, y, w, h), h * .5f, C::track);
    if (t > 0.01f) FillRR(RXYWH(x, y, w * t, h), h * .5f, c);
}

void Field(float x, float y, float w, const wchar_t* label, const wchar_t* value) {
    Txt(label, RXYWH(x, y + 6.f, w, 20.f), f15.Get(), C::textHi);
    D2D1_RECT_F b = RXYWH(x, y + 36.f, w, 46.f);
    FillRR(b, 10.f, C::input);
    StrokeRR(b, 10.f, C::lineSoft);
    Txt(value, RXYWH(b.left + 16.f, b.top, w - 32.f, 46.f), f15.Get(), C::textHi);
}

void HexOf(const Col& c, wchar_t* out, size_t n) {
    swprintf_s(out, n, L"#%02X%02X%02X",
               (int)(c.r * 255.f + .5f), (int)(c.g * 255.f + .5f), (int)(c.b * 255.f + .5f));
}

// ------------------------------------------------------------ kart / kolon --
void GroupHeader(float x, float y, float w, const wchar_t* title) {
    D2D1_RECT_F r = RXYWH(x, y, w, 56.f);
    FillRR(r, 14.f, C::card);
    StrokeRR(r, 14.f, C::lineSoft);
    Fill(RXYWH(x + 18.f, y + 22.f, 3.f, 12.f), C::accent);
    Txt(title, RXYWH(x + 30.f, y, w - 70.f, 56.f), f16.Get(), C::textHi);
    Icon(IC_CHEVRON, x + w - 36.f, y + 19.f, 18.f, C::textLow, 2.f);
}
void Group(Stack& s, const wchar_t* title) {
    GroupHeader(s.x, s.y, s.w, title);
    s.y += 72.f;
}
void CardOpen(Stack& s, const wchar_t* title, float contentH) {
    const float h = M::CardPadY * 2.f + H_Header + contentH;
    FillRR(RXYWH(s.x, s.y, s.w, h), M::CardR, C::card);
    StrokeRR(RXYWH(s.x, s.y, s.w, h), M::CardR, C::lineSoft);
    SectionHeader(s.x + M::CardPadX, s.y + M::CardPadY, s.w - M::CardPadX * 2.f, title);
    g_cx = s.x + M::CardPadX;
    g_cy = s.y + M::CardPadY + H_Header;
    g_cw = s.w - M::CardPadX * 2.f;
    g_cardH = h;
}
void CardClose(Stack& s) { s.y += g_cardH + 16.f; }

void R_(const wchar_t* l, bool& v, Col* sw, Bind* b) {
    Row(g_cx, g_cy, g_cw, l, v, sw, b);
    g_cy += H_Row;
}
void R_(const wchar_t* l, bool& v, const RowOpts& o) {
    Row(g_cx, g_cy, g_cw, l, v, o);
    g_cy += H_Row;
}
void S_(const wchar_t* l, float& v, float a, float b, const wchar_t* fmt, float ds) {
    Slider(g_cx, g_cy, g_cw, l, v, a, b, fmt, ds);
    g_cy += H_Slider;
}
void D_(const wchar_t* l, int& i, const wchar_t* const* it, int n) {
    Dropdown(g_cx, g_cy, g_cw, l, i, it, n);
    g_cy += H_Dropdown;
}
