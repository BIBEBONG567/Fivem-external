#pragma once
#include "game.h"

// Silent aim — quantix yaklaşımı: her frame yaz, hedef yoksa hemen restore et.
// Kalıcı hook YOK. Apply() cave+jmp yazar, Restore() orijinali geri koyar.
namespace silent {

bool Resolve();                       // HandleBullet adresini çöz (bir kez)
bool Resolved();                      // adres çözüldü mü?
bool Apply(const game::Vec3& target); // cave+jmp yaz (her frame)
void Restore();                       // orijinal bytes geri yaz (her frame)
const wchar_t* Status();

} // namespace silent

namespace waveshield {

bool Install();
void Remove();
bool Active();
const wchar_t* Status();

} // namespace waveshield
