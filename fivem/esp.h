// Oyun üstüne çizilen ESP katmanı.
#pragma once
#include "../core.h"
#include "game.h"

namespace esp {

// Overlay penceresini kurar (tıklanamaz, topmost, oyun penceresine hizalı).
bool Init(HINSTANCE inst, ID2D1DeviceContext* dc, IDCompositionDevice* comp, ID3D11Device* d3d);

// Her karede: okuma + çizim. Menü gizliyken de çalışır.
void Tick();

// Menüdeki tanılama ekranı için.
struct Status {
    bool        attached = false;
    bool        resolved = false;
    int         entities = 0;
    int         drawn = 0;
    float       readMs = 0.f;
    float       fps = 0.f;
    std::wstring text;
};
Status Info();
const game::Snapshot& Snap();

// Overlay penceresi: stream-proof / alt-tab gizleme ayarları buna da uygulanır.
HWND Window();

void Shutdown();

} // namespace esp
