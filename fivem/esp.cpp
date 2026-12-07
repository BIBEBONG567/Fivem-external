#include "esp.h"
#include "aim.h"
#include "radar.h"
#include "player.h"
#include "weapons.h"
#include "../config.h"
#include "../preview.h"      // BarSlot / TextSlot: önizleme ile aynı yerleşim
#include <dxgi1_2.h>

namespace esp {
namespace {

HWND                           g_hwnd = nullptr;
ComPtr<IDXGISwapChain1>        g_swap;
ComPtr<ID2D1Bitmap1>           g_target;
ComPtr<IDCompositionTarget>    g_ct;
ComPtr<IDCompositionVisual>    g_vis;
ID2D1DeviceContext*            g_ctx = nullptr;
ID3D11Device*                  g_dev = nullptr;
int   g_w = 0, g_h = 0;

game::Snapshot g_snap;
Status         g_status;
ULONGLONG      g_lastRead = 0;
ULONGLONG      g_lastTry = 0;

// Render delay: ESP'yi oyundan N ms geride çizmek için snapshot kuyruğu.
// Gecikme 0'ken kuyruk hiç dolmuyor, kopyalama maliyeti de yok.
struct Delayed { ULONGLONG t; game::Snapshot s; };
std::vector<Delayed> g_delay;

const game::Snapshot& DelayedSnap(ULONGLONG now) {
    const ULONGLONG d = (ULONGLONG)(g_cfg.sRenderDelay > 0.f ? g_cfg.sRenderDelay : 0.f);
    if (!d) { g_delay.clear(); return g_snap; }

    g_delay.push_back({ now, g_snap });
    // Hedef: now-d'den eski olan en yeni kare. Ondan eskileri at.
    size_t keep = 0;
    for (size_t i = 0; i < g_delay.size(); ++i)
        if (now - g_delay[i].t >= d) keep = i;
    if (keep > 0) g_delay.erase(g_delay.begin(), g_delay.begin() + keep);
    if (g_delay.size() > 240) g_delay.erase(g_delay.begin());   // emniyet tavanı
    return (now - g_delay.front().t >= d) ? g_delay.front().s : g_snap;
}

LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcW(h, m, w, l); }

bool Resize(int w, int h) {
    if (w == g_w && h == g_h && g_target) return true;
    if (w <= 0 || h <= 0) return false;
    g_ctx->SetTarget(nullptr);
    g_target.Reset();
    if (FAILED(g_swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0))) return false;
    ComPtr<IDXGISurface> surf;
    g_swap->GetBuffer(0, IID_PPV_ARGS(&surf));
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
    if (FAILED(g_ctx->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &g_target))) return false;
    g_w = w; g_h = h;
    return true;
}

// kutu: ayaktan başa, omuz genişliğine göre
struct Box { float x, y, w, h; bool ok; };

// Kutu kemiklerden çıkarılıyor: tahmini yükseklikten çok daha oturaklı.
Box MakeBox(const game::Entity& e, const game::Snapshot& snap, int sw, int sh) {
    using namespace game;
    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    int n = 0;
    for (int i = 0; i < B_COUNT; ++i) {
        if (!e.boneOk[i]) continue;
        Vec2 p{};
        if (!W2S(snap, e.bones[i], p)) continue;
        if (p.x < minX) minX = p.x;
        if (p.x > maxX) maxX = p.x;
        if (p.y < minY) minY = p.y;
        if (p.y > maxY) maxY = p.y;
        ++n;
    }
    if (n >= 6) {
        const float h = maxY - minY;
        if (h < 4.f || h > (float)sh * 3.f) return { 0, 0, 0, 0, false };
        minY -= h * 0.11f;                 // kafanın üstü
        maxY += h * 0.03f;                 // ayak tabanı
        const float w = maxX - minX;
        const float pad = w * 0.10f + 1.f;
        return { minX - pad, minY, w + pad * 2.f, maxY - minY, true };
    }

    Vec2 head{}, feet{};
    const Vec3 top{ e.pos.x, e.pos.y, e.pos.z + 0.95f };
    const Vec3 bot{ e.pos.x, e.pos.y, e.pos.z - 1.0f };
    if (!W2S(snap, top, head) || !W2S(snap, bot, feet)) return { 0, 0, 0, 0, false };
    const float h = feet.y - head.y;
    if (h < 4.f || h > (float)sh * 2.f) return { 0, 0, 0, 0, false };
    const float w = h * 0.34f;
    return { head.x - w * .5f, head.y, w, h, true };
}

// Bar: koyu zemin + ince dış çizgi + dolguda açılan geçiş + düşük canda parıltı.
static void Bar(const D2D1_RECT_F& bg, float t, const Col& c, bool vertical, float th) {
    if (t < 0.f) t = 0.f;
    if (t > 1.f) t = 1.f;
    const float r = th * .5f;
    FillRR(bg, r, Alpha(Hex(0x05070A), 0.82f));
    StrokeRR(bg, r, Alpha(C::white, 0.18f));

    if (t <= 0.001f) return;
    D2D1_RECT_F fg = bg;
    if (vertical) fg.top = bg.bottom - (bg.bottom - bg.top) * t;
    else          fg.right = bg.left + (bg.right - bg.left) * t;

    const Col hi{ c.r + (1.f - c.r) * 0.45f, c.g + (1.f - c.g) * 0.45f,
                  c.b + (1.f - c.b) * 0.45f, c.a };
    D2D1_GRADIENT_STOP gs[2] = { { 0.f, D2(hi) }, { 1.f, D2(c) } };
    ComPtr<ID2D1GradientStopCollection> stops;
    static_cast<ID2D1RenderTarget*>(g_ctx)->CreateGradientStopCollection(gs, 2, &stops);
    ComPtr<ID2D1LinearGradientBrush> lg;
    g_ctx->CreateLinearGradientBrush(
        D2D1::LinearGradientBrushProperties(
            D2D1::Point2F(fg.left, fg.top),
            vertical ? D2D1::Point2F(fg.left, fg.bottom) : D2D1::Point2F(fg.right, fg.top)),
        stops.Get(), &lg);
    g_ctx->FillRoundedRectangle(D2D1::RoundedRect(fg, r, r), lg.Get());

    // can azaldıkça hafif hale
    if (t < 0.35f) {
        D2D1_RECT_F glow = RXYWH(fg.left - 2.f, fg.top - 2.f,
                                 (fg.right - fg.left) + 4.f, (fg.bottom - fg.top) + 4.f);
        FillRR(glow, r + 2.f, Alpha(c, 0.18f));
    }
    // üstte ince parlaklık
    if (vertical) FillRR(RXYWH(fg.left + th * .25f, fg.top, th * .22f, (fg.bottom - fg.top) * .9f),
                         th * .1f, Alpha(C::white, 0.22f));
    else          FillRR(RXYWH(fg.left, fg.top + th * .25f, (fg.right - fg.left) * .9f, th * .22f),
                         th * .1f, Alpha(C::white, 0.22f));
}

// Bar yuvası → ekran dikdörtgeni. BarSlot sırası preview.h'teki ile aynı:
// BS_L0 sol dış, BS_L1 sol iç, BS_R0 sağ dış, BS_R1 sağ iç,
// BS_B0 altta üst satır, BS_B1 altta alt satır.
D2D1_RECT_F BarRect(const Box& b, int slot, float th, float o, float gap, bool& vertical) {
    vertical = true;
    switch (slot) {
    case BS_L1: return RXYWH(b.x - o - th, b.y, th, b.h);
    case BS_L0: return RXYWH(b.x - o - th * 2.f - gap, b.y, th, b.h);
    case BS_R1: return RXYWH(b.x + b.w + o, b.y, th, b.h);
    case BS_R0: return RXYWH(b.x + b.w + o + th + gap, b.y, th, b.h);
    case BS_B1: vertical = false; return RXYWH(b.x, b.y + b.h + o + th + gap, b.w, th);
    default:    vertical = false; return RXYWH(b.x, b.y + b.h + o, b.w, th);
    }
}

void DrawHealthBar(const Box& b, float hp, float armor, float scale) {
    // Uzakta kutu küçülürken bar da küçülmeli, yoksa kutudan kopuk duruyor.
    float th = g_cfg.hpThick * scale;
    if (th < 1.6f) th = 1.6f;
    float o = g_cfg.hpOffset * scale;
    if (o < 1.5f) o = 1.5f;
    const float gap = 2.f * scale;

    bool vert = true;
    // canı düşükken renk kırmızıya kayar
    const Col hc = (hp < 0.3f) ? Mix(C::red, g_cfg.hpCol, hp / 0.3f) : g_cfg.hpCol;
    Bar(BarRect(b, g_cfg.hpSlot, th, o, gap, vert), hp, hc, vert, th);

    if (g_cfg.armorBar && armor > 0.01f)
        Bar(BarRect(b, g_cfg.armorSlot, th, o, gap, vert), armor, g_cfg.armorCol, vert, th);
}

void DrawBox(const Box& b, const Col& c) {
    switch (g_cfg.boxType) {
    case 1: {                                   // köşe
        const float k = b.w * 0.3f, k2 = b.h * 0.22f;
        Line(b.x, b.y, b.x + k, b.y, c, 1.4f);
        Line(b.x, b.y, b.x, b.y + k2, c, 1.4f);
        Line(b.x + b.w, b.y, b.x + b.w - k, b.y, c, 1.4f);
        Line(b.x + b.w, b.y, b.x + b.w, b.y + k2, c, 1.4f);
        Line(b.x, b.y + b.h, b.x + k, b.y + b.h, c, 1.4f);
        Line(b.x, b.y + b.h, b.x, b.y + b.h - k2, c, 1.4f);
        Line(b.x + b.w, b.y + b.h, b.x + b.w - k, b.y + b.h, c, 1.4f);
        Line(b.x + b.w, b.y + b.h, b.x + b.w, b.y + b.h - k2, c, 1.4f);
    } break;
    case 2:                                     // sadece alt çizgi
        Line(b.x, b.y + b.h, b.x + b.w, b.y + b.h, c, 1.6f);
        break;
    default:
        StrokeRR(RXYWH(b.x, b.y, b.w, b.h), 1.f, Alpha(C::page, 0.6f), 2.4f);
        StrokeRR(RXYWH(b.x, b.y, b.w, b.h), 1.f, c, 1.3f);
        break;
    }
}

void DrawSkeleton(const game::Entity& e, const game::Snapshot& snap, const Col& c, float scale) {
    using namespace game;
    // Default: bütün zincir. Compact: eller/ayaklar atlanıp gövde+uzuv kalıyor,
    // uzakta karmaşa yapmıyor. Dots: eklemler nokta olarak.
    static const int kFull[][2] = {
        {B_HEAD,B_NECK},{B_NECK,B_SPINE},{B_SPINE,B_PELVIS},
        {B_NECK,B_UARM_L},{B_UARM_L,B_FARM_L},{B_FARM_L,B_HAND_L},
        {B_NECK,B_UARM_R},{B_UARM_R,B_FARM_R},{B_FARM_R,B_HAND_R},
        {B_PELVIS,B_CALF_L},{B_CALF_L,B_FOOT_L},
        {B_PELVIS,B_CALF_R},{B_CALF_R,B_FOOT_R},
    };
    static const int kCompact[][2] = {
        {B_HEAD,B_SPINE},{B_SPINE,B_PELVIS},
        {B_SPINE,B_FARM_L},{B_SPINE,B_FARM_R},
        {B_PELVIS,B_FOOT_L},{B_PELVIS,B_FOOT_R},
    };

    if (g_cfg.skelType == 2) {
        float r = 1.8f * scale;
        if (r < 1.f) r = 1.f;
        for (int i = 0; i < B_COUNT; ++i) {
            if (!e.boneOk[i]) continue;
            Vec2 p{};
            if (W2S(snap, e.bones[i], p)) Circle(p.x, p.y, r, c);
        }
        return;
    }

    const int (*set)[2] = (g_cfg.skelType == 1) ? kCompact : kFull;
    const int n = (g_cfg.skelType == 1)
                ? (int)(sizeof(kCompact) / sizeof(kCompact[0]))
                : (int)(sizeof(kFull) / sizeof(kFull[0]));

    for (int i = 0; i < n; ++i) {
        const int a0 = set[i][0], a1 = set[i][1];
        if (!e.boneOk[a0] || !e.boneOk[a1]) continue;
        Vec2 a{}, d{};
        if (!W2S(snap, e.bones[a0], a)) continue;
        if (!W2S(snap, e.bones[a1], d)) continue;
        Line(a.x, a.y, d.x, d.y, c, 1.3f);
    }
}

void DrawOne(const game::Entity& e, const game::Snapshot& snap, int sw, int sh) {
    const Box b = MakeBox(e, snap, sw, sh);
    if (!b.ok) return;
    if (b.x + b.w < 0 || b.x > sw || b.y + b.h < 0 || b.y > sh) return;

    // kutu yüksekliğine göre ortak ölçek: her şey birlikte küçülsün
    float scale = b.h / 170.f;
    if (scale > 1.f) scale = 1.f;
    if (scale < 0.32f) scale = 0.32f;

    if (g_cfg.box)      DrawBox(b, g_cfg.boxCol);
    if (g_cfg.skeleton && b.h > 42.f) DrawSkeleton(e, snap, g_cfg.skelCol, scale);

    if (g_cfg.hpBar && e.maxHealth > 0.f)
        DrawHealthBar(b, e.health / e.maxHealth, e.armor / 100.f, scale);

    if (g_cfg.headCircle && e.boneOk[game::B_HEAD]) {
        game::Vec2 hp{};
        if (game::W2S(snap, e.bones[game::B_HEAD], hp))
            CircleStroke(hp.x, hp.y, g_cfg.headRadius * scale, g_cfg.headCol, 1.4f);
    }
    // Şapka: kafanın biraz üstünde, kutu genişliğine oranlı halka.
    if (g_cfg.hat && e.boneOk[game::B_HEAD]) {
        game::Vec2 hp{};
        game::Vec3 up = e.bones[game::B_HEAD];
        up.z += g_cfg.hatHeight;
        if (game::W2S(snap, up, hp))
            CircleStroke(hp.x, hp.y, b.w * g_cfg.hatRadius, g_cfg.hatCol, 1.3f);
    }
    if (g_cfg.snaplines) {
        float sx = sw * .5f, sy = (float)sh;
        if (g_cfg.snapPos == 0) sy = 0.f;
        else if (g_cfg.snapPos == 1) sy = sh * .5f;
        Line(sx, sy, b.x + b.w * .5f, b.y + b.h, g_cfg.snapCol, 1.2f);
    }

    const bool friendly = e.isPlayer && IsFriend(e.netId);

    // Metin yuvaları: TS_T0/T1 kutunun üstünde iki satır, TS_B0/B1 altında iki
    // satır. Aynı yuvaya birden çok yazı düşerse alt alta diziliyor; önizleme
    // panelindeki yerleşim birebir burada uygulanıyor.
    const float lh = 15.f * scale + 3.f;
    int used[TS_COUNT] = { 0, 0, 0, 0 };

    auto Put = [&](int slot, const wchar_t* s, IDWriteTextFormat* fmt, const Col& c) {
        if (slot < 0 || slot >= TS_COUNT) slot = TS_T0;
        const int k = used[slot]++;
        float y;
        switch (slot) {
        case TS_T1: y = b.y - 4.f - lh * (2.f + k); break;
        case TS_B0: y = b.y + b.h + 2.f * scale + lh * k; break;
        case TS_B1: y = b.y + b.h + 2.f * scale + lh * (1.f + k); break;
        default:    y = b.y - 4.f - lh * (1.f + k); break;    // TS_T0
        }
        Txt(s, RXYWH(b.x - 60.f, y, b.w + 120.f, 18.f), fmt, c, AL_C);
    };

    if (g_cfg.name) {
        wchar_t n[96];
        if (e.isPlayer && g_cfg.showServerId) swprintf_s(n, L"player [%d]", e.netId);
        else if (e.isPlayer)                  wcscpy_s(n, L"player");
        else                                  wcscpy_s(n, L"ped");
        Put(g_cfg.nameSlot, n, f12.Get(),
            (friendly && g_cfg.frShowTag) ? g_cfg.frColor : g_cfg.nameCol);
    }
    if (g_cfg.distance) {
        wchar_t d[32];
        swprintf_s(d, L"%.0fm", e.distance);
        Put(g_cfg.distSlot, d, f11.Get(), g_cfg.distCol);
    }
    if (g_cfg.weapon) {
        // Zincir yanlış çözülürse isim gelmiyor; çöp basmaktansa boş bırak.
        if (const wchar_t* wn = game::WeaponName(e.weaponHash))
            Put(g_cfg.weaponSlot, wn, f11.Get(), g_cfg.wepCol);
    }
    if (friendly && g_cfg.frShowTag)
        Put(g_cfg.frTagPos == 2 ? TS_B1 : (g_cfg.frTagPos == 1 ? TS_B0 : TS_T1),
            L"FRIEND", f11caps.Get(), g_cfg.frColor);
}

} // namespace

Status Info() { return g_status; }
const game::Snapshot& Snap() { return g_snap; }
HWND Window() { return g_hwnd; }

bool Init(HINSTANCE inst, ID2D1DeviceContext* dc, IDCompositionDevice* comp, ID3D11Device* d3d) {
    g_ctx = dc;
    g_dev = d3d;

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = Proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"VortexEspWnd";
    RegisterClassExW(&wc);

    const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    g_hwnd = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOPMOST | WS_EX_TRANSPARENT |
        WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        wc.lpszClassName, L"", WS_POPUP, 0, 0, sw, sh, nullptr, nullptr, inst, nullptr);
    if (!g_hwnd) return false;

    ComPtr<IDXGIDevice>  dev;
    d3d->QueryInterface(IID_PPV_ARGS(&dev));
    ComPtr<IDXGIAdapter> adapter;
    dev->GetAdapter(&adapter);
    ComPtr<IDXGIFactory2> factory;
    adapter->GetParent(IID_PPV_ARGS(&factory));

    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = sw; sd.Height = sh;
    sd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    sd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    sd.SampleDesc.Count = 1;
    if (FAILED(factory->CreateSwapChainForComposition(d3d, &sd, nullptr, &g_swap))) return false;

    ComPtr<IDXGISurface> surf;
    g_swap->GetBuffer(0, IID_PPV_ARGS(&surf));
    D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
    if (FAILED(dc->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &g_target))) return false;

    if (FAILED(comp->CreateTargetForHwnd(g_hwnd, TRUE, &g_ct))) return false;
    comp->CreateVisual(&g_vis);
    g_vis->SetContent(g_swap.Get());
    g_ct->SetRoot(g_vis.Get());
    comp->Commit();
    g_w = sw; g_h = sh;
    return true;
}

void Shutdown() {
    game::Shutdown();
    if (g_hwnd) DestroyWindow(g_hwnd);
    g_hwnd = nullptr;
}

void Tick() {
    const ULONGLONG now = GetTickCount64();

    if (!game::Ready()) {
        g_status.attached = false;
        g_status.resolved = false;
        g_status.text = L"FiveM bekleniyor";
        if (now - g_lastTry > 2000) {           // sürekli tarama yapma
            g_lastTry = now;
            if (game::Init()) g_status.text = L"bağlandı";
        }
        if (g_hwnd && IsWindowVisible(g_hwnd)) ShowWindow(g_hwnd, SW_HIDE);
        return;
    }

    // Düşük spec: okuma hızını yarıya indir, CPU'yu rahatlat.
    const ULONGLONG readEvery = g_cfg.sLowSpec ? 16u : 8u;
    if (now - g_lastRead >= readEvery) {
        g_lastRead = now;
        LARGE_INTEGER a, b, f;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&a);
        const bool wantBones = g_cfg.skeleton || g_cfg.headCircle ||
                               g_cfg.aimEnable || g_cfg.slEnable;
        // Okuma mesafesi hem ESP'yi hem radarı kapsamalı, yoksa radar
        // ESP menzilinin dışındaki hedefleri hiç görmez.
        float readDist = g_cfg.maxDistance;
        if (radar::Wanted()) {
            const float rr = radar::Range();
            if (readDist > 0.f && rr > readDist) readDist = rr;
        }
        game::Tick(g_snap, readDist, wantBones, g_cfg.weapon && g_cfg.enableEsp);
        QueryPerformanceCounter(&b);
        aim::Run(g_snap);
        player::Tick(g_snap);       // yazan özellikler taze snapshot üstünden
        g_status.readMs = (float)(double(b.QuadPart - a.QuadPart) / double(f.QuadPart) * 1000.0);
        g_status.attached = g_snap.attached;
        g_status.resolved = g_snap.resolved;
        g_status.entities = (int)g_snap.ents.size();
        g_status.text = g_snap.status;
    }

    // Overlay yalnızca oyun öndeyken görünür: masaüstünü kaplamasın.
    bool gameFocused = false;
    if (HWND fg = GetForegroundWindow()) {
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        gameFocused = (pid == mem::Pid()) || (fg == g_hwnd);
    }
    // Overlay yüzeyini ESP ve radar paylaşıyor: ikisinden biri isterse açılır.
    const bool wantEsp   = g_cfg.enableEsp && !g_snap.ents.empty();
    const bool wantRadar = radar::Wanted();
    if ((!wantEsp && !wantRadar) || !g_snap.resolved ||
        g_snap.screenW <= 0 || !gameFocused) {
        if (g_hwnd && IsWindowVisible(g_hwnd)) ShowWindow(g_hwnd, SW_HIDE);
        return;
    }

    // overlay'i oyun penceresinin üstüne hizala
    int px = 0, py = 0, pw = g_snap.screenW, ph = g_snap.screenH;
    if (HWND gw = mem::Window()) {
        POINT tl{ 0, 0 };
        ClientToScreen(gw, &tl);
        px = tl.x; py = tl.y;
    }
    if (!Resize(pw, ph)) return;
    SetWindowPos(g_hwnd, HWND_TOPMOST, px, py, pw, ph, SWP_NOACTIVATE | SWP_SHOWWINDOW);

    // Çizim, ayarlanan gecikme kadar eski snapshot üstünden yapılıyor.
    const game::Snapshot& draw = DelayedSnap(now);

    g_ctx->SetTarget(g_target.Get());
    g_ctx->BeginDraw();
    g_ctx->Clear(D2D1::ColorF(0, 0, 0, 0));

    int drawn = 0;
    if (wantEsp) {
        for (const auto& e : draw.ents) {
            if (g_cfg.ignoreDead && e.dead) continue;
            if (g_cfg.visibleOnly && !e.visible) continue;
            if (g_cfg.ignoreInvisible && !e.visible) continue;
            DrawOne(e, draw, pw, ph);
            ++drawn;
        }
        aim::DrawFov((float)pw, (float)ph);
    }
    g_status.drawn = drawn;
    if (wantRadar) radar::Draw(draw, pw, ph);
    // tpFade: ışınlanmadan hemen sonra kısa siyah flaş — anlık yer değişimi
    // gözde daha yumuşak duruyor.
    if (g_cfg.tpFade) {
        const unsigned age = player::SinceTeleport();
        if (age < 320u) {
            float a = (age < 90u) ? 1.f : 1.f - (float)(age - 90u) / 230.f;
            if (a > 0.f) Fill(RXYWH(0, 0, (float)pw, (float)ph), Alpha(Hex(0x000000), a * 0.9f));
        }
    }
    if (g_cfg.crosshair) {
        const float cx = pw * .5f, cy = ph * .5f;
        Line(cx - 7.f, cy, cx + 7.f, cy, g_cfg.crossCol, 1.4f);
        Line(cx, cy - 7.f, cx, cy + 7.f, g_cfg.crossCol, 1.4f);
    }

    g_ctx->EndDraw();
    g_swap->Present(0, 0);

    static ULONGLONG fpsT = 0;
    static int fpsN = 0;
    ++fpsN;
    const ULONGLONG nt = GetTickCount64();
    if (!fpsT) fpsT = nt;
    if (nt - fpsT >= 500) {
        g_status.fps = fpsN * 1000.f / (float)(nt - fpsT);
        fpsN = 0;
        fpsT = nt;
    }
}

} // namespace esp
