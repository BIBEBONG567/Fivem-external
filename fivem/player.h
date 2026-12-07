// Oyun belleğine yazan özellikler: god mode, noclip, teleport, silah alanları.
// Bu dosyadaki her şey WriteProcessMemory yapıyor — ESP/radar tarafı hâlâ
// salt okunur, ikisi karışmasın diye ayrı modül.
#pragma once
#include "game.h"

namespace player {

// Her okuma karesinde, taze snapshot ile çağrılır.
void Tick(const game::Snapshot& s);

// Menüdeki "Teleport" butonları bunu çağırıyor. Bir sonraki Tick'te uygulanır.
void RequestTeleport(float x, float y, float z);
void RequestWaypointTeleport();

// Son teleport üstünden geçen süre (ms). tpFade overlay'de bunu kullanıyor.
unsigned SinceTeleport();

struct Status {
    bool  canWrite = false;
    bool  noclipOn = false;
    bool  waypointOk = false;      // son waypoint araması sonuç verdi mi
    const wchar_t* note = L"";
};
Status Info();

} // namespace player
