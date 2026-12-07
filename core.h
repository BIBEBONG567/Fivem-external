// Vortex — çekirdek: tema, metrikler, D2D durumu, girdi, animasyon, ikonlar.
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <d2d1helper.h>
#include <dwrite_3.h>
#include <dcomp.h>
#include <pdh.h>
#include <wrl/client.h>
#include <string>
#include <vector>
#include <cmath>

using Microsoft::WRL::ComPtr;

// ------------------------------------------------------------------- renk --
struct Col { float r, g, b, a; };
constexpr Col Hex(unsigned v, float a = 1.0f) {
    return { ((v >> 16) & 0xFF) / 255.0f, ((v >> 8) & 0xFF) / 255.0f, (v & 0xFF) / 255.0f, a };
}
namespace C {
    constexpr Col page       = Hex(0x08080A);
    constexpr Col menu       = Hex(0x0F0F12);
    constexpr Col rail       = Hex(0x121215);
    constexpr Col panel      = Hex(0x141418);
    constexpr Col card       = Hex(0x17171B);
    constexpr Col input      = Hex(0x1A1A1F);
    constexpr Col track      = Hex(0x2A2A31);
    constexpr Col trackFill  = Hex(0x3C3C45);
    constexpr Col lineHard   = Hex(0x2C2C36);
    constexpr Col lineSoft   = Hex(0x1C1C22);
    constexpr Col accent     = Hex(0xE8E8E8);
    constexpr Col red        = Hex(0xFF5555);
    constexpr Col blue       = Hex(0x69C8FE);
    constexpr Col textHi     = Hex(0xF2F4F8);
    constexpr Col textMid    = Hex(0xA8AAB4);
    constexpr Col textLow    = Hex(0x6A6A73);
    constexpr Col onAccent   = Hex(0x101014);
    constexpr Col white      = Hex(0xFFFFFF);
    constexpr Col green      = Hex(0x32F268);
    constexpr Col amber      = Hex(0xD7A777);
}

// ---------------------------------------------------------------- ölçüler --
namespace M {
    constexpr float WinW = 1340.f, WinH = 840.f, WinR = 24.f;
    constexpr float RailW = 272.f, RailH = 78.f, RailPad = 16.f;
    constexpr float PadX = 24.f, PadY = 22.f, Gap = 20.f;
    constexpr float TabH = 60.f, TabR = 16.f;
    constexpr float CardR = 16.f, CardPadX = 18.f, CardPadY = 16.f;
    constexpr float RowH = 38.f;
    constexpr float CbSize = 22.f, CbR = 6.f, SwDia = 18.f;
}

// ------------------------------------------------------------ d2d durumu --
extern ComPtr<ID3D11Device>           g_d3d;
extern ComPtr<ID2D1Factory1>          g_d2dFactory;
extern ComPtr<ID2D1DeviceContext>     g_dc;
extern ComPtr<ID2D1SolidColorBrush>   g_brush;
extern ComPtr<IDCompositionDevice>    g_comp;
extern ComPtr<IDWriteFactory5>        g_dw;
extern ComPtr<IDWriteTextFormat>      f11caps, f11, f12, f13, f14, f15, f16, f19, fcode;
extern HWND  g_hwnd;
extern bool  g_visible;
extern float g_dt, g_time;

// ------------------------------------------------------------------ girdi --
struct Input {
    float x = -1, y = -1;
    bool  down = false, prevDown = false;
    bool  rdown = false, prevRdown = false;
    bool  Clicked()  const { return down && !prevDown; }
    bool  RClicked() const { return rdown && !prevRdown; }
};
extern Input g_in;

// --------------------------------------------------------------- çizgiler --
D2D1_COLOR_F D2(const Col& c);
D2D1_RECT_F  RXYWH(float x, float y, float w, float h);
bool  Hit(const D2D1_RECT_F& r);
void  Fill(const D2D1_RECT_F& r, const Col& c);
void  FillRR(const D2D1_RECT_F& r, float rad, const Col& c);
void  StrokeRR(const D2D1_RECT_F& r, float rad, const Col& c, float w = 1.f);
void  Line(float x1, float y1, float x2, float y2, const Col& c, float w = 1.f);
void  Circle(float cx, float cy, float r, const Col& c);
void  CircleStroke(float cx, float cy, float r, const Col& c, float w = 1.f);
void  Arc(float cx, float cy, float rad, float a0, float a1, const Col& c, float w);
void  TriFill(float x1, float y1, float x2, float y2, float x3, float y3, const Col& c);

enum Align { AL_L, AL_C, AL_R };
void  Txt(const wchar_t* s, const D2D1_RECT_F& r, IDWriteTextFormat* f,
          const Col& c, Align a = AL_L, float spacing = 0.f);
float TextW(const wchar_t* s, IDWriteTextFormat* f);

Col   Mix(const Col& a, const Col& b, float t);
Col   Alpha(const Col& c, float a);

// -------------------------------------------------------------- animasyon --
float& Anim(const void* key);
float  Approach(float& v, float target, float speed);
float  EaseOut(float t);

struct RectAnim { float x, y, w, h; bool init; };
void  ApproachRect(RectAnim& a, const D2D1_RECT_F& t, float speed);

// ----------------------------------------------------------------- ikonlar --
enum IconId {
    IC_AIM, IC_VISUALS, IC_RADAR, IC_PLAYER, IC_VEHICLE, IC_SETTINGS,
    IC_AIMBOT, IC_SILENT, IC_TRIGGER,
    IC_ESP, IC_COLORS, IC_FRIENDS,
    IC_MARKERS, IC_LIST, IC_TELEPORT, IC_WEAPON,
    IC_GUI, IC_CONFIG,
    IC_RESOURCE, IC_CODE, IC_BLOCK, IC_WATCH,
    IC_REFRESH, IC_CHEVRON, IC_X, IC_RAIL, IC_KEY,
    IC_FILE, IC_BRUSH, IC_PLAY, IC_SAVE, IC_TRASH, IC_STOP, IC_PLUS,
    IC_NONE
};
void Icon(IconId id, float x, float y, float size, const Col& c, float sw = 1.7f);
void LogoV(float x, float y, float size, const Col& c);

// assets\<name> altındaki PNG/JPG'i yükler (bir kez), yoksa nullptr.
ID2D1Bitmap* LoadImage(const wchar_t* name);
void PrepareIcons();          // açılışta: SVG ikonları yükle + optik ölçüsünü bul

// ---------------------------------------------------------------- yıldızlar --
void StarsInit();
void StarsDraw(float w, float h);
