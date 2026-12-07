// Oyun üstüne çizilen radar. ESP ile aynı overlay yüzeyini kullanır.
#pragma once
#include "../core.h"
#include "game.h"

namespace radar {

// Radar çizilecek mi? Overlay penceresinin görünürlük kararında da kullanılır.
bool Wanted();

// Radarın kapsadığı yarıçap (metre). Ped okuma mesafesi bunu da kapsamalı.
float Range();

void Draw(const game::Snapshot& s, int sw, int sh);

} // namespace radar
