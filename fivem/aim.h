// Harici aim yardımı: hedefi okur, nişanı SendInput ile fare deltası olarak
// uygular. Oyun belleğine hiçbir şey yazılmaz.
#pragma once
#include "game.h"

namespace aim {

void Run(const game::Snapshot& snap);   // her karede
void DrawFov(float sw, float sh);       // FOV çemberi (overlay içinden)

struct Status {
    bool  hasTarget = false;
    float targetDist = 0.f;
    int   targetNetId = 0;
    bool  triggerArmed = false;
    bool  magicOk = false;
};
Status Info();

} // namespace aim
