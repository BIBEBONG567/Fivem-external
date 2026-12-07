// Vortex — D3D11 + Direct2D/DirectWrite, DirectComposition şeffaf pencereler.
// Üç pencere: menü, önizleme, watermark. Hepsi aynı D2D cihazını paylaşır.
//
// Derleme: build.bat
// Tuşlar: menü aç/kapa atanabilir (varsayılan DEL), END çıkış.

#include "core.h"
#include "config.h"
#include "widgets.h"
#include "screens.h"
#include "preview.h"
#include "cat.h"
#include "fivem/esp.h"
#include "fivem/silent.h"
#include <mmsystem.h>
#include <cstdio>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dcomp.lib")
#pragma comment(lib, "pdh.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "winmm.lib")

// --------------------------------------------------------- composition --
struct CompWindow {
    HWND hwnd = nullptr;
    ComPtr<IDXGISwapChain1>        swap;
    ComPtr<ID2D1Bitmap1>           target;
    ComPtr<IDCompositionTarget>    ct;
    ComPtr<IDCompositionVisual>    vis;
    int w = 0, h = 0;
};
static CompWindow g_menu, g_wm;

static bool CompBind(CompWindow& cw, int w, int h) {
    ComPtr<IDXGIDevice>  dev;     g_d3d.As(&dev);
    ComPtr<IDXGIAdapter> adapter; dev->GetAdapter(&adapter);
    ComPtr<IDXGIFactory2> factory; adapter->GetParent(IID_PPV_ARGS(&factory));

    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = w; sd.Height = h;
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    sd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    sd.SampleDesc.Count = 1;
    if (FAILED(factory->CreateSwapChainForComposition(g_d3d.Get(), &sd, nullptr, &cw.swap)))
        return false;

    ComPtr<IDXGISurface> surf;
    cw.swap->GetBuffer(0, IID_PPV_ARGS(&surf));
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
    if (FAILED(g_dc->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &cw.target))) return false;

    if (FAILED(g_comp->CreateTargetForHwnd(cw.hwnd, TRUE, &cw.ct))) return false;
    g_comp->CreateVisual(&cw.vis);
    cw.vis->SetContent(cw.swap.Get());
    cw.ct->SetRoot(cw.vis.Get());
    g_comp->Commit();
    cw.w = w; cw.h = h;
    return true;
}

static bool CompResize(CompWindow& cw, int w, int h) {
    if (w == cw.w && h == cw.h && cw.target) return true;
    g_dc->SetTarget(nullptr);
    cw.target.Reset();
    if (FAILED(cw.swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0))) return false;
    ComPtr<IDXGISurface> surf;
    cw.swap->GetBuffer(0, IID_PPV_ARGS(&surf));
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
    if (FAILED(g_dc->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &cw.target))) return false;
    cw.w = w; cw.h = h;
    return true;
}

// -------------------------------------------------------------- durum ----
static int  g_nav = 1, g_tab = 0;
static int  g_pageKey = -1;
static float g_pageT = 1.f;
static RectAnim g_navHl{}, g_tabHl{};
static float g_scroll[12][6]{}, g_scrollTarget[12][6]{}, g_contentH[12][6]{};
static bool g_dragging = false;
static POINT g_dragAnchor{};

// =============================================================== MENÜ ====
static void NavButton(const D2D1_RECT_F& r, IconId ic, const wchar_t* label, int idx, bool vertical) {
    const bool active = (g_nav == idx);
    const bool hot = Hit(r);
    if (hot && g_in.Clicked() && !active) {
        g_nav = idx;
        g_tab = 0;
    }
    float& hv = Anim(label);
    Approach(hv, hot ? 1.f : 0.f, 16.f);
    if (!active && hv > 0.01f) FillRR(r, 12.f, Alpha(C::white, 0.03f * hv));

    const Col ic_c = active ? C::accent : Mix(C::textMid, C::textHi, hv);
    const Col tx_c = active ? C::textHi : Mix(C::textMid, C::textHi, hv);
    const float rh = r.bottom - r.top;
    if (vertical) {
        Icon(ic, r.left + 15.f, r.top + (rh - 20.f) * .5f + 1.f, 20.f, ic_c);
        Txt(label, RXYWH(r.left + 49.f, r.top, r.right - r.left - 60.f, rh), f15.Get(), tx_c);
    } else {
        const float tw = TextW(label, f15.Get());
        const float sx = r.left + (r.right - r.left - (19.f + 9.f + tw)) * .5f;
        Icon(ic, sx, r.top + (rh - 19.f) * .5f + 1.5f, 19.f, ic_c);
        Txt(label, RXYWH(sx + 28.f, r.top, tw + 10.f, rh), f15.Get(), tx_c);
    }
}

static void TabButton(const D2D1_RECT_F& r, IconId ic, const wchar_t* label, int idx) {
    const bool active = (g_tab == idx);
    const bool hot = Hit(r);
    if (hot && g_in.Clicked()) g_tab = idx;
    float& hv = Anim((const char*)label + 1);
    Approach(hv, hot ? 1.f : 0.f, 16.f);
    if (!active && hv > 0.01f) FillRR(r, 12.f, Alpha(C::white, 0.025f * hv));

    const float is = 18.f, gap = 9.f;
    const float tw = TextW(label, f15.Get());
    const float rh = r.bottom - r.top;
    const float sx = r.left + (r.right - r.left - (is + gap + tw)) * .5f;
    Icon(ic, sx, r.top + (rh - is) * .5f + 1.5f, is, active ? C::accent : Mix(C::textMid, C::textHi, hv));
    Txt(label, RXYWH(sx + is + gap, r.top, tw + 10.f, rh), f15.Get(),
        active ? C::textHi : Mix(C::textMid, C::textHi, hv));
}

static void Brand(float x, float y, bool compact) {
    LogoV(x, y + 2.f, 34.f, C::white);
    Txt(L"VORTEX", RXYWH(x + 46.f, y + 1.f, 180.f, 24.f), f19.Get(), C::textHi, AL_L, 2.6f);
    if (!compact)
        Txt(L"EXECUTOR", RXYWH(x + 47.f, y + 24.f, 180.f, 16.f), f11.Get(), C::textLow, AL_L, 2.2f);
}

static void RailToggle(float x, float y) {
    D2D1_RECT_F r = RXYWH(x, y, 36.f, 36.f);
    const bool hot = Hit(r);
    if (hot && g_in.Clicked()) {
        g_cfg.railPos ^= 1;
        g_navHl.init = false;
    }
    float& hv = Anim(&g_cfg.railPos);
    Approach(hv, hot ? 1.f : 0.f, 16.f);
    FillRR(r, 10.f, Mix(C::input, Hex(0x23232b), hv));
    StrokeRR(r, 10.f, Mix(C::lineSoft, C::lineHard, hv));
    Icon(IC_RAIL, x + 8.f, y + 8.f, 20.f, Mix(C::textMid, C::accent, hv));
}

static void MenuKeyBlock(float x, float y, float) {
    Icon(IC_KEY, x, y + 3.f, 18.f, C::accent, 1.8f);
    const float lw = TextW(L"MENU", f12.Get());
    Txt(L"MENU", RXYWH(x + 26.f, y, lw + 6.f, 24.f), f12.Get(), C::textMid, AL_L, 0.8f);
    BindChip(x + 26.f + lw + 16.f, y, g_cfg.kMenu);
}

static const struct { IconId ic; const wchar_t* t; } NAV[] = {
    { IC_AIM,      L"Aim Assist" },
    { IC_VISUALS,  L"Visuals"    },
    { IC_RADAR,    L"Radar"      },
    { IC_PLAYER,   L"Player"     },
    { IC_VEHICLE,  L"Vehicle"    },
    { IC_SETTINGS, L"Settings"   },
};
constexpr int NAV_N = 6;

static void DrawMenuWindow() {
    const float W = M::WinW, H = M::WinH;

    FillRR(RXYWH(0, 0, W, H), M::WinR, C::menu);

    if (g_cfg.sStars) {
        ComPtr<ID2D1RoundedRectangleGeometry> geo;
        g_d2dFactory->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(RXYWH(0, 0, W, H), M::WinR, M::WinR), &geo);
        ComPtr<ID2D1Layer> layer;
        g_dc->CreateLayer(nullptr, &layer);
        g_dc->PushLayer(D2D1::LayerParameters(RXYWH(0, 0, W, H), geo.Get()), layer.Get());
        StarsDraw(W, H);
        g_dc->PopLayer();
    }

    const bool bottom = (g_cfg.railPos == 1);
    float mx, my, mw, mh;

    // ------------------------------------------------------------- rail --
    if (!bottom) {
        ComPtr<ID2D1RoundedRectangleGeometry> geo;
        g_d2dFactory->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(RXYWH(0, 0, W, H), M::WinR, M::WinR), &geo);
        ComPtr<ID2D1Layer> layer;
        g_dc->CreateLayer(nullptr, &layer);
        g_dc->PushLayer(D2D1::LayerParameters(RXYWH(0, 0, M::RailW, H), geo.Get()), layer.Get());
        Fill(RXYWH(0, 0, M::RailW, H), Alpha(C::rail, 0.96f));
        g_dc->PopLayer();
        Fill(RXYWH(M::RailW, 0, 1.f, H), C::lineSoft);

        Brand(M::RailPad + 8.f, 26.f, false);

        const float nx = M::RailPad, nw = M::RailW - M::RailPad * 2.f;
        float ny = 126.f;
        D2D1_RECT_F rects[NAV_N];
        for (int i = 0; i < NAV_N; ++i) { rects[i] = RXYWH(nx, ny, nw, 44.f); ny += 49.f; }
        ApproachRect(g_navHl, rects[g_nav], 22.f);
        FillRR(RXYWH(g_navHl.x, g_navHl.y, g_navHl.w, g_navHl.h), 12.f, C::input);
        StrokeRR(RXYWH(g_navHl.x, g_navHl.y, g_navHl.w, g_navHl.h), 12.f, C::lineSoft);
        Fill(RXYWH(g_navHl.x + 1.f, g_navHl.y + 12.f, 2.f, 20.f), C::accent);
        for (int i = 0; i < NAV_N; ++i) NavButton(rects[i], NAV[i].ic, NAV[i].t, i, true);

        RailToggle(M::RailPad + 4.f, H - 150.f);
        Fill(RXYWH(M::RailPad, H - 96.f, nw, 1.f), C::lineSoft);
        MenuKeyBlock(M::RailPad + 6.f, H - 70.f, nw);

        mx = M::RailW + M::PadX;
        my = M::PadY;
        mw = W - M::RailW - M::PadX * 2.f;
        mh = H - M::PadY * 2.f;
    } else {
        const float ry = H - M::RailH;
        ComPtr<ID2D1RoundedRectangleGeometry> geo;
        g_d2dFactory->CreateRoundedRectangleGeometry(
            D2D1::RoundedRect(RXYWH(0, 0, W, H), M::WinR, M::WinR), &geo);
        ComPtr<ID2D1Layer> layer;
        g_dc->CreateLayer(nullptr, &layer);
        g_dc->PushLayer(D2D1::LayerParameters(RXYWH(0, ry, W, H), geo.Get()), layer.Get());
        Fill(RXYWH(0, ry, W, M::RailH), Alpha(C::rail, 0.96f));
        g_dc->PopLayer();
        Fill(RXYWH(0, ry, W, 1.f), C::lineSoft);

        Brand(24.f, ry + 20.f, true);
        Fill(RXYWH(224.f, ry + 18.f, 1.f, M::RailH - 36.f), C::lineSoft);

        const float navStart = 236.f;
        float sumText = 0.f;
        for (int i = 0; i < NAV_N; ++i) sumText += TextW(NAV[i].t, f15.Get());
        const float avail = W - navStart - 352.f;   // sağdaki tuş bloğu + rail düğmesi
        float pad = (avail - sumText - 6.f * (NAV_N - 1)) / NAV_N;
        if (pad < 30.f) pad = 30.f;
        if (pad > 64.f) pad = 64.f;

        float nx = navStart;
        D2D1_RECT_F rects[NAV_N];
        for (int i = 0; i < NAV_N; ++i) {
            const float w = TextW(NAV[i].t, f15.Get()) + pad;
            rects[i] = RXYWH(nx, ry + 16.f, w, 46.f);
            nx += w + 6.f;
        }
        ApproachRect(g_navHl, rects[g_nav], 22.f);
        FillRR(RXYWH(g_navHl.x, g_navHl.y, g_navHl.w, g_navHl.h), 12.f, C::input);
        StrokeRR(RXYWH(g_navHl.x, g_navHl.y, g_navHl.w, g_navHl.h), 12.f, C::lineSoft);
        Fill(RXYWH(g_navHl.x + g_navHl.w * .25f, g_navHl.y + g_navHl.h - 3.f,
                   g_navHl.w * .5f, 2.f), C::accent);
        for (int i = 0; i < NAV_N; ++i) NavButton(rects[i], NAV[i].ic, NAV[i].t, i, false);

        MenuKeyBlock(W - 310.f, ry + 27.f, 200.f);
        RailToggle(W - 64.f, ry + 21.f);

        mx = M::PadX;
        my = M::PadY;
        mw = W - M::PadX * 2.f;
        mh = H - M::RailH - M::PadY * 2.f;
    }

    // --------------------------------------------------------- tab bar --
    int tabCount = 0;
    const TabDef* tabs = TabsFor(g_nav, tabCount);
    if (g_tab >= tabCount) g_tab = 0;
    {
        D2D1_RECT_F tb = RXYWH(mx, my, mw, M::TabH);
        FillRR(tb, M::TabR, Alpha(C::panel, 0.92f));
        StrokeRR(tb, M::TabR, C::lineSoft);
        const float tw = (mw - 12.f - 6.f * (tabCount - 1)) / tabCount;
        float tx = mx + 6.f;
        D2D1_RECT_F rects[8];
        for (int i = 0; i < tabCount; ++i) { rects[i] = RXYWH(tx, my + 6.f, tw, 48.f); tx += tw + 6.f; }
        ApproachRect(g_tabHl, rects[g_tab], 24.f);
        FillRR(RXYWH(g_tabHl.x, g_tabHl.y, g_tabHl.w, g_tabHl.h), 12.f, C::input);
        Fill(RXYWH(g_tabHl.x + g_tabHl.w * .3f, g_tabHl.y + g_tabHl.h - 2.f,
                   g_tabHl.w * .4f, 2.f), C::accent);
        for (int i = 0; i < tabCount; ++i) TabButton(rects[i], tabs[i].ic, tabs[i].name, i);
    }

    // --------------------------------------------------------- içerik --
    const float by = my + M::TabH + M::Gap;
    const float bh = mh - M::TabH - M::Gap;
    const float colW = (mw - M::Gap) * .5f;

    const int key = g_nav * 16 + g_tab;
    if (key != g_pageKey) { g_pageKey = key; g_pageT = 0.f; }
    g_pageT += g_dt * 5.0f;
    if (g_pageT > 1.f) g_pageT = 1.f;

    const float e = g_cfg.sAnimations ? EaseOut(g_pageT) : 1.f;
    const float dy = (1.f - e) * 18.f;

    float& sc = g_scroll[g_nav][g_tab];
    float& tg = g_scrollTarget[g_nav][g_tab];
    const float maxSc = (g_contentH[g_nav][g_tab] > bh) ? (g_contentH[g_nav][g_tab] - bh) : 0.f;
    if (tg < 0.f) tg = 0.f;
    if (tg > maxSc) tg = maxSc;
    Approach(sc, tg, 20.f);
    if (sc < 0.f) sc = 0.f;

    const float shift = dy - sc;

    g_dc->PushAxisAlignedClip(RXYWH(mx - 8.f, by - 6.f, mw + 16.f, bh + 12.f),
                              D2D1_ANTIALIAS_MODE_ALIASED);
    ComPtr<ID2D1Layer> page;
    g_dc->CreateLayer(nullptr, &page);
    g_dc->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), nullptr,
                    D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::IdentityMatrix(),
                    0.15f + 0.85f * e), page.Get());
    g_dc->SetTransform(D2D1::Matrix3x2F::Translation(0.f, shift));
    g_in.y -= shift;

    Stack L{ mx, by, colW }, R{ mx + colW + M::Gap, by, colW };
    ScreenDraw(g_nav, g_tab, L, R);
    g_contentH[g_nav][g_tab] = (L.y > R.y ? L.y : R.y) - by;

    g_in.y += shift;
    g_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    g_dc->PopLayer();
    g_dc->PopAxisAlignedClip();

    if (maxSc > 1.f) {
        const float trackH = bh - 8.f;
        const float thumbH = trackH * (bh / g_contentH[g_nav][g_tab]);
        const float ty = by + 4.f + (trackH - thumbH) * (sc / maxSc);
        FillRR(RXYWH(mx + mw + 2.f, by + 4.f, 3.f, trackH), 2.f, Alpha(C::white, 0.04f));
        FillRR(RXYWH(mx + mw + 2.f, ty, 3.f, thumbH), 2.f, Alpha(C::accent, 0.55f));
    }

    CatTick(W, bottom ? (H - M::RailH - 14.f) : (H - 26.f), bottom ? 24.f : M::RailW + 24.f);

    DrawRowPopup();

    if (g_pickRequest) {
        ColorsSelect(g_pickRequest);
        g_pickRequest = nullptr;
        g_nav = 1;
        g_tab = 1;
    }
    StrokeRR(RXYWH(0, 0, W, H), M::WinR, C::lineHard);
}

// ============================================================ YAN PANEL ==
// Menünün sağına yapışan ayrı pencere: Visuals'ta ESP önizlemesi,
// Aim Assist'te kemik seçici.

static CompWindow g_side;
static Input      g_sideIn;
static POINT      g_sideOff = { (int)M::WinW + 16, 0 };
static bool       g_sideDrag = false;
static POINT      g_sideAnchor{};
static const int  SIDE_W = 324, SIDE_H = (int)M::WinH;

static LRESULT CALLBACK SideProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SETCURSOR:
        // Menü kapalıyken imleci asla elleme: oyunun NUI imleci (envanter vb.)
        // bizim SetCursor(nullptr)'ımız yüzünden kayboluyordu.
        if (!g_visible) break;
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        return TRUE;
    case WM_MOUSEMOVE:
        g_sideIn.x = (float)GET_X_LPARAM(l);
        g_sideIn.y = (float)GET_Y_LPARAM(l);
        if (g_sideDrag) {
            POINT p; GetCursorPos(&p);
            SetWindowPos(h, nullptr, p.x - g_sideAnchor.x, p.y - g_sideAnchor.y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            RECT mr, sr;
            GetWindowRect(g_hwnd, &mr);
            GetWindowRect(h, &sr);
            g_sideOff.x = sr.left - mr.left;
            g_sideOff.y = sr.top - mr.top;
        }
        return 0;
    case WM_LBUTTONDOWN:
        g_sideIn.down = true;
        g_sideIn.x = (float)GET_X_LPARAM(l);
        g_sideIn.y = (float)GET_Y_LPARAM(l);
        if (g_sideIn.y < 58.f) {
            RECT wr; GetWindowRect(h, &wr);
            POINT p; GetCursorPos(&p);
            g_sideAnchor.x = p.x - wr.left;
            g_sideAnchor.y = p.y - wr.top;
            g_sideDrag = true;
            SetCapture(h);
        }
        return 0;
    case WM_LBUTTONUP:
        g_sideIn.down = false;
        if (g_sideDrag) { g_sideDrag = false; ReleaseCapture(); }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void DrawSidePanel() {
    const bool want = g_cfg.previewPanel && g_visible && (g_nav == 0 || g_nav == 1);
    if (!want) {
        if (g_side.hwnd && IsWindowVisible(g_side.hwnd)) ShowWindow(g_side.hwnd, SW_HIDE);
        return;
    }
    RECT mr, sr;
    GetWindowRect(g_hwnd, &mr);
    GetWindowRect(g_side.hwnd, &sr);
    const int tx = mr.left + g_sideOff.x, ty = mr.top + g_sideOff.y;
    if (!g_sideDrag && (sr.left != tx || sr.top != ty))
        SetWindowPos(g_side.hwnd, HWND_TOPMOST, tx, ty, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    if (!IsWindowVisible(g_side.hwnd)) ShowWindow(g_side.hwnd, SW_SHOWNOACTIVATE);

    const Input save = g_in;
    g_in = g_sideIn;

    g_dc->SetTarget(g_side.target.Get());
    g_dc->BeginDraw();
    g_dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    if (g_nav == 1) PanelEsp((float)SIDE_W, (float)SIDE_H);
    else            PanelBones((float)SIDE_W, (float)SIDE_H);
    g_dc->EndDraw();
    g_side.swap->Present(0, 0);
    g_dc->SetTarget(g_menu.target.Get());

    g_sideIn.prevDown = g_sideIn.down;
    g_in = save;
}

// ============================================================= HUD =======
// Oyun üstünde duran tıklanamaz panel yığını: keybind listesi, aktif
// özellikler, seni izleyenler.

static CompWindow g_hud;

static bool  g_hudDrag = false;
static POINT g_hudAnchor{};

static LRESULT CALLBACK HudProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_LBUTTONDOWN: {
        if (!g_visible) return 0;       // HUD yalnızca menü açıkken sürüklenir
        RECT wr; GetWindowRect(h, &wr);
        POINT p; GetCursorPos(&p);
        g_hudAnchor.x = p.x - wr.left;
        g_hudAnchor.y = p.y - wr.top;
        g_hudDrag = true;
        SetCapture(h);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g_hudDrag) {
            POINT p; GetCursorPos(&p);
            g_cfg.hudX = p.x - g_hudAnchor.x;
            g_cfg.hudY = p.y - g_hudAnchor.y;
            SetWindowPos(h, nullptr, g_cfg.hudX, g_cfg.hudY, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (g_hudDrag) { g_hudDrag = false; ReleaseCapture(); }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

struct HudLine { std::wstring left, right; bool on; };

static float HudPanel(float y, float w, const wchar_t* title,
                      const std::vector<HudLine>& lines) {
    const float rowH = 21.f;
    const float h = 34.f + (lines.empty() ? rowH : lines.size() * rowH) + 10.f;
    D2D1_RECT_F r = RXYWH(0, y, w, h);
    FillRR(r, 12.f, Alpha(Hex(0x0B0B0E), 0.82f));
    StrokeRR(r, 12.f, Alpha(C::white, 0.07f));
    Fill(RXYWH(12.f, y + 13.f, 3.f, 11.f), C::accent);
    Txt(title, RXYWH(22.f, y + 8.f, w - 34.f, 20.f), f11caps.Get(), C::textMid, AL_L, 1.1f);

    float ly = y + 32.f;
    if (lines.empty()) {
        Txt(L"—", RXYWH(14.f, ly, w - 28.f, rowH), f12.Get(), C::textLow);
        ly += rowH;
    }
    for (const auto& ln : lines) {
        Txt(ln.left.c_str(), RXYWH(14.f, ly, w - 100.f, rowH), f12.Get(),
            ln.on ? C::textHi : C::textLow);
        if (!ln.right.empty())
            Txt(ln.right.c_str(), RXYWH(14.f, ly, w - 28.f, rowH), f12.Get(),
                ln.on ? C::accent : C::textLow, AL_R);
        ly += rowH;
    }
    return h;
}

static void DrawHud() {
    const bool any = g_cfg.sKeybindList || g_cfg.sActiveFeatures || g_cfg.hudSpectators;
    if (!any) {
        if (g_hud.hwnd && IsWindowVisible(g_hud.hwnd)) ShowWindow(g_hud.hwnd, SW_HIDE);
        return;
    }

    std::vector<HudLine> binds, active, spec;
    const int bc = BindCount();
    for (int i = 0; i < bc; ++i) {
        BindInfo bi = BindAt(i);
        if (!bi.bind || !bi.bind->vk) continue;
        wchar_t key[48];
        KeyName(bi.bind->vk, key, 48);
        binds.push_back({ bi.name, key, *bi.value });
        if (*bi.value) active.push_back({ bi.name, bi.bind->mode ? L"toggle" : L"hold", true });
    }
    if (g_cfg.enableEsp) active.push_back({ L"ESP", L"", true });
    if (g_cfg.rdEnable)  active.push_back({ L"Radar", L"", true });
    const int sc = SpectatorCount();
    for (int i = 0; i < sc; ++i) spec.push_back({ SpectatorName(i), L"watching", true });

    const float w = 236.f;
    float total = 0.f;
    if (g_cfg.sKeybindList)    total += 34.f + (binds.empty() ? 21.f : binds.size() * 21.f) + 10.f + 8.f;
    if (g_cfg.sActiveFeatures) total += 34.f + (active.empty() ? 21.f : active.size() * 21.f) + 10.f + 8.f;
    if (g_cfg.hudSpectators)   total += 34.f + (spec.empty() ? 21.f : spec.size() * 21.f) + 10.f + 8.f;

    const int pw = (int)w + 4, ph = (int)total + 4;
    if (!CompResize(g_hud, pw, ph)) return;

    // köşe seçimi bir ön ayar: seçilince konumu oraya taşır, sonra sürüklenebilir
    const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    static int lastCorner = -1;
    if (lastCorner != g_cfg.hudPos) {
        lastCorner = g_cfg.hudPos;
        g_cfg.hudX = (g_cfg.hudPos == 1 || g_cfg.hudPos == 3) ? sw - pw - 18 : 18;
        g_cfg.hudY = (g_cfg.hudPos >= 2) ? sh - ph - 60 : 70;
    }
    // tıklanabilirliği InputMode() yönetiyor, burada ellemiyoruz
    if (!g_hudDrag)
        SetWindowPos(g_hud.hwnd, HWND_TOPMOST, g_cfg.hudX, g_cfg.hudY, pw, ph,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
        SetWindowPos(g_hud.hwnd, HWND_TOPMOST, 0, 0, pw, ph,
                     SWP_NOMOVE | SWP_NOACTIVATE | SWP_SHOWWINDOW);

    g_dc->SetTarget(g_hud.target.Get());
    g_dc->BeginDraw();
    g_dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    float y = 0.f;
    if (g_cfg.sKeybindList)    y += HudPanel(y, w, L"KEYBINDS", binds) + 8.f;
    if (g_cfg.sActiveFeatures) y += HudPanel(y, w, L"ACTIVE", active) + 8.f;
    if (g_cfg.hudSpectators)   y += HudPanel(y, w, L"SPECTATORS", spec) + 8.f;
    g_dc->EndDraw();
    g_hud.swap->Present(0, 0);
    g_dc->SetTarget(g_menu.target.Get());
}

// =========================================================== WATERMARK ===
static float g_fps = 0.f;
static int   g_cpu = -1, g_gpu = -1, g_ram = -1;
static PDH_HQUERY   g_pdhQuery = nullptr;
static PDH_HCOUNTER g_pdhGpu = nullptr;

static void MetricsInit() {
    if (PdhOpenQueryW(nullptr, 0, &g_pdhQuery) != ERROR_SUCCESS) return;
    if (PdhAddEnglishCounterW(g_pdhQuery, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage",
                              0, &g_pdhGpu) != ERROR_SUCCESS)
        g_pdhGpu = nullptr;
    else
        PdhCollectQueryData(g_pdhQuery);
}

static void MetricsUpdate() {
    static double acc = 0;
    static int frames = 0;
    acc += g_dt;
    ++frames;
    if (acc >= 0.4) { g_fps = (float)(frames / acc); acc = 0; frames = 0; }

    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - last < 700) return;
    last = now;

    static ULARGE_INTEGER pi{}, pk{}, pu{};
    FILETIME fi, fk, fu;
    if (GetSystemTimes(&fi, &fk, &fu)) {
        ULARGE_INTEGER i{ fi.dwLowDateTime, fi.dwHighDateTime };
        ULARGE_INTEGER k{ fk.dwLowDateTime, fk.dwHighDateTime };
        ULARGE_INTEGER u{ fu.dwLowDateTime, fu.dwHighDateTime };
        if (pi.QuadPart) {
            const double idle = double(i.QuadPart - pi.QuadPart);
            const double tot = double(k.QuadPart - pk.QuadPart) + double(u.QuadPart - pu.QuadPart);
            if (tot > 0) g_cpu = (int)((1.0 - idle / tot) * 100.0 + 0.5);
        }
        pi = i; pk = k; pu = u;
    }
    MEMORYSTATUSEX ms{ sizeof(ms) };
    if (GlobalMemoryStatusEx(&ms)) g_ram = (int)ms.dwMemoryLoad;

    if (g_pdhGpu && PdhCollectQueryData(g_pdhQuery) == ERROR_SUCCESS) {
        DWORD size = 0, count = 0;
        PdhGetFormattedCounterArrayW(g_pdhGpu, PDH_FMT_DOUBLE, &size, &count, nullptr);
        if (size) {
            std::vector<BYTE> buf(size);
            auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(buf.data());
            if (PdhGetFormattedCounterArrayW(g_pdhGpu, PDH_FMT_DOUBLE, &size, &count, items) == ERROR_SUCCESS) {
                double sum = 0;
                for (DWORD n = 0; n < count; ++n)
                    if (items[n].FmtValue.CStatus == 0) sum += items[n].FmtValue.doubleValue;
                if (sum > 100.0) sum = 100.0;
                g_gpu = (int)(sum + 0.5);
            }
        }
    }
}

static void WmGlyph(int id, float x, float y, const Col& c) {
    const float w = 1.5f;
    switch (id) {
    case 0:
        for (int i = 0; i < 3; ++i)
            Fill(RXYWH(x + i * 4.f, y + 10.f - (i + 1) * 3.f, 2.5f, (i + 1) * 3.f), c);
        break;
    case 1:
        StrokeRR(RXYWH(x, y + 1.f, 12.f, 8.5f), 2.f, c, w);
        Line(x + 6.f, y + 9.5f, x + 6.f, y + 11.5f, c, w);
        Line(x + 3.f, y + 11.5f, x + 9.f, y + 11.5f, c, w);
        break;
    case 2:
        StrokeRR(RXYWH(x + 2.f, y + 2.f, 8.f, 8.f), 1.5f, c, w);
        Line(x + 4.5f, y, x + 4.5f, y + 2.f, c, w);
        Line(x + 7.5f, y, x + 7.5f, y + 2.f, c, w);
        Line(x + 4.5f, y + 10.f, x + 4.5f, y + 12.f, c, w);
        Line(x + 7.5f, y + 10.f, x + 7.5f, y + 12.f, c, w);
        Line(x, y + 4.5f, x + 2.f, y + 4.5f, c, w);
        Line(x, y + 7.5f, x + 2.f, y + 7.5f, c, w);
        Line(x + 10.f, y + 4.5f, x + 12.f, y + 4.5f, c, w);
        Line(x + 10.f, y + 7.5f, x + 12.f, y + 7.5f, c, w);
        break;
    case 3:
        StrokeRR(RXYWH(x, y + 2.f, 12.f, 8.f), 1.5f, c, w);
        Line(x + 4.f, y + 4.f, x + 4.f, y + 8.f, c, w);
        Line(x + 8.f, y + 4.f, x + 8.f, y + 8.f, c, w);
        break;
    case 4:
        CircleStroke(x + 6.f, y + 6.f, 5.2f, c, w);
        Line(x + 6.f, y + 3.2f, x + 6.f, y + 6.2f, c, w);
        Line(x + 6.f, y + 6.2f, x + 8.4f, y + 7.4f, c, w);
        break;
    }
}

struct WmSeg { int icon; std::wstring text; Col tint; };

static void WmBuild(std::vector<WmSeg>& out) {
    wchar_t b[64];
    if (g_cfg.wmFps) {
        // Sahte FPS: aralık içinde yavaşça gezinen bir değer. Sabit sayı
        // yapıştırmak yerine salınım, ekran görüntüsünde doğal duruyor.
        float shown = g_fps;
        if (g_cfg.sFakeFps) {
            float lo = g_cfg.sFakeMin, hi = g_cfg.sFakeMax;
            if (hi < lo) { const float t = lo; lo = hi; hi = t; }
            const float mid = (lo + hi) * .5f, amp = (hi - lo) * .5f;
            shown = mid + amp * sinf(g_time * 0.7f);
        }
        swprintf_s(b, L"%.0f FPS", shown);
        const Col t = shown >= 120.f ? C::textHi : (shown >= 60.f ? Hex(0xFFD37A) : C::red);
        out.push_back({ 0, b, t });
    }
    if (g_cfg.wmGpu) {
        if (g_gpu >= 0) swprintf_s(b, L"%d%% GPU", g_gpu); else wcscpy_s(b, L"-- GPU");
        out.push_back({ 1, b, C::textHi });
    }
    if (g_cfg.wmCpu) {
        if (g_cpu >= 0) swprintf_s(b, L"%d%% CPU", g_cpu); else wcscpy_s(b, L"-- CPU");
        out.push_back({ 2, b, C::textHi });
    }
    if (g_cfg.wmRam) {
        if (g_ram >= 0) swprintf_s(b, L"%d%% RAM", g_ram); else wcscpy_s(b, L"-- RAM");
        out.push_back({ 3, b, C::textHi });
    }
    if (g_cfg.wmClock) {
        SYSTEMTIME t; GetLocalTime(&t);
        swprintf_s(b, L"%02d:%02d", t.wHour, t.wMinute);
        out.push_back({ 4, b, C::textHi });
    }
}

static void DrawWatermark() {
    std::vector<WmSeg> segs;
    WmBuild(segs);
    if (segs.empty()) { ShowWindow(g_wm.hwnd, SW_HIDE); return; }

    const float s = g_cfg.wmSize;
    const float padX = 16.f, gap = 13.f, iconGap = 7.f, h = 36.f;
    const float brandW = 20.f + 9.f + TextW(L"VORTEX", f13.Get()) + 4.f;

    std::vector<float> segW;
    float total = padX + brandW;
    for (auto& sg : segs) {
        const float w = 12.f + iconGap + TextW(sg.text.c_str(), f13.Get());
        segW.push_back(w);
        total += gap + 1.f + gap + w;
    }
    total += padX;

    const int pw = (int)ceilf(total * s), ph = (int)ceilf((h + 6.f) * s);
    if (!CompResize(g_wm, pw, ph)) return;

    const int sw = GetSystemMetrics(SM_CXSCREEN);
    int wx = (sw - pw) / 2;
    if (g_cfg.wmPos == 1) wx = 18;
    if (g_cfg.wmPos == 2) wx = sw - pw - 18;
    SetWindowPos(g_wm.hwnd, HWND_TOPMOST, wx, 12, pw, ph, SWP_NOACTIVATE | SWP_SHOWWINDOW);

    g_dc->SetTarget(g_wm.target.Get());
    g_dc->BeginDraw();
    g_dc->Clear(D2D1::ColorF(0, 0, 0, 0));
    g_dc->SetTransform(D2D1::Matrix3x2F::Scale(s, s));

    D2D1_RECT_F pill = RXYWH(0, 0, total, h);
    {
        D2D1_GRADIENT_STOP gs[2] = {
            { 0.f, D2D1::ColorF(0.09f, 0.09f, 0.11f, 0.88f) },
            { 1.f, D2D1::ColorF(0.03f, 0.03f, 0.04f, 0.88f) }
        };
        ComPtr<ID2D1GradientStopCollection> stops;
        static_cast<ID2D1RenderTarget*>(g_dc.Get())->CreateGradientStopCollection(gs, 2, &stops);
        ComPtr<ID2D1LinearGradientBrush> lg;
        g_dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(0, h)),
            stops.Get(), &lg);
        g_dc->FillRoundedRectangle(D2D1::RoundedRect(pill, h * .5f, h * .5f), lg.Get());
    }
    StrokeRR(pill, h * .5f, Alpha(C::white, 0.10f));
    Line(h * .5f, 0.6f, total - h * .5f, 0.6f, Alpha(C::white, 0.16f), 1.f);

    float x = padX;
    const float cy = h * .5f;
    LogoV(x, cy - 9.f, 18.f, C::accent);
    Txt(L"VORTEX", RXYWH(x + 29.f, 0, 140.f, h), f13.Get(), C::textHi, AL_L, 2.0f);
    x += brandW;

    for (size_t i = 0; i < segs.size(); ++i) {
        x += gap;
        Fill(RXYWH(x, cy - 8.f, 1.f, 16.f), Alpha(C::white, 0.09f));
        x += 1.f + gap;
        WmGlyph(segs[i].icon, x, cy - 6.f, C::textLow);
        Txt(segs[i].text.c_str(), RXYWH(x + 12.f + iconGap, 0, segW[i], h), f13.Get(), segs[i].tint);
        x += segW[i];
    }
    // alt vurgu çizgisi
    {
        const float lw = total - h;
        D2D1_GRADIENT_STOP gs[3] = {
            { 0.f,  D2D1::ColorF(1, 1, 1, 0) },
            { 0.5f, D2(Alpha(C::accent, 0.55f)) },
            { 1.f,  D2D1::ColorF(1, 1, 1, 0) }
        };
        ComPtr<ID2D1GradientStopCollection> stops;
        static_cast<ID2D1RenderTarget*>(g_dc.Get())->CreateGradientStopCollection(gs, 3, &stops);
        ComPtr<ID2D1LinearGradientBrush> lg;
        g_dc->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(h * .5f, 0),
                                                D2D1::Point2F(h * .5f + lw, 0)), stops.Get(), &lg);
        g_dc->FillRectangle(RXYWH(h * .5f, h + 1.f, lw, 2.f), lg.Get());
    }

    g_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    g_dc->EndDraw();
    g_wm.swap->Present(0, 0);
    g_dc->SetTarget(g_menu.target.Get());
}

static LRESULT CALLBACK WmProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    return DefWindowProcW(h, m, w, l);
}

// ============================================================== FONTLAR ==
static std::wstring g_family = L"Inter";
static ComPtr<IDWriteFontCollection1> g_fonts;

static void InitFonts() {
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5),
                        reinterpret_cast<IUnknown**>(g_dw.GetAddressOf()));

    std::vector<std::wstring> files;
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(L"fonts\\*.ttf", &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { files.push_back(L"fonts\\" + std::wstring(fd.cFileName)); } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (!files.empty()) {
        ComPtr<IDWriteFontSetBuilder1> builder;
        if (SUCCEEDED(g_dw->CreateFontSetBuilder(&builder))) {
            wchar_t cwd[MAX_PATH];
            GetCurrentDirectoryW(MAX_PATH, cwd);
            for (auto& f : files) {
                ComPtr<IDWriteFontFile> file;
                const std::wstring full = std::wstring(cwd) + L"\\" + f;
                if (SUCCEEDED(g_dw->CreateFontFileReference(full.c_str(), nullptr, &file)))
                    builder->AddFontFile(file.Get());
            }
            ComPtr<IDWriteFontSet> set;
            if (SUCCEEDED(builder->CreateFontSet(&set)))
                g_dw->CreateFontCollectionFromFontSet(set.Get(), &g_fonts);
        }
    }
    if (!g_fonts) {
        ComPtr<IDWriteFontCollection> sys;
        g_dw->GetSystemFontCollection(&sys, FALSE);
        UINT32 idx = 0;
        BOOL exists = FALSE;
        if (sys) sys->FindFamilyName(L"Inter", &idx, &exists);
        if (!exists) g_family = L"Segoe UI";
    }
    auto mk = [&](float size, DWRITE_FONT_WEIGHT w, ComPtr<IDWriteTextFormat>& out) {
        g_dw->CreateTextFormat(g_family.c_str(), g_fonts.Get(), w, DWRITE_FONT_STYLE_NORMAL,
                               DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &out);
        out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    };
    mk(11.f, DWRITE_FONT_WEIGHT_SEMI_BOLD, f11caps);
    mk(11.f, DWRITE_FONT_WEIGHT_NORMAL, f11);
    mk(12.f, DWRITE_FONT_WEIGHT_MEDIUM, f12);
    mk(13.f, DWRITE_FONT_WEIGHT_MEDIUM, f13);
    mk(14.f, DWRITE_FONT_WEIGHT_MEDIUM, f14);
    mk(15.f, DWRITE_FONT_WEIGHT_NORMAL, f15);
    mk(16.f, DWRITE_FONT_WEIGHT_MEDIUM, f16);
    mk(19.f, DWRITE_FONT_WEIGHT_SEMI_BOLD, f19);

    g_dw->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                           DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                           14.f, L"en-us", &fcode);
    fcode->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    fcode->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
}

// ================================================================= DX ====
static bool InitGraphics() {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                 nullptr, 0, D3D11_SDK_VERSION, &g_d3d, nullptr, nullptr)))
        return false;

    ComPtr<IDXGIDevice> dev;
    g_d3d.As(&dev);

    D2D1_FACTORY_OPTIONS fo{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1),
                                 &fo, (void**)g_d2dFactory.GetAddressOf())))
        return false;
    ComPtr<ID2D1Device> d2dDev;
    if (FAILED(g_d2dFactory->CreateDevice(dev.Get(), &d2dDev))) return false;
    if (FAILED(d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &g_dc))) return false;
    g_dc->SetDpi(96.f, 96.f);
    g_dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    g_dc->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    g_dc->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &g_brush);

    if (FAILED(DCompositionCreateDevice(dev.Get(), IID_PPV_ARGS(&g_comp)))) return false;
    return true;
}

// ========================================================= GİRDİ KİLİDİ ==
// Menü açıkken oyunun girdi görmesini engeller: menüye tıklarken karakter
// ateş etmesin, yürümesin. Odak bizdeyse kanca zaten hiçbir şey yutmaz.

static HHOOK g_hookKey = nullptr;

static bool ShouldSwallowKey() {
    if (!g_visible || !g_cfg.blockInput) return false;
    HWND fg = GetForegroundWindow();
    if (fg == g_hwnd || fg == g_side.hwnd) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == mem::Pid();
}

static LRESULT CALLBACK KeyHook(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && ShouldSwallowKey()) {
        const auto* k = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lp);
        if (k->vkCode != g_cfg.kMenu.vk && k->vkCode != VK_END) return 1;
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

static void HooksEnable(bool on) {
    if (on && !g_hookKey) {
        g_hookKey = SetWindowsHookExW(WH_KEYBOARD_LL, KeyHook, GetModuleHandleW(nullptr), 0);
    } else if (!on && g_hookKey) {
        UnhookWindowsHookEx(g_hookKey);
        g_hookKey = nullptr;
    }
}

// Quantix'teki SetClickThrough ile aynı iş: tek pencereye tıklanabilirliği
// yazar. wantsFocus yalnızca klavye alması gereken pencereler için (menü);
// HUD/watermark/panel kalıcı olarak WS_EX_NOACTIVATE kalır.
static void ClickThrough(HWND h, bool through, bool wantsFocus) {
    if (!h) return;
    const LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    LONG_PTR want;
    if (through) {
        want = ex | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
    } else {
        want = ex & ~(LONG_PTR)WS_EX_TRANSPARENT;
        if (wantsFocus) want &= ~(LONG_PTR)WS_EX_NOACTIVATE;
    }
    if (want == ex) return;
    SetWindowLongPtrW(h, GWL_EXSTYLE, want);
    // FRAMECHANGED olmadan ex-style değişimi bazı sürümlerde hit-test'e
    // işlemiyor: pencere görünmez olduğu halde tıklamayı yutmaya devam ediyor.
    SetWindowPos(h, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                 SWP_FRAMECHANGED);
}

// Stream-proof: WDA_EXCLUDEFROMCAPTURE pencereyi ekran yakalamadan düşürür
// ama kullanıcıya görünür bırakır. Alt-tab gizleme WS_EX_TOOLWINDOW ile.
// İkisi de her karede uygulanıyor ama yalnızca değişince sistem çağrısı var.
static void WindowFlags() {
    static int lastProof = -1, lastHide = -1;
    const int proof = g_cfg.sStreamProof ? 1 : 0;
    const int hide  = g_cfg.sHideAltTab ? 1 : 0;
    if (proof == lastProof && hide == lastHide) return;
    lastProof = proof;
    lastHide = hide;

    HWND all[] = { g_hwnd, g_side.hwnd, g_hud.hwnd, g_wm.hwnd, esp::Window() };
    for (HWND h : all) {
        if (!h) continue;
        SetWindowDisplayAffinity(h, proof ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
        const LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
        const LONG_PTR want = hide ? (ex | WS_EX_TOOLWINDOW) : (ex & ~(LONG_PTR)WS_EX_TOOLWINDOW);
        if (want == ex) continue;
        SetWindowLongPtrW(h, GWL_EXSTYLE, want);
        SetWindowPos(h, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
}

// Her karede çağrılır. Dağınık tek seferlik toggle'lar yüzünden bir pencere
// tıklanabilir kalıp oyunun tüm tıklamalarını yutabiliyordu; artık durum tek
// yerden ve her karede zorlanıyor.
static void InputMode() {
    const bool through = !g_visible;

    ClickThrough(g_hwnd,      through, true);
    ClickThrough(g_side.hwnd, through, false);
    ClickThrough(g_hud.hwnd,  through, false);
    ClickThrough(g_wm.hwnd,   true,    false);

    static bool prev = false;
    if (g_visible == prev) return;
    prev = g_visible;

    if (g_visible) {
        SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        HooksEnable(g_cfg.blockInput);
        return;
    }

    HooksEnable(false);

    // Yakalamayı bırak. SetCapture duruyorken fare mesajlarının tamamı bize
    // gelir, pencere WS_EX_TRANSPARENT olsa bile: oyunda hiçbir yere
    // tıklanmamasının sebebi buydu (HudProc her WM_LBUTTONDOWN'da capture
    // alıyor, menü kapanınca WM_LBUTTONUP'ı hiç görmüyor).
    g_dragging = false;
    g_sideDrag = false;
    g_hudDrag  = false;
    ReleaseCapture();
    g_in.down = g_in.rdown = false;
    g_sideIn.down = false;

    // Odağı oyuna geri ver: ön plan bizde kalırsa FiveM kendi imlecini
    // (envanter/NUI) çizmiyor. SW_HIDE sonrası ön planı Windows seçtiği için
    // handle karşılaştırmak yetmez, process'e bak.
    DWORD fgPid = 0;
    if (HWND fg = GetForegroundWindow()) GetWindowThreadProcessId(fg, &fgPid);
    if (fgPid == 0 || fgPid == GetCurrentProcessId()) {
        if (HWND gw = mem::Window()) {
            if (IsIconic(gw)) ShowWindow(gw, SW_RESTORE);
            SetForegroundWindow(gw);
            SetActiveWindow(gw);
            SetFocus(gw);
        }
    }
}

// ============================================================== WIN32 ====
// Kare sınırlayıcı: hedef FPS'e göre uyur, menü gizliyken ve kullanıcı
// hareketsizken kareyi iyice düşürür.
static ULONGLONG g_lastInput = 0;

static void FrameLimit(const LARGE_INTEGER& start, const LARGE_INTEGER& freq) {
    static const double kRates[5] = { 0.0, 60.0, 120.0, 144.0, 240.0 };
    int li = g_cfg.fpsLimit;
    if (li < 0 || li > 4) li = 0;
    double target = kRates[li];

    // ESP çiziyorsa kare düşürülmez: overlay oyunla birlikte akmalı.
    const esp::Status es = esp::Info();
    const bool espActive = g_cfg.enableEsp && es.resolved && es.entities > 0;
    const bool idle = g_cfg.idleThrottle && (GetTickCount64() - g_lastInput > 2000);
    if (!espActive) {
        if (!g_visible)  target = 20.0;
        else if (idle)   target = (target > 0.0 && target < 30.0) ? target : 30.0;
    }
    if (target <= 0.0) return;

    const double frame = 1.0 / target;
    for (;;) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        const double spent = double(now.QuadPart - start.QuadPart) / double(freq.QuadPart);
        const double left = frame - spent;
        if (left <= 0.0005) break;
        if (left > 0.003) Sleep((DWORD)((left - 0.002) * 1000.0));
        else Sleep(0);
    }
}

static void Frame() {
    static LARGE_INTEGER freq{}, prev{};
    if (!freq.QuadPart) { QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&prev); }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    g_dt = (float)(double(now.QuadPart - prev.QuadPart) / double(freq.QuadPart));
    if (g_dt > 0.1f) g_dt = 0.1f;
    prev = now;
    g_time += g_dt;

    BindsUpdate();
    InputMode();
    WindowFlags();
    if (g_visible && g_cfg.blockInput && !g_hookKey) HooksEnable(true);
    if ((!g_visible || !g_cfg.blockInput) && g_hookKey) HooksEnable(false);
    MetricsUpdate();

    if (g_visible) {
        g_dc->SetTarget(g_menu.target.Get());
        g_dc->BeginDraw();
        g_dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        DrawMenuWindow();
        g_dc->EndDraw();
        g_menu.swap->Present((g_cfg.sVsync && !esp::Info().resolved) ? 1 : 0, 0);
    }
    DrawSidePanel();

    esp::Tick();
    g_dc->SetTarget(g_menu.target.Get());
    if (g_visible) {      // overlay menuyu ortmesin
        SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (g_side.hwnd && IsWindowVisible(g_side.hwnd))
            SetWindowPos(g_side.hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    DrawHud();

    if (g_cfg.wmOn) DrawWatermark();
    else if (g_wm.hwnd && IsWindowVisible(g_wm.hwnd)) ShowWindow(g_wm.hwnd, SW_HIDE);

    g_in.prevDown = g_in.down;
    g_in.prevRdown = g_in.rdown;

    FrameLimit(now, freq);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEMOVE || msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
        msg == WM_KEYDOWN   || msg == WM_CHAR        || msg == WM_MOUSEWHEEL)
        g_lastInput = GetTickCount64();

    switch (msg) {
    case WM_SETCURSOR:
        // Menü kapalıyken imleci bırak: oyun kendi imlecini (envanter/NUI)
        // çizebilsin. Eskiden burada SetCursor(nullptr) vardı.
        if (!g_visible) break;
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        return TRUE;
    case WM_MOUSEMOVE:
        g_in.x = (float)GET_X_LPARAM(lp);
        g_in.y = (float)GET_Y_LPARAM(lp);
        if (g_dragging) {
            POINT p; GetCursorPos(&p);
            SetWindowPos(hwnd, nullptr, p.x - g_dragAnchor.x, p.y - g_dragAnchor.y, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_LBUTTONDOWN: {
        g_in.down = true;
        g_in.x = (float)GET_X_LPARAM(lp);
        g_in.y = (float)GET_Y_LPARAM(lp);
        const bool side = (g_cfg.railPos == 0);
        const bool dragZone = side ? (g_in.y < 100.f && g_in.x < M::RailW) || (g_in.y < 18.f)
                                   : (g_in.y < 18.f) || (g_in.y > M::WinH - M::RailH && g_in.x < 220.f);
        if (dragZone) {
            RECT wr; GetWindowRect(hwnd, &wr);
            POINT p; GetCursorPos(&p);
            g_dragAnchor.x = p.x - wr.left;
            g_dragAnchor.y = p.y - wr.top;
            g_dragging = true;
            SetCapture(hwnd);
        }
        return 0;
    }
    case WM_LBUTTONUP:
        g_in.down = false;
        if (g_dragging) { g_dragging = false; ReleaseCapture(); }
        return 0;
    case WM_MOUSEWHEEL:
        g_scrollTarget[g_nav][g_tab] -= GET_WHEEL_DELTA_WPARAM(wp) * 0.55f;
        return 0;
    case WM_RBUTTONDOWN: g_in.rdown = true;  return 0;
    case WM_RBUTTONUP:   g_in.rdown = false; return 0;
    case WM_XBUTTONDOWN:
        if (BindCapturing())
            BindCaptureKey(GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2);
        return TRUE;
    case WM_MBUTTONDOWN:
        if (BindCapturing()) BindCaptureKey(VK_MBUTTON);
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (BindCapturing()) { BindCaptureKey((unsigned)wp); return 0; }
        if (wp == VK_END) PostQuitMessage(0);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"VortexMenuWnd";
    RegisterClassExW(&wc);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - ((int)M::WinW + 16 + SIDE_W)) / 2;
    if (sx < 0) sx = 0;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - (int)M::WinH) / 2;
    if (sy < 0) sy = 0;

    g_hwnd = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
                             wc.lpszClassName, L"Vortex", WS_POPUP,
                             sx, sy, (int)M::WinW, (int)M::WinH, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 1;
    if (!InitGraphics()) {
        MessageBoxW(nullptr, L"D3D11 / Direct2D başlatılamadı.", L"Vortex", MB_ICONERROR);
        return 1;
    }
    g_menu.hwnd = g_hwnd;
    if (!CompBind(g_menu, (int)M::WinW, (int)M::WinH)) return 1;

    InitFonts();
    PrepareIcons();
    StarsInit();
    CfgEnsureDir();
    CfgLoad(L"default");
    FriendsLoad();

    WNDCLASSEXW mc{ sizeof(mc) };
    mc.lpfnWndProc = WmProc;
    mc.hInstance = hInst;
    mc.lpszClassName = L"VortexWatermarkWnd";
    RegisterClassExW(&mc);
    g_wm.hwnd = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        mc.lpszClassName, L"", WS_POPUP, 0, 12, 520, 48, nullptr, nullptr, hInst, nullptr);
    CompBind(g_wm, 520, 48);

    WNDCLASSEXW hc{ sizeof(hc) };
    hc.lpfnWndProc = HudProc;
    hc.hInstance = hInst;
    hc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    hc.lpszClassName = L"VortexHudWnd";
    RegisterClassExW(&hc);
    g_hud.hwnd = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        hc.lpszClassName, L"", WS_POPUP, 18, 70, 240, 320, nullptr, nullptr, hInst, nullptr);
    CompBind(g_hud, 240, 320);

    WNDCLASSEXW sc{ sizeof(sc) };
    sc.lpfnWndProc = SideProc;
    sc.hInstance = hInst;
    sc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    sc.lpszClassName = L"VortexPanelWnd";
    RegisterClassExW(&sc);
    g_side.hwnd = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        sc.lpszClassName, L"", WS_POPUP, 0, 0, SIDE_W, SIDE_H, nullptr, nullptr, hInst, nullptr);
    CompBind(g_side, SIDE_W, SIDE_H);

    esp::Init(hInst, g_dc.Get(), g_comp.Get(), g_d3d.Get());

    MetricsInit();
    timeBeginPeriod(1);
    g_lastInput = GetTickCount64();

    ShowWindow(g_hwnd, SW_SHOWNA);
    UpdateWindow(g_hwnd);

    MSG msg{};
    while (msg.message != WM_QUIT) {
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }
        Frame();
    }
    HooksEnable(false);
    silent::Restore();
    waveshield::Remove();
    timeEndPeriod(1);
    CfgSave(L"default");
    CoUninitialize();
    return 0;
}
