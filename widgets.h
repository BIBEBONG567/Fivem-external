// Vortex — ortak kontroller.
#pragma once
#include "core.h"
#include "config.h"

constexpr float H_Row      = M::RowH;
constexpr float H_Slider   = 8.f + 20.f + 14.f + 6.f + 10.f;
constexpr float H_Dropdown = 6.f + 20.f + 10.f + 46.f + 6.f;
constexpr float H_Field    = H_Dropdown;
constexpr float H_Header   = 18.f + 8.f;

constexpr float CH(int rows, int sliders, int drops) {
    return rows * H_Row + sliders * H_Slider + drops * H_Dropdown;
}

extern Col* g_pickRequest;        // bir renk noktasına tıklandı → picker'a git

void  SectionHeader(float x, float y, float w, const wchar_t* title);
bool  Checkbox(float x, float y, bool& v);
bool  Swatch(float x, float y, Col* c);
void  BindChip(float x, float y, Bind& b);          // genişlik: BindChipW
float BindChipW(const Bind& b);

// Satır ayarları: dişliye tıklayınca açılan kutuda gösterilir.
struct RowOpts {
    Col*   color = nullptr;
    Bind*  bind = nullptr;
    float* f1 = nullptr; const wchar_t* f1Label = nullptr;
    float  f1Min = 0.f, f1Max = 1.f; const wchar_t* f1Fmt = L"%.2f"; float f1Scale = 1.f;
    float* f2 = nullptr; const wchar_t* f2Label = nullptr;
    float  f2Min = 0.f, f2Max = 1.f; const wchar_t* f2Fmt = L"%.2f"; float f2Scale = 1.f;
    int*   sel = nullptr; const wchar_t* selLabel = nullptr;
    const wchar_t* const* items = nullptr; int itemCount = 0;
    bool   any() const { return color || bind || f1 || f2 || sel; }
};

void  Row(float x, float y, float w, const wchar_t* label, bool& value,
          Col* swatchCol = nullptr, Bind* bind = nullptr);
void  Row(float x, float y, float w, const wchar_t* label, bool& value, const RowOpts& o);
void  DrawRowPopup();        // kare sonunda, her şeyin üstüne
void  Slider(float x, float y, float w, const wchar_t* label,
             float& value, float vmin, float vmax, const wchar_t* fmt, float dispScale = 1.f);
void  Dropdown(float x, float y, float w, const wchar_t* label,
               int& index, const wchar_t* const* items, int count);
bool  Button(float x, float y, float w, float h, const wchar_t* label,
             bool accent = false, IconId ic = IC_NONE);
bool  ListRow(float x, float y, float w, float h, bool selected);
void  MiniBar(float x, float y, float w, float h, float t, const Col& c);
void  Field(float x, float y, float w, const wchar_t* label, const wchar_t* value);
void  HexOf(const Col& c, wchar_t* out, size_t n);

// kart / kolon imleci
struct Stack { float x, y, w; };
extern float g_cx, g_cy, g_cw;

void  GroupHeader(float x, float y, float w, const wchar_t* title);
void  Group(Stack& s, const wchar_t* title);
void  CardOpen(Stack& s, const wchar_t* title, float contentH);
void  CardClose(Stack& s);

void  R_(const wchar_t* l, bool& v, Col* sw = nullptr, Bind* b = nullptr);
void  R_(const wchar_t* l, bool& v, const RowOpts& o);
void  S_(const wchar_t* l, float& v, float a, float b, const wchar_t* fmt, float ds = 1.f);
void  D_(const wchar_t* l, int& i, const wchar_t* const* it, int n);
