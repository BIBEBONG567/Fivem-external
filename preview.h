// ESP önizleme: karakter + yuvalara sürüklenen barlar ve etiketler.
#pragma once
#include "widgets.h"

// Bar yuvaları: sol dış/iç, sağ iç/dış, alt üst/alt
enum BarSlot { BS_L0, BS_L1, BS_R0, BS_R1, BS_B0, BS_B1, BS_COUNT };
// Metin yuvaları: üst iki satır, alt iki satır
enum TextSlot { TS_T0, TS_T1, TS_B0, TS_B1, TS_COUNT };

void EspPreview(float x, float y, float w, float h);
int  BarSlotSide(int slot);   // 0 sol, 1 sağ, 3 alt — oyun içi ESP ile eşleşir

// Yan panelin tamamı (kendi penceresinde çiziliyor)
void PanelEsp(float w, float h);
void PanelBones(float w, float h);

// Seçili kemikleri aim tarafına ver
int  AimBoneCount();
int  AimBoneAt(int i);        // 0..13 → game::BoneId eşlemesi aim.cpp'de
