// Vortex — sekme içerikleri ve önizleme panelleri.
#pragma once
#include "widgets.h"

struct TabDef { IconId ic; const wchar_t* name; };

const TabDef* TabsFor(int nav, int& count);
void  ScreenDraw(int nav, int tab, Stack left, Stack right);
void  ColorsSelect(Col* c);                     // renk noktasına tıklanınca
int   SpectatorCount();
const wchar_t* SpectatorName(int i);
