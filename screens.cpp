#include "screens.h"
#include "preview.h"
#include "fivem/esp.h"
#include "fivem/game.h"
#include "fivem/aim.h"
#include "fivem/silent.h"
#include "fivem/player.h"
#include "fivem/weapons.h"
#include <cstdio>
#include <shellapi.h>

// ------------------------------------------------------------ seçenekler --
static const wchar_t* OPT_POS[]    = { L"Top", L"Center", L"Bottom" };
static const wchar_t* OPT_BONE[]   = { L"Head", L"Neck", L"Chest", L"Pelvis" };
static const wchar_t* OPT_IND[]    = { L"Line from Center", L"Line from Crosshair", L"Dot only" };
static const wchar_t* OPT_TRG[]    = { L"Nearest", L"Lowest HP", L"Crosshair" };
static const wchar_t* OPT_CORNER[] = { L"Top left", L"Top right", L"Bottom left", L"Bottom right" };
static const wchar_t* OPT_SPAWN[]  = { L"Behind", L"In front", L"On marker" };
static const wchar_t* OPT_IMPACT[] = { L"Default", L"Spark", L"Tracer", L"None" };
static const wchar_t* OPT_BOXT[]   = { L"Full", L"Corner", L"2D" };
static const wchar_t* OPT_SKEL[]   = { L"Default", L"Compact", L"Dots" };
static const wchar_t* OPT_SHAPE[]  = { L"Circle", L"Square" };
static const wchar_t* OPT_VESP[]   = { L"Box", L"Corner", L"Dot" };
static const wchar_t* OPT_THEME[]  = { L"Rose", L"Mono", L"Ice" };
static const wchar_t* OPT_RAIL[]   = { L"Side", L"Bottom" };
static const wchar_t* OPT_WMPOS[]  = { L"Top center", L"Top left", L"Top right" };
static const wchar_t* OPT_HPPOS[]  = { L"Left", L"Right", L"Top", L"Bottom" };
static const wchar_t* OPT_FPS[]    = { L"Unlimited", L"60", L"120", L"144", L"240" };

// ------------------------------------------------------------ liste verisi --
static int g_friendSel = 0;

// Oyuncu listesi artık canlı: her kare snapshot'tan kuruluyor. Seçim net id
// üzerinden taşınıyor, çünkü sıra mesafeye göre kare kare değişiyor.
struct PlayerEnt { std::wstring name; int id; float dist, hp, x, y, z; bool marked; bool watching; };
static std::vector<PlayerEnt> g_roster;
static int g_playerSel = 0;
static int g_playerSelId = 0;

// Oyun henüz bağlı değilken liste boş kalmasın diye değil — boş kalsın,
// ama seçim indeksi her zaman geçerli olsun diye toparlıyoruz.
static void RosterRefresh() {
    const game::Snapshot& s = esp::Snap();
    g_roster.clear();
    if (s.resolved) {
        for (const auto& e : s.ents) {
            if (!e.isPlayer) continue;
            wchar_t nm[64];
            swprintf_s(nm, L"player %d", e.netId);
            const float hp = (e.maxHealth > 0.f) ? e.health / e.maxHealth : 0.f;
            g_roster.push_back({ nm, e.netId, e.distance, hp,
                                 e.pos.x, e.pos.y, e.pos.z, IsFriend(e.netId), false });
        }
    }
    g_playerSel = 0;
    for (size_t i = 0; i < g_roster.size(); ++i)
        if (g_roster[i].id == g_playerSelId) { g_playerSel = (int)i; break; }
    if (!g_roster.empty()) g_playerSelId = g_roster[g_playerSel].id;
}
static int g_spectate = -1;

struct Loc { std::wstring name; float x, y, z; };
static std::vector<Loc> g_locs = {
    { L"Spawn",    402.1f,  -996.4f, 29.4f },
    { L"Garage",  1274.4f, -3089.1f, 42.7f },
    { L"Airport",-1037.6f, -2737.9f, 20.1f },
    { L"Dock",     810.3f, -3100.5f,  5.9f },
    { L"Hill",   -1600.8f,  2200.2f, 88.3f },
};
static int g_locSel = 1;

static std::vector<std::wstring> g_cfgFiles;
static int    g_cfgSel = 0;
static double g_cfgScan = 0;
static std::wstring g_cfgStatus;

// ------------------------------------------------------------- sekme listesi
static const TabDef TABS_AIM[] = { {IC_AIMBOT, L"Aimbot"}, {IC_SILENT, L"Silent"}, {IC_TRIGGER, L"Triggerbot"} };
static const TabDef TABS_VIS[] = { {IC_ESP, L"ESP"}, {IC_COLORS, L"Colors"}, {IC_FRIENDS, L"Friends"} };
static const TabDef TABS_RAD[] = { {IC_RADAR, L"Radar"}, {IC_MARKERS, L"Markers"} };
static const TabDef TABS_PLR[] = { {IC_PLAYER, L"General"}, {IC_LIST, L"List"},
                                   {IC_TELEPORT, L"Teleport"}, {IC_WEAPON, L"Weapon"},
                                   {IC_WATCH, L"Spectators"} };
static const TabDef TABS_VEH[] = { {IC_VEHICLE, L"General"}, {IC_ESP, L"Visual"} };
static const TabDef TABS_SET[] = { {IC_GUI, L"GUI"}, {IC_CONFIG, L"Config"},
                                   {IC_WATCH, L"Game"}, {IC_CODE, L"Dump"} };

const TabDef* TabsFor(int nav, int& count) {
    switch (nav) {
    case 0: count = 3; return TABS_AIM;
    case 1: count = 3; return TABS_VIS;
    case 2: count = 2; return TABS_RAD;
    case 3: count = 5; return TABS_PLR;
    case 4: count = 2; return TABS_VEH;
    default: count = 4; return TABS_SET;
    }
}

// ================================================================ EKRANLAR ==
static void ScAimbot(Stack L, Stack R) {
    Group(L, L"Aimbot");
    CardOpen(L, L"AIMBOT", CH(4, 3, 1));
    { RowOpts o; o.bind = &g_cfg.kAimbot;
      o.f1 = &g_cfg.aimFov; o.f1Label = L"FOV"; o.f1Min = 0.f; o.f1Max = 360.f; o.f1Fmt = L"%.0f";
      o.f2 = &g_cfg.aimSmooth; o.f2Label = L"Smoothing"; o.f2Min = 1.f; o.f2Max = 20.f; o.f2Fmt = L"%.1f";
      R_(L"Enable aimbot", g_cfg.aimEnable, o); }
    R_(L"Visible only", g_cfg.aimVisible);
    R_(L"Ignore knocked", g_cfg.aimIgnoreKnocked);
    R_(L"Lock on fire", g_cfg.aimLockOnFire);
    D_(L"Bone", g_cfg.aimBone, OPT_BONE, 4);
    S_(L"FOV", g_cfg.aimFov, 0.f, 360.f, L"%.0f");
    S_(L"Smoothing", g_cfg.aimSmooth, 1.f, 20.f, L"%.1f");
    S_(L"Max distance", g_cfg.aimDist, 0.f, 1000.f, L"%.0f");
    CardClose(L);

    Group(R, L"Aim settings");
    CardOpen(R, L"SETTINGS", CH(5, 1, 0));
    { RowOpts o; o.color = &g_cfg.aimFovCol;
      o.f1 = &g_cfg.aimFov; o.f1Label = L"Çap"; o.f1Min = 0.f; o.f1Max = 360.f; o.f1Fmt = L"%.0f px";
      R_(L"Show FOV circle", g_cfg.aimFovCircle, o); }
    R_(L"Draw target line", g_cfg.aimTargetLine, &g_cfg.aimLineCol);
    R_(L"Ignore NPCs", g_cfg.aimIgnoreNpc);
    R_(L"Ignore dead", g_cfg.aimIgnoreDead);
    R_(L"Ignore invisible", g_cfg.aimIgnoreInvis);
    S_(L"Miss chance", g_cfg.aimMiss, 0.f, 100.f, L"%.0f %%");
    S_(L"Fare hassasiyeti", g_cfg.aimSens, 0.05f, 1.5f, L"%.2f");
    S_(L"Maks adım", g_cfg.aimMaxStep, 10.f, 200.f, L"%.0f");
    CardClose(R);
}

static void ScSilent(Stack L, Stack R) {
    Group(L, L"Silent aim");
    CardOpen(L, L"SILENT AIM", CH(6, 0, 0));
    { RowOpts o; o.bind = &g_cfg.kSilent;
      o.f1 = &g_cfg.slFov; o.f1Label = L"FOV"; o.f1Min = 0.f; o.f1Max = 1000.f; o.f1Fmt = L"%.0f";
      o.f2 = &g_cfg.slDist; o.f2Label = L"Mesafe"; o.f2Min = 0.f; o.f2Max = 1000.f; o.f2Fmt = L"%.0f m";
      R_(L"Enable silent aim", g_cfg.slEnable, o); }
    R_(L"Visible only", g_cfg.slVisible);
    { RowOpts o; o.color = &g_cfg.aimFovCol;
      o.f1 = &g_cfg.slFov; o.f1Label = L"Çap"; o.f1Min = 0.f; o.f1Max = 1000.f; o.f1Fmt = L"%.0f px";
      R_(L"Draw FOV circle", g_cfg.slFovCircle, o); }
    S_(L"Miss chance", g_cfg.slMiss, 0.f, 100.f, L"%.0f %%");
    CardClose(L);

    Group(R, L"Silent settings");
    CardOpen(R, L"SETTINGS", CH(4, 0, 1));
    R_(L"Show locked bone", g_cfg.slShowBone);
    D_(L"Indicator style", g_cfg.slIndicator, OPT_IND, 3);
    R_(L"Ignore NPCs", g_cfg.slIgnoreNpc);
    R_(L"Ignore dead", g_cfg.slIgnoreDead);
    R_(L"Ignore invisible", g_cfg.slIgnoreInvis);
    CardClose(R);

    CardOpen(R, L"BYPASS", CH(3, 3, 1));
    R_(L"WaveShield bypass", g_cfg.slBypass);
    CardClose(R);
}

static void ScTrigger(Stack L, Stack R) {
    Group(L, L"Triggerbot");
    CardOpen(L, L"TRIGGERBOT", CH(3, 2, 1));
    { RowOpts o; o.bind = &g_cfg.kTrigger;
      o.f1 = &g_cfg.trDelay; o.f1Label = L"Gecikme"; o.f1Min = 0.f; o.f1Max = 500.f; o.f1Fmt = L"%.0f ms";
      o.f2 = &g_cfg.trDist; o.f2Label = L"Maks mesafe"; o.f2Min = 0.f; o.f2Max = 1000.f; o.f2Fmt = L"%.0f m";
      R_(L"Enable triggerbot", g_cfg.trEnable, o); }
    R_(L"Only when scoped", g_cfg.trScoped);
    R_(L"Team check", g_cfg.trTeamCheck);
    S_(L"Delay", g_cfg.trDelay, 0.f, 500.f, L"%.0f ms");
    S_(L"Burst", g_cfg.trBurst, 1.f, 10.f, L"%.0f");
    D_(L"Target", g_cfg.trTarget, OPT_TRG, 3);
    CardClose(L);

    Group(R, L"Filter");
    CardOpen(R, L"FILTER", CH(3, 1, 0));
    R_(L"Ignore NPCs", g_cfg.trIgnoreNpc);
    R_(L"Ignore dead", g_cfg.trIgnoreDead);
    R_(L"Ignore invisible", g_cfg.trIgnoreInvis);
    S_(L"Max distance", g_cfg.trDist, 0.f, 1000.f, L"%.0f");
    CardClose(R);
}

static void ScEsp(Stack L, Stack R) {
    Group(L, L"Player ESP");
    CardOpen(L, L"PLAYER ESP", CH(4, 1, 0));
    R_(L"Enable ESP", g_cfg.enableEsp, nullptr, &g_cfg.kEsp);
    R_(L"Visible only", g_cfg.visibleOnly);
    R_(L"Ignore dead", g_cfg.ignoreDead);
    R_(L"Ignore invisible", g_cfg.ignoreInvisible);
    S_(L"Max distance", g_cfg.maxDistance, 0.f, 1000.f, L"%.0f");
    CardClose(L);

    CardOpen(L, L"BOXES", CH(3, 0, 0));
    { RowOpts o; o.color = &g_cfg.boxCol; o.sel = &g_cfg.boxType;
      o.selLabel = L"Kutu tipi"; o.items = OPT_BOXT; o.itemCount = 3;
      R_(L"Box", g_cfg.box, o); }
    { RowOpts o; o.color = &g_cfg.skelCol; o.sel = &g_cfg.skelType;
      o.selLabel = L"İskelet tipi"; o.items = OPT_SKEL; o.itemCount = 3;
      R_(L"Skeleton", g_cfg.skeleton, o); }
    { RowOpts o; o.color = &g_cfg.snapCol; o.sel = &g_cfg.snapPos;
      o.selLabel = L"Konum"; o.items = OPT_POS; o.itemCount = 3;
      R_(L"Snaplines", g_cfg.snaplines, o); }
    CardClose(L);

    Group(R, L"ESP extras");
    CardOpen(R, L"INFORMATION", CH(4, 0, 0));
    // Konum artık yan paneldeki yuvalardan sürükleniyor (nameSlot/distSlot/
    // weaponSlot), burada ikinci bir konum kontrolü tutmuyoruz.
    R_(L"Name", g_cfg.name, &g_cfg.nameCol);
    R_(L"Distance", g_cfg.distance, &g_cfg.distCol);
    R_(L"Weapon", g_cfg.weapon, &g_cfg.wepCol);
    R_(L"Show server ID", g_cfg.showServerId);
    CardClose(R);

    CardOpen(R, L"EXTRAS", CH(3, 0, 0));
    { RowOpts o; o.color = &g_cfg.headCol;
      o.f1 = &g_cfg.headRadius; o.f1Label = L"Yarıçap"; o.f1Min = 0.f; o.f1Max = 60.f; o.f1Fmt = L"%.0f px";
      R_(L"Head circle", g_cfg.headCircle, o); }
    { RowOpts o; o.color = &g_cfg.hatCol;
      o.f1 = &g_cfg.hatHeight; o.f1Label = L"Yükseklik"; o.f1Min = 0.f; o.f1Max = 1.f; o.f1Fmt = L"%.2f";
      o.f2 = &g_cfg.hatRadius; o.f2Label = L"Yarıçap"; o.f2Min = 0.f; o.f2Max = 1.f; o.f2Fmt = L"%.2f";
      R_(L"Hat", g_cfg.hat, o); }
    R_(L"Crosshair", g_cfg.crosshair, &g_cfg.crossCol);
    CardClose(R);

    CardOpen(R, L"HEALTH BAR", CH(1, 2, 1));
    { RowOpts o; o.color = &g_cfg.hpCol;
      o.f1 = &g_cfg.hpThick; o.f1Label = L"Kalınlık"; o.f1Min = 2.f; o.f1Max = 12.f; o.f1Fmt = L"%.0f px";
      o.f2 = &g_cfg.hpOffset; o.f2Label = L"Uzaklık"; o.f2Min = 0.f; o.f2Max = 40.f; o.f2Fmt = L"%.0f px";
      R_(L"Health bar", g_cfg.hpBar, o); }
    D_(L"Bar position", g_cfg.hpPos, OPT_HPPOS, 4);
    S_(L"Distance from box", g_cfg.hpOffset, 0.f, 40.f, L"%.0f px");
    S_(L"Bar thickness", g_cfg.hpThick, 2.f, 12.f, L"%.0f px");
    CardClose(R);
}

// ---------------------------------------------------------------- Colors --
struct PalEntry { const wchar_t* name; Col* c; };
static PalEntry* Palette(int& n) {
    static PalEntry p[] = {
        { L"Box", &g_cfg.boxCol }, { L"Skeleton", &g_cfg.skelCol },
        { L"Snaplines", &g_cfg.snapCol }, { L"Name", &g_cfg.nameCol },
        { L"Distance", &g_cfg.distCol }, { L"Weapon", &g_cfg.wepCol },
        { L"Head circle", &g_cfg.headCol }, { L"Hat", &g_cfg.hatCol },
        { L"Crosshair", &g_cfg.crossCol }, { L"Aim FOV circle", &g_cfg.aimFovCol },
        { L"Target line", &g_cfg.aimLineCol }, { L"Radar enemy", &g_cfg.rdEnemyCol },
        { L"Radar team", &g_cfg.rdTeamCol }, { L"Vehicle ESP", &g_cfg.vEspCol },
        { L"Friend tag", &g_cfg.frColor },    { L"Health bar", &g_cfg.hpCol },
    };
    n = 16;
    return p;
}
static int g_colorSel = 0;

void ColorsSelect(Col* c) {
    int n = 0;
    PalEntry* p = Palette(n);
    for (int i = 0; i < n; ++i)
        if (p[i].c == c) { g_colorSel = i; return; }
}
static const Col PRESETS[] = {
    C::accent, C::red, C::blue, C::white, Hex(0x5EE6B5), Hex(0xFFB454),
    Hex(0x7B8CFF), Hex(0xA6E22E), Hex(0xFF7A45), Hex(0x4DD2FF), Hex(0xC792EA), Hex(0x6A6A73)
};

static void ScColors(Stack L, Stack R) {
    int n = 0;
    PalEntry* pal = Palette(n);
    if (g_colorSel >= n) g_colorSel = 0;

    Group(L, L"Colors");
    CardOpen(L, L"ESP COLORS", n * 34.f);
    for (int i = 0; i < n; ++i) {
        const float ry = g_cy;
        if (ListRow(g_cx - 8.f, ry, g_cw + 16.f, 34.f, g_colorSel == i)) g_colorSel = i;
        Txt(pal[i].name, RXYWH(g_cx, ry, g_cw - 140.f, 34.f), f14.Get(), C::textHi);
        wchar_t hex[16];
        HexOf(*pal[i].c, hex, 16);
        Txt(hex, RXYWH(g_cx + g_cw - 130.f, ry, 78.f, 34.f), f12.Get(), C::textLow, AL_R);
        D2D1_RECT_F sw = RXYWH(g_cx + g_cw - 40.f, ry + 8.f, 40.f, 18.f);
        FillRR(sw, 5.f, *pal[i].c);
        StrokeRR(sw, 5.f, C::lineHard);
        g_cy += 34.f;
    }
    CardClose(L);

    Col* sel = pal[g_colorSel].c;
    Group(R, L"Picker");
    CardOpen(R, L"PICKER", 78.f + H_Slider * 4.f + 34.f + 24.f + 72.f);
    D2D1_RECT_F pv = RXYWH(g_cx, g_cy, g_cw, 64.f);
    FillRR(pv, 12.f, *sel);
    StrokeRR(pv, 12.f, C::lineHard);
    {
        wchar_t hex[16];
        HexOf(*sel, hex, 16);
        const float lum = sel->r * .299f + sel->g * .587f + sel->b * .114f;
        const Col on = lum > .55f ? C::onAccent : C::textHi;
        Txt(pal[g_colorSel].name, RXYWH(pv.left + 16.f, pv.top, g_cw - 32.f, 64.f), f16.Get(), on);
        Txt(hex, RXYWH(pv.left, pv.top, g_cw - 16.f, 64.f), f14.Get(), on, AL_R);
    }
    g_cy += 78.f;
    S_(L"Red", sel->r, 0.f, 1.f, L"%.0f", 255.f);
    S_(L"Green", sel->g, 0.f, 1.f, L"%.0f", 255.f);
    S_(L"Blue", sel->b, 0.f, 1.f, L"%.0f", 255.f);
    S_(L"Alpha", sel->a, 0.f, 1.f, L"%.0f", 100.f);
    {
        wchar_t hex[16];
        HexOf(*sel, hex, 16);
        Txt(L"HEX", RXYWH(g_cx, g_cy, 120.f, 34.f), f14.Get(), C::textMid);
        Txt(hex, RXYWH(g_cx, g_cy, g_cw, 34.f), f14.Get(), C::textHi, AL_R);
    }
    g_cy += 34.f;
    Txt(L"PRESETS", RXYWH(g_cx, g_cy, g_cw, 24.f), f11caps.Get(), C::textLow, AL_L, 1.1f);
    g_cy += 24.f;
    {
        const int cols = 6;
        const float cw = (g_cw - 8.f * (cols - 1)) / cols;
        for (int i = 0; i < 12; ++i) {
            const float px = g_cx + (i % cols) * (cw + 8.f);
            const float py = g_cy + (i / cols) * 36.f;
            D2D1_RECT_F r = RXYWH(px, py, cw, 28.f);
            FillRR(r, 8.f, PRESETS[i]);
            StrokeRR(r, 8.f, Hit(r) ? C::textMid : C::lineHard);
            if (Hit(r) && g_in.Clicked()) { const float a = sel->a; *sel = PRESETS[i]; sel->a = a; }
        }
    }
    g_cy += 72.f;
    CardClose(R);
}

static void ScFriends(Stack L, Stack R) {
    Group(L, L"Friends");
    const float rowH = 52.f;
    const auto& fl = Friends();
    CardOpen(L, L"FRIEND LIST", (fl.empty() ? 1.f : (float)fl.size()) * rowH + 8.f);
    int removeId = 0;
    if (fl.empty()) {
        Txt(L"Liste boş — sağdan oyuncu ekle", RXYWH(g_cx, g_cy + 16.f, g_cw, 20.f),
            f12.Get(), C::textLow, AL_C);
        g_cy += rowH;
    }
    // Çevrim içi = şu an snapshot'ta görünüyor.
    for (size_t i = 0; i < fl.size(); ++i) {
        const float ry = g_cy;
        if (ListRow(g_cx - 8.f, ry, g_cw + 16.f, rowH, g_friendSel == (int)i)) g_friendSel = (int)i;
        bool online = false;
        for (const auto& p : g_roster) if (p.id == fl[i].netId) { online = true; break; }
        Circle(g_cx + 16.f, ry + rowH * .5f, 14.f, g_cfg.frColor);
        Txt(fl[i].name.c_str(), RXYWH(g_cx + 40.f, ry + 8.f, g_cw - 150.f, 20.f), f14.Get(), C::textHi);
        wchar_t idb[32];
        swprintf_s(idb, L"server #%d", fl[i].netId);
        Txt(idb, RXYWH(g_cx + 40.f, ry + 26.f, g_cw - 150.f, 18.f), f11.Get(), C::textLow);
        Circle(g_cx + g_cw - 58.f, ry + rowH * .5f, 4.f, online ? C::accent : C::textLow);
        D2D1_RECT_F del = RXYWH(g_cx + g_cw - 34.f, ry + rowH * .5f - 13.f, 26.f, 26.f);
        if (Hit(del)) FillRR(del, 8.f, Alpha(C::white, 0.05f));
        Icon(IC_X, del.left + 6.f, del.top + 6.f, 14.f, Hit(del) ? C::red : C::textLow, 2.f);
        if (Hit(del) && g_in.Clicked()) removeId = fl[i].netId;
        g_cy += rowH;
    }
    if (removeId) {
        FriendRemove(removeId);
        if (g_friendSel >= (int)Friends().size()) g_friendSel = (int)Friends().size() - 1;
        if (g_friendSel < 0) g_friendSel = 0;
    }
    CardClose(L);

    Group(R, L"Friend settings");
    CardOpen(R, L"HIGHLIGHT", CH(3, 0, 1));
    R_(L"Ignore in aimbot", g_cfg.frIgnoreAim);
    R_(L"Ignore in triggerbot", g_cfg.frIgnoreTrigger);
    R_(L"Show tag", g_cfg.frShowTag, &g_cfg.frColor);
    D_(L"Tag position", g_cfg.frTagPos, OPT_POS, 3);
    CardClose(R);

    CardOpen(R, L"ADD FRIEND", H_Field + 14.f + 44.f);
    Field(g_cx, g_cy, g_cw, L"Name / server ID",
          g_roster.empty() ? L"—" : g_roster[g_playerSel].name.c_str());
    g_cy += H_Field + 14.f;
    {
        const float bw = (g_cw - 10.f) * .5f;
        if (Button(g_cx, g_cy, bw, 44.f, L"Add", true, IC_PLUS) && !g_roster.empty())
            FriendAdd(g_roster[g_playerSel].id, g_roster[g_playerSel].name.c_str());
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Clear list", false, IC_TRASH)) FriendClear();
    }
    g_cy += 44.f;
    CardClose(R);
}

static void ScRadar(Stack L, Stack R) {
    Group(L, L"Radar");
    CardOpen(L, L"RADAR", CH(3, 2, 1));
    R_(L"Enable radar", g_cfg.rdEnable);
    R_(L"Lock north", g_cfg.rdLockNorth);
    R_(L"Height arrow", g_cfg.rdHeight);
    S_(L"Zoom", g_cfg.rdZoom, 0.5f, 4.f, L"%.1fx");
    S_(L"Size", g_cfg.rdSize, 120.f, 480.f, L"%.0f");
    D_(L"Position", g_cfg.rdPos, OPT_CORNER, 4);
    CardClose(L);

    Group(R, L"Appearance");
    CardOpen(R, L"APPEARANCE", CH(2, 1, 1));
    R_(L"Grid lines", g_cfg.rdGrid);
    R_(L"Range ring", g_cfg.rdRing);
    S_(L"Opacity", g_cfg.rdOpacity, 0.2f, 1.f, L"%.0f%%", 100.f);
    D_(L"Shape", g_cfg.rdShape, OPT_SHAPE, 2);
    CardClose(R);
}

static void ScMarkers(Stack L, Stack R) {
    Group(L, L"Markers");
    CardOpen(L, L"TARGETS", CH(4, 1, 0));
    R_(L"Enemy", g_cfg.rdEnemy, &g_cfg.rdEnemyCol);
    R_(L"Team", g_cfg.rdTeam, &g_cfg.rdTeamCol);
    R_(L"NPC", g_cfg.rdNpc, &g_cfg.rdNpcCol);
    R_(L"Vehicles", g_cfg.rdVehicles, &g_cfg.rdVehCol);
    S_(L"Dot size", g_cfg.rdDot, 2.f, 14.f, L"%.0f");
    CardClose(L);

    Group(R, L"Behaviour");
    CardOpen(R, L"BEHAVIOUR", CH(2, 1, 0));
    R_(L"Facing arrows", g_cfg.rdArrowDir);
    R_(L"Clamp off-screen", g_cfg.rdOffscreen);
    S_(L"Max distance", g_cfg.rdDist, 50.f, 1000.f, L"%.0f");
    CardClose(R);
}

static void ScPlayer(Stack L, Stack R) {
    Group(L, L"Protection");
    CardOpen(L, L"PROTECTION", CH(12, 2, 0));
    R_(L"God mode", g_cfg.pGod, nullptr, &g_cfg.kGod);
    R_(L"Semi god", g_cfg.pSemiGod);
    S_(L"Min health", g_cfg.pMinHealth, 0.f, 200.f, L"%.0f");
    R_(L"No fall damage", g_cfg.pNoFall);
    R_(L"Night vision", g_cfg.pNightVision);
    R_(L"Thermal vision", g_cfg.pThermal);
    R_(L"Absorption", g_cfg.pAbsorption);
    S_(L"Absorption amount", g_cfg.pAbsorb, 0.f, 100.f, L"%.0f%%");
    R_(L"Offline mode", g_cfg.pOffline);
    R_(L"No hungry/thirst", g_cfg.pNoHunger);
    R_(L"Melee block", g_cfg.pMeleeBlock);
    R_(L"Targeting warning", g_cfg.pWarning);
    R_(L"Invisible", g_cfg.pInvisible, nullptr, &g_cfg.kInvisible);
    R_(L"No collision", g_cfg.pNoCollision);
    CardClose(L);

    Group(R, L"Stats & movement");
    CardOpen(R, L"STATS", CH(3, 3, 0));
    R_(L"Health", g_cfg.pHealth);
    S_(L"Health value", g_cfg.pHealthVal, 0.f, 200.f, L"%.0f");
    R_(L"Armor", g_cfg.pArmor);
    S_(L"Armor value", g_cfg.pArmorVal, 0.f, 100.f, L"%.0f");
    R_(L"Custom FOV", g_cfg.pFov);
    S_(L"Custom FOV value", g_cfg.pFovVal, 50.f, 120.f, L"%.0f");
    CardClose(R);

    CardOpen(R, L"MOVEMENT", CH(3, 3, 0));
    R_(L"Speed", g_cfg.pSpeed);
    S_(L"Speed multiplier", g_cfg.pSpeedMul, 1.f, 5.f, L"%.1f");
    R_(L"Noclip", g_cfg.pNoclip, nullptr, &g_cfg.kNoclip);
    S_(L"Noclip speed", g_cfg.pNoclipSpeed, 10.f, 400.f, L"%.0f");
    R_(L"Strafe macro", g_cfg.pStrafe, nullptr, &g_cfg.kStrafe);
    S_(L"Strafe delay", g_cfg.pStrafeDelay, 0.f, 500.f, L"%.0fms");
    CardClose(R);
}

static void ScPlayerList(Stack L, Stack R) {
    Group(L, L"Player list");
    const float rowH = 44.f;
    CardOpen(L, L"PLAYERS", 28.f + (g_roster.empty() ? 1.f : (float)g_roster.size()) * rowH);
    const float colId = g_cw - 250.f, colDist = g_cw - 170.f, colHp = g_cw - 90.f;
    Txt(L"NAME", RXYWH(g_cx, g_cy, 120.f, 20.f), f11caps.Get(), C::textLow, AL_L, 1.1f);
    Txt(L"ID", RXYWH(g_cx + colId, g_cy, 60.f, 20.f), f11caps.Get(), C::textLow, AL_L, 1.1f);
    Txt(L"DIST", RXYWH(g_cx + colDist, g_cy, 60.f, 20.f), f11caps.Get(), C::textLow, AL_L, 1.1f);
    Txt(L"HP", RXYWH(g_cx + colHp, g_cy, 90.f, 20.f), f11caps.Get(), C::textLow, AL_L, 1.1f);
    g_cy += 28.f;
    if (g_roster.empty()) {
        Txt(esp::Info().resolved ? L"Yakında oyuncu yok" : esp::Info().text.c_str(),
            RXYWH(g_cx, g_cy + 12.f, g_cw, 20.f), f12.Get(), C::textLow, AL_C);
        g_cy += rowH;
    }
    for (size_t i = 0; i < g_roster.size(); ++i) {
        const float ry = g_cy;
        if (ListRow(g_cx - 8.f, ry, g_cw + 16.f, rowH, g_playerSel == (int)i)) {
            g_playerSel = (int)i;
            g_playerSelId = g_roster[i].id;     // seçim sıraya değil id'ye bağlı
        }
        Txt(g_roster[i].name.c_str(), RXYWH(g_cx, ry, colId - 10.f, rowH), f14.Get(),
            g_roster[i].marked ? C::accent : C::textHi);
        wchar_t b[32];
        swprintf_s(b, L"%d", g_roster[i].id);
        Txt(b, RXYWH(g_cx + colId, ry, 60.f, rowH), f12.Get(), C::textMid);
        swprintf_s(b, L"%.0f m", g_roster[i].dist);
        Txt(b, RXYWH(g_cx + colDist, ry, 60.f, rowH), f12.Get(), C::textMid);
        MiniBar(g_cx + colHp, ry + rowH * .5f - 3.f, 56.f, 6.f, g_roster[i].hp,
                g_roster[i].hp > .5f ? C::accent : C::red);
        swprintf_s(b, L"%.0f", g_roster[i].hp * 100.f);
        Txt(b, RXYWH(g_cx + colHp + 62.f, ry, 34.f, rowH), f12.Get(), C::textMid);
        g_cy += rowH;
    }
    CardClose(L);

    Group(R, L"Selected");
    CardOpen(R, L"SELECTED", 30.f + 4.f * 26.f + 14.f + 98.f);
    if (!g_roster.empty()) {
        PlayerEnt& p = g_roster[g_playerSel];
        Txt(p.name.c_str(), RXYWH(g_cx, g_cy, g_cw, 30.f), f19.Get(), C::textHi);
        g_cy += 30.f;
        wchar_t b[64];
        auto stat = [&](const wchar_t* k, const wchar_t* v) {
            Txt(k, RXYWH(g_cx, g_cy, 160.f, 26.f), f13.Get(), C::textLow);
            Txt(v, RXYWH(g_cx, g_cy, g_cw, 26.f), f13.Get(), C::textHi, AL_R);
            g_cy += 26.f;
        };
        swprintf_s(b, L"#%d", p.id);                       stat(L"Server ID", b);
        swprintf_s(b, L"%.0f m", p.dist);                  stat(L"Distance", b);
        swprintf_s(b, L"%.0f / 100", p.hp * 100.f);        stat(L"Health", b);
        swprintf_s(b, L"%.1f  %.1f  %.1f", p.x, p.y, p.z); stat(L"Position", b);
        g_cy += 14.f;
        const float bw = (g_cw - 10.f) * .5f;
        if (Button(g_cx, g_cy, bw, 44.f, g_spectate == g_playerSel ? L"Stop spectating" : L"Spectate"))
            g_spectate = (g_spectate == g_playerSel) ? -1 : g_playerSel;
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Teleport to", true, IC_TELEPORT)) {
            g_cfg.tpX = p.x; g_cfg.tpY = p.y; g_cfg.tpZ = p.z;
            player::RequestTeleport(p.x, p.y, p.z);
        }
        g_cy += 54.f;
        // marked artık "arkadaş mı" demek, RosterRefresh her karede tazeliyor
        if (Button(g_cx, g_cy, bw, 44.f, p.marked ? L"Remove friend" : L"Mark friend")) {
            if (p.marked) FriendRemove(p.id);
            else          FriendAdd(p.id, p.name.c_str());
        }
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Add friend", false, IC_PLUS))
            FriendAdd(p.id, p.name.c_str());
        g_cy += 44.f;
    }
    CardClose(R);
}

int SpectatorCount() {
    int n = 0;
    for (auto& p : g_roster) if (p.watching) ++n;
    return n;
}
const wchar_t* SpectatorName(int i) {
    int n = 0;
    for (auto& p : g_roster) if (p.watching && n++ == i) return p.name.c_str();
    return L"";
}

static void ScSpectators(Stack L, Stack R) {
    Group(L, L"Watching you");
    const float rowH = 46.f;
    const int cnt = SpectatorCount();
    CardOpen(L, L"SPECTATORS", (cnt ? cnt * rowH : rowH) + 8.f);
    if (!cnt) {
        Txt(L"kimse izlemiyor", RXYWH(g_cx, g_cy, g_cw, rowH), f14.Get(), C::textLow);
        g_cy += rowH;
    }
    for (auto& p : g_roster) {
        if (!p.watching) continue;
        const float ry = g_cy;
        ListRow(g_cx - 8.f, ry, g_cw + 16.f, rowH, false);
        Circle(g_cx + 8.f, ry + rowH * .5f, 4.f, C::red);
        Txt(p.name.c_str(), RXYWH(g_cx + 24.f, ry + 5.f, g_cw - 150.f, 20.f), f14.Get(), C::textHi);
        wchar_t b[64];
        swprintf_s(b, L"#%d · %.0f m", p.id, p.dist);
        Txt(b, RXYWH(g_cx + 24.f, ry + 24.f, g_cw - 150.f, 18.f), f11.Get(), C::textLow);
        if (Button(g_cx + g_cw - 86.f, ry + 8.f, 86.f, 30.f, L"Clear")) p.watching = false;
        g_cy += rowH;
    }
    CardClose(L);

    CardOpen(L, L"ALERTS", CH(2, 0, 0) + 44.f + 8.f);
    R_(L"Alert when watched", g_cfg.specAlert);
    R_(L"Auto-hide menu", g_cfg.specAutoHide);
    if (Button(g_cx, g_cy, g_cw, 44.f, L"Clear all", false, IC_TRASH))
        for (auto& p : g_roster) p.watching = false;
    g_cy += 52.f;
    CardClose(L);

    Group(R, L"Roster");
    CardOpen(R, L"MARK WATCHERS", g_roster.size() * 40.f + 8.f);
    for (auto& p : g_roster) {
        const float ry = g_cy;
        Txt(p.name.c_str(), RXYWH(g_cx, ry, g_cw - 150.f, 40.f), f14.Get(),
            p.watching ? C::accent : C::textHi);
        wchar_t b[32];
        swprintf_s(b, L"%.0f m", p.dist);
        Txt(b, RXYWH(g_cx, ry, g_cw - 60.f, 40.f), f12.Get(), C::textLow, AL_R);
        Checkbox(g_cx + g_cw - M::CbSize, ry + 9.f, p.watching);
        g_cy += 40.f;
    }
    CardClose(R);
}

static void ScTeleport(Stack L, Stack R) {
    Group(L, L"Saved locations");
    const float rowH = 48.f;
    CardOpen(L, L"LOCATIONS", g_locs.size() * rowH + 8.f);
    int del = -1;
    for (size_t i = 0; i < g_locs.size(); ++i) {
        const float ry = g_cy;
        if (ListRow(g_cx - 8.f, ry, g_cw + 16.f, rowH, g_locSel == (int)i)) g_locSel = (int)i;
        Txt(g_locs[i].name.c_str(), RXYWH(g_cx, ry + 6.f, g_cw - 130.f, 20.f), f14.Get(), C::textHi);
        wchar_t b[64];
        swprintf_s(b, L"%.0f  %.0f  %.0f", g_locs[i].x, g_locs[i].y, g_locs[i].z);
        Txt(b, RXYWH(g_cx, ry + 25.f, g_cw - 130.f, 18.f), f11.Get(), C::textLow);
        if (Button(g_cx + g_cw - 118.f, ry + 9.f, 56.f, 30.f, L"Go")) {
            g_cfg.tpX = g_locs[i].x; g_cfg.tpY = g_locs[i].y; g_cfg.tpZ = g_locs[i].z;
            g_locSel = (int)i;
            player::RequestTeleport(g_locs[i].x, g_locs[i].y, g_locs[i].z);
        }
        D2D1_RECT_F dr = RXYWH(g_cx + g_cw - 34.f, ry + rowH * .5f - 13.f, 26.f, 26.f);
        if (Hit(dr)) FillRR(dr, 8.f, Alpha(C::white, 0.05f));
        Icon(IC_X, dr.left + 6.f, dr.top + 6.f, 14.f, Hit(dr) ? C::red : C::textLow, 2.f);
        if (Hit(dr) && g_in.Clicked()) del = (int)i;
        g_cy += rowH;
    }
    if (del >= 0) {
        g_locs.erase(g_locs.begin() + del);
        if (g_locSel >= (int)g_locs.size()) g_locSel = (int)g_locs.size() - 1;
    }
    CardClose(L);

    Group(R, L"Teleport");
    CardOpen(R, L"TARGET", H_Field * 3.f + H_Slider + CH(3, 0, 0) + 14.f + 44.f);
    {
        wchar_t b[32];
        swprintf_s(b, L"%.2f", g_cfg.tpX); Field(g_cx, g_cy, g_cw, L"X", b); g_cy += H_Field;
        swprintf_s(b, L"%.2f", g_cfg.tpY); Field(g_cx, g_cy, g_cw, L"Y", b); g_cy += H_Field;
        swprintf_s(b, L"%.2f", g_cfg.tpZ); Field(g_cx, g_cy, g_cw, L"Z", b); g_cy += H_Field;
    }
    S_(L"Height offset", g_cfg.tpHeight, 0.f, 50.f, L"%.1f m");
    R_(L"Teleport to waypoint", g_cfg.tpWaypoint);
    R_(L"Keep vehicle", g_cfg.tpKeepVehicle);
    R_(L"Fade screen", g_cfg.tpFade);
    g_cy += 14.f;
    {
        const float bw = (g_cw - 10.f) * .5f;
        // "Save current" artık gerçekten bulunduğun yeri kaydediyor.
        if (Button(g_cx, g_cy, bw, 44.f, L"Save current", false, IC_SAVE)) {
            const game::Snapshot& sn = esp::Snap();
            if (sn.resolved) {
                wchar_t nb[32];
                swprintf_s(nb, L"Point %d", (int)g_locs.size() + 1);
                g_locs.push_back({ nb, sn.localPos.x, sn.localPos.y, sn.localPos.z });
                g_cfg.tpX = sn.localPos.x; g_cfg.tpY = sn.localPos.y; g_cfg.tpZ = sn.localPos.z;
            }
        }
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Teleport", true, IC_TELEPORT)) {
            if (g_cfg.tpWaypoint) player::RequestWaypointTeleport();
            else                  player::RequestTeleport(g_cfg.tpX, g_cfg.tpY, g_cfg.tpZ);
        }
    }
    g_cy += 44.f;
    CardClose(R);
}

static void ScWeapon(Stack L, Stack R) {
    Group(L, L"Weapon");
    CardOpen(L, L"WEAPON", CH(5, 3, 0));
    R_(L"No recoil", g_cfg.wNoRecoil);
    R_(L"No spread", g_cfg.wNoSpread);
    R_(L"Rapid fire", g_cfg.wRapid, nullptr, &g_cfg.kRapid);
    R_(L"Infinite ammo", g_cfg.wInfAmmo);
    R_(L"Auto reload", g_cfg.wAutoReload);
    S_(L"Fire rate", g_cfg.wFireRate, 0.5f, 4.f, L"%.2fx");
    S_(L"Recoil multiplier", g_cfg.wRecoilMul, 0.f, 1.f, L"%.2f");
    S_(L"Spread multiplier", g_cfg.wSpreadMul, 0.f, 1.f, L"%.2f");
    CardClose(L);

    Group(R, L"Ammo & damage");
    CardOpen(R, L"AMMO & DAMAGE", CH(2, 3, 1));
    R_(L"Penetration", g_cfg.wPenetration);
    R_(L"Explosive ammo", g_cfg.wExplosive);
    S_(L"Damage multiplier", g_cfg.wDamageMul, 0.5f, 10.f, L"%.1fx");
    S_(L"Bullet speed", g_cfg.wBulletSpeed, 0.5f, 5.f, L"%.1fx");
    S_(L"Melee range", g_cfg.wMeleeRange, 1.f, 20.f, L"%.1f m");
    D_(L"Impact effect", g_cfg.wImpact, OPT_IMPACT, 4);
    CardClose(R);
}

static void ScVehicle(Stack L, Stack R) {
    Group(L, L"Vehicle");
    CardOpen(L, L"VEHICLE", CH(3, 1, 1));
    R_(L"God mode", g_cfg.vGod);
    R_(L"No damage", g_cfg.vNoDamage);
    R_(L"Instant repair", g_cfg.vInstantRepair);
    S_(L"Speed boost", g_cfg.vBoost, 1.f, 5.f, L"%.1fx");
    D_(L"Spawn position", g_cfg.vSpawn, OPT_SPAWN, 3);
    CardClose(L);

    Group(R, L"Handling");
    CardOpen(R, L"HANDLING", CH(2, 2, 0));
    R_(L"Keep engine on", g_cfg.vEngineBox);
    R_(L"No collision", g_cfg.pNoCollision);
    S_(L"Max distance", g_cfg.vDist, 0.f, 1000.f, L"%.0f");
    S_(L"Boost ramp", g_cfg.vBoost, 1.f, 5.f, L"%.2f");
    CardClose(R);
}

static void ScVehicleVisual(Stack L, Stack R) {
    Group(L, L"Vehicle ESP");
    CardOpen(L, L"VEHICLE ESP", CH(4, 1, 1));
    R_(L"Vehicle ESP", g_cfg.vEsp, &g_cfg.vEspCol);
    R_(L"Distance", g_cfg.vDistance);
    R_(L"Driver name", g_cfg.vDriver);
    R_(L"Plate", g_cfg.vPlate);
    S_(L"Max distance", g_cfg.vDist, 0.f, 1000.f, L"%.0f");
    D_(L"Box style", g_cfg.vEspStyle, OPT_VESP, 3);
    CardClose(L);

    Group(R, L"Extras");
    CardOpen(R, L"EXTRAS", CH(2, 1, 1));
    R_(L"Engine health bar", g_cfg.vEngineBox);
    R_(L"Highlight empty", g_cfg.vNoDamage);
    S_(L"Label size", g_cfg.rdDot, 2.f, 20.f, L"%.0f");
    D_(L"Label position", g_cfg.frTagPos, OPT_POS, 3);
    CardClose(R);
}

static void ScGui(Stack L, Stack R) {
    Group(L, L"Overlay");
    CardOpen(L, L"OVERLAY", CH(4, 1, 0));
    R_(L"Stream proof", g_cfg.sStreamProof);
    R_(L"Hide on alt-tab", g_cfg.sHideAltTab);
    R_(L"VSync", g_cfg.sVsync);
    R_(L"Low-spec", g_cfg.sLowSpec);
    S_(L"Render delay", g_cfg.sRenderDelay, 0.f, 16.f, L"%.0f");
    CardClose(L);

    CardOpen(L, L"WATERMARK", CH(6, 1, 1));
    R_(L"Watermark", g_cfg.wmOn);
    S_(L"Watermark size", g_cfg.wmSize, 0.8f, 1.6f, L"%.2f");
    D_(L"Position", g_cfg.wmPos, OPT_WMPOS, 3);
    R_(L"FPS", g_cfg.wmFps);
    R_(L"GPU", g_cfg.wmGpu);
    R_(L"CPU", g_cfg.wmCpu);
    R_(L"RAM", g_cfg.wmRam);
    R_(L"Clock", g_cfg.wmClock);
    CardClose(L);

    Group(R, L"Interface");
    CardOpen(R, L"GUI", CH(4, 0, 2));
    R_(L"Animations", g_cfg.sAnimations);
    R_(L"Star background", g_cfg.sStars);
    R_(L"Kedi", g_cfg.catOn);
    R_(L"Girdiyi engelle", g_cfg.blockInput);
    D_(L"Rail position", g_cfg.railPos, OPT_RAIL, 2);
    D_(L"Theme", g_cfg.sTheme, OPT_THEME, 3);
    CardClose(R);

    CardOpen(R, L"HUD PANELS", CH(4, 0, 1));
    R_(L"Preview panel", g_cfg.previewPanel);
    R_(L"Keybind list", g_cfg.sKeybindList);
    R_(L"Active features", g_cfg.sActiveFeatures);
    R_(L"Spectator list", g_cfg.hudSpectators);
    D_(L"Panel corner", g_cfg.hudPos, OPT_CORNER, 4);
    CardClose(R);

    CardOpen(R, L"PERFORMANCE", CH(2, 2, 1));
    D_(L"FPS limit", g_cfg.fpsLimit, OPT_FPS, 5);
    R_(L"Idle throttle", g_cfg.idleThrottle);
    R_(L"Fake FPS", g_cfg.sFakeFps);
    S_(L"Fake FPS min", g_cfg.sFakeMin, 30.f, 300.f, L"%.0f");
    S_(L"Fake FPS max", g_cfg.sFakeMax, 30.f, 300.f, L"%.0f");
    CardClose(R);
}

static void ScConfig(Stack L, Stack R) {
    if (g_time - (float)g_cfgScan > 1.0f || g_cfgFiles.empty()) {
        g_cfgScan = g_time;
        CfgList(g_cfgFiles);
    }
    Group(L, L"Configs");
    const float rowH = 44.f;
    const float listH = (g_cfgFiles.empty() ? rowH : g_cfgFiles.size() * rowH) + 8.f;
    CardOpen(L, L"SAVED", listH);
    if (g_cfgFiles.empty()) {
        Txt(L"kayıtlı config yok", RXYWH(g_cx, g_cy, g_cw, rowH), f14.Get(), C::textLow);
        g_cy += rowH;
    }
    int del = -1;
    for (size_t i = 0; i < g_cfgFiles.size(); ++i) {
        const float ry = g_cy;
        if (ListRow(g_cx - 8.f, ry, g_cw + 16.f, rowH, g_cfgSel == (int)i)) g_cfgSel = (int)i;
        Txt(g_cfgFiles[i].c_str(), RXYWH(g_cx, ry, g_cw - 150.f, rowH), f14.Get(), C::textHi);
        if (Button(g_cx + g_cw - 136.f, ry + 7.f, 60.f, 30.f, L"Load", false, IC_FILE)) {
            g_cfgStatus = CfgLoad(g_cfgFiles[i].c_str())
                        ? (g_cfgFiles[i] + L" yüklendi") : L"yüklenemedi";
        }
        D2D1_RECT_F dr = RXYWH(g_cx + g_cw - 34.f, ry + rowH * .5f - 13.f, 26.f, 26.f);
        if (Hit(dr)) FillRR(dr, 8.f, Alpha(C::white, 0.05f));
        Icon(IC_X, dr.left + 6.f, dr.top + 6.f, 14.f, Hit(dr) ? C::red : C::textLow, 2.f);
        if (Hit(dr) && g_in.Clicked()) del = (int)i;
        g_cy += rowH;
    }
    if (del >= 0 && del < (int)g_cfgFiles.size()) {
        CfgDelete(g_cfgFiles[del].c_str());
        CfgList(g_cfgFiles);
        if (g_cfgSel >= (int)g_cfgFiles.size()) g_cfgSel = 0;
    }
    CardClose(L);

    Group(R, L"Manage");
    CardOpen(R, L"SLOTS", H_Field + 14.f + 44.f + 10.f + 44.f + 30.f);
    {
        static const wchar_t* slots[] = { L"default", L"legit", L"rage", L"stream" };
        static int slot = 0;
        D2D1_RECT_F box = RXYWH(g_cx, g_cy + 36.f, g_cw, 46.f);
        Txt(L"Slot", RXYWH(g_cx, g_cy + 6.f, g_cw, 20.f), f15.Get(), C::textHi);
        const bool hot = Hit(box);
        if (hot && g_in.Clicked()) slot = (slot + 1) % 4;
        FillRR(box, 10.f, C::input);
        StrokeRR(box, 10.f, hot ? C::lineHard : C::lineSoft);
        Txt(slots[slot], RXYWH(box.left + 16.f, box.top, g_cw - 48.f, 46.f), f15.Get(), C::textHi);
        Icon(IC_CHEVRON, box.right - 32.f, box.top + 14.f, 18.f, C::textLow, 2.f);
        g_cy += H_Field + 14.f;

        const float bw = (g_cw - 10.f) * .5f;
        if (Button(g_cx, g_cy, bw, 44.f, L"Save", true, IC_SAVE)) {
            g_cfgStatus = CfgSave(slots[slot]) ? (std::wstring(slots[slot]) + L" kaydedildi")
                                               : L"kaydedilemedi";
            CfgList(g_cfgFiles);
        }
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Load", false, IC_FILE)) {
            g_cfgStatus = CfgLoad(slots[slot]) ? (std::wstring(slots[slot]) + L" yüklendi")
                                               : L"bulunamadı";
        }
        g_cy += 54.f;
        if (Button(g_cx, g_cy, bw, 44.f, L"Reset", false, IC_REFRESH)) { g_cfg = Cfg(); g_cfgStatus = L"varsayılana döndü"; }
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Open folder", false, IC_FILE)) {
            CfgEnsureDir();
            ShellExecuteW(nullptr, L"open", L"configs", nullptr, nullptr, SW_SHOWNORMAL);
        }
        g_cy += 54.f;
        if (!g_cfgStatus.empty())
            Txt(g_cfgStatus.c_str(), RXYWH(g_cx, g_cy, g_cw, 24.f), f12.Get(), C::accent);
    }
    CardClose(R);
}

// ------------------------------------------------------------- tanılama --
static void ScGame(Stack L, Stack R) {
    const game::Resolved r = game::Info();
    const esp::Status st = esp::Info();

    Group(L, L"Bağlantı");
    CardOpen(L, L"PROCESS", 7 * 26.f + 14.f + 44.f);
    wchar_t b[128];
    auto line = [&](const wchar_t* k, const wchar_t* v, const Col& c) {
        Txt(k, RXYWH(g_cx, g_cy, 150.f, 26.f), f13.Get(), C::textLow);
        Txt(v, RXYWH(g_cx, g_cy, g_cw, 26.f), f13.Get(), c, AL_R);
        g_cy += 26.f;
    };
    line(L"Durum", mem::Attached() ? L"bağlı" : L"bağlı değil",
         mem::Attached() ? C::green : C::red);
    line(L"Eşleşen süreç", mem::Attached() ? mem::ProcName() : L"—", C::textHi);
    swprintf_s(b, L"%d", mem::Candidates());            line(L"Aday süreç", b, C::textHi);
    swprintf_s(b, L"%lu", mem::Pid());                  line(L"PID", b, C::textHi);
    swprintf_s(b, L"0x%llX", (unsigned long long)mem::Base()); line(L"Modül", b, C::textHi);
    swprintf_s(b, L"%.1f MB", mem::Size() / 1048576.0); line(L"Boyut", b, C::textHi);
    swprintf_s(b, L"%lu", mem::LastError());
    line(L"Son hata", mem::LastError() ? b : L"yok", mem::LastError() ? C::red : C::textMid);
    g_cy += 14.f;
    if (Button(g_cx, g_cy, g_cw, 44.f, L"Yeniden bağlan", true, IC_REFRESH)) game::Shutdown();
    g_cy += 44.f;
    CardClose(L);

    CardOpen(L, L"ADRESLER", 6 * 26.f);
    swprintf_s(b, L"b%d", r.build);
    line(L"Build", r.build ? b : L"bulunamadı", r.build ? C::green : C::red);
    swprintf_s(b, L"%d / 9", r.score);                  line(L"Eşleşme puanı", b,
        r.score >= 6 ? C::green : C::red);
    swprintf_s(b, L"0x%llX", (unsigned long long)r.world);    line(L"World", b, C::textHi);
    swprintf_s(b, L"0x%llX", (unsigned long long)r.replay);   line(L"ReplayIface", b, C::textHi);
    swprintf_s(b, L"0x%llX", (unsigned long long)r.viewport); line(L"ViewPort", b, C::textHi);
    swprintf_s(b, L"0x%llX", (unsigned long long)r.aimingAt); line(L"AimingAt", b, C::textHi);
    CardClose(L);

    Group(R, L"Okuma");
    CardOpen(R, L"SNAPSHOT", 9 * 26.f);
    const game::Snapshot& s = esp::Snap();
    line(L"Çözüldü", st.resolved ? L"evet" : L"hayır", st.resolved ? C::green : C::red);
    swprintf_s(b, L"%d / %d", st.drawn, st.entities);   line(L"Çizilen / ped", b,
        st.entities ? C::green : C::textMid);
    swprintf_s(b, L"0x%llX", (unsigned long long)s.localPed); line(L"Local ped", b,
        s.localPed ? C::textHi : C::red);
    swprintf_s(b, L"%.0f  %.0f  %.0f", s.localPos.x, s.localPos.y, s.localPos.z);
    line(L"Konum", b, C::textHi);
    swprintf_s(b, L"%d x %d", s.screenW, s.screenH);    line(L"Oyun ekranı", b, C::textHi);
    swprintf_s(b, L"%.2f ms", st.readMs);               line(L"Okuma süresi", b, C::textHi);
    swprintf_s(b, L"%.0f", st.fps);                     line(L"Overlay FPS", b,
        st.fps >= 80.f ? C::green : (st.fps >= 45.f ? C::amber : C::red));
    line(L"Yazma hakkı", mem::CanWrite() ? L"var" : L"yok",
         mem::CanWrite() ? C::green : C::red);
    line(L"Silent hook", silent::Status(),
         silent::Resolved() ? C::green : C::textMid);
    CardClose(R);

    CardOpen(R, L"NOT", 86.f);
    Txt(st.text.empty() ? L"sorun görünmüyor" : st.text.c_str(),
        RXYWH(g_cx, g_cy, g_cw, 24.f), f13.Get(), st.text.empty() ? C::textMid : C::red);
    Txt(L"ESP kapalıysa overlay hiç açılmaz · oyun tam ekran (exclusive) ise",
        RXYWH(g_cx, g_cy + 26.f, g_cw, 22.f), f11.Get(), C::textLow);
    Txt(L"overlay görünmez, pencereli/kenarlıksız moda al.",
        RXYWH(g_cx, g_cy + 46.f, g_cw, 22.f), f11.Get(), C::textLow);
    g_cy += 86.f;
    CardClose(R);
}

// ------------------------------------------------------- CWeaponInfo dump --
// CWeaponInfo alanları silah başına STATİK: ateş ederken değişmiyorlar.
// Bulma yolu bu yüzden "silah A ile anlık görüntü al → silah B'ye geç →
// değişen satırlara bak". Değişenler silaha özgü alanlar; geri tepme,
// dağılma, hasar ve atış hızı bunların içinde.
namespace {

constexpr uint32_t kDumpSpan = 0x400;              // 1 KB = 256 float
constexpr int      kDumpSlots = kDumpSpan / 4;

float     g_dumpBase[kDumpSlots]{};                // anlık görüntü
bool      g_dumpHasBase = false;
unsigned  g_dumpBaseHash = 0;
int       g_dumpSel = -1;                          // seçili offset indeksi
float     g_dumpOrig = 0.f;                        // "0 yaz"dan önceki değer
int       g_dumpWrote = -1;
bool      g_dumpOnlyDiff = false;
bool      g_dumpHideZero = true;

bool PlausibleFloat(float v) {
    if (!std::isfinite(v)) return false;
    const float a = fabsf(v);
    return a == 0.f || (a > 1e-4f && a < 1e6f);
}

} // namespace

static void ScDump(Stack L, Stack R) {
    const game::Snapshot& s = esp::Snap();
    const uintptr_t info = s.resolved ? game::LocalWeaponInfo(s.localPed) : 0;

    float cur[kDumpSlots]{};
    bool  ok = false;
    if (info) ok = mem::ReadRaw(info, cur, sizeof(cur));

    unsigned hash = 0;
    if (info) hash = mem::Read<unsigned>(info + game::OFF_WINFO_HASH);

    wchar_t b[160];

    Group(L, L"CWeaponInfo");
    CardOpen(L, L"KAYNAK", 6 * 26.f + 14.f + 44.f + 10.f + 44.f);
    auto line = [&](const wchar_t* k, const wchar_t* v, const Col& c) {
        Txt(k, RXYWH(g_cx, g_cy, 170.f, 26.f), f13.Get(), C::textLow);
        Txt(v, RXYWH(g_cx, g_cy, g_cw, 26.f), f13.Get(), c, AL_R);
        g_cy += 26.f;
    };
    swprintf_s(b, L"0x%llX", (unsigned long long)s.localPed);
    line(L"Local ped", s.localPed ? b : L"—", s.localPed ? C::textHi : C::red);
    swprintf_s(b, L"0x%llX", (unsigned long long)info);
    line(L"CWeaponInfo", info ? b : L"çözülmedi", info ? C::green : C::red);
    swprintf_s(b, L"0x%08X", hash);
    line(L"Hash", hash ? b : L"—", hash ? C::textHi : C::textMid);
    if (const wchar_t* wn = game::WeaponName(hash)) line(L"Silah", wn, C::green);
    else line(L"Silah", L"tabloda yok", C::amber);
    if (g_dumpHasBase) {
        // Karşılaştırma hangi silahla alındı: aynı silahsa diff anlamsız.
        const wchar_t* bn = game::WeaponName(g_dumpBaseHash);
        if (!bn) { swprintf_s(b, L"0x%08X", g_dumpBaseHash); bn = b; }
        line(L"Görüntü silahı", bn, g_dumpBaseHash == hash ? C::amber : C::green);
    } else {
        line(L"Görüntü silahı", L"alınmadı", C::textLow);
    }

    g_cy += 14.f;
    {
        const float bw = (g_cw - 10.f) * .5f;
        if (Button(g_cx, g_cy, bw, 44.f, L"Anlık görüntü al", true, IC_SAVE) && ok) {
            memcpy(g_dumpBase, cur, sizeof(cur));
            g_dumpHasBase = true;
            g_dumpBaseHash = hash;
        }
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Temizle", false, IC_TRASH)) {
            g_dumpHasBase = false;
            g_dumpSel = -1;
            g_dumpWrote = -1;
        }
    }
    g_cy += 44.f + 10.f;
    if (Button(g_cx, g_cy, g_cw, 44.f, L"Dosyaya dök", false, IC_FILE) && ok) {
        CfgEnsureDir();
        FILE* f = nullptr;
        if (_wfopen_s(&f, L"configs\\weaponinfo_dump.txt", L"wt, ccs=UTF-8") == 0 && f) {
            fwprintf(f, L"CWeaponInfo 0x%llX  hash 0x%08X\n",
                     (unsigned long long)info, hash);
            for (int i = 0; i < kDumpSlots; ++i) {
                if (!PlausibleFloat(cur[i])) continue;
                fwprintf(f, L"+0x%03X  %14.6f", i * 4, cur[i]);
                if (g_dumpHasBase && cur[i] != g_dumpBase[i])
                    fwprintf(f, L"   <- degisti (onceki %.6f)", g_dumpBase[i]);
                fwprintf(f, L"\n");
            }
            fclose(f);
        }
    }
    g_cy += 44.f;
    CardClose(L);

    CardOpen(L, L"NASIL", 108.f);
    Txt(L"1. Silah A elindeyken «Anlık görüntü al»", RXYWH(g_cx, g_cy, g_cw, 22.f), f12.Get(), C::textMid);
    Txt(L"2. Silah B'ye geç — değişen satırlar silaha özgü alanlar",
        RXYWH(g_cx, g_cy + 22.f, g_cw, 22.f), f12.Get(), C::textMid);
    Txt(L"3. Aday satırı seç, «0 yaz», ateş et, etkisine bak",
        RXYWH(g_cx, g_cy + 44.f, g_cw, 22.f), f12.Get(), C::textMid);
    Txt(L"Ateş ederken değer değişmez — bu alanlar statik.",
        RXYWH(g_cx, g_cy + 68.f, g_cw, 22.f), f11.Get(), C::textLow);
    g_cy += 108.f;
    CardClose(L);

    // --------------------------------------------------------------- sağ --
    Group(R, L"Float tablosu");

    if (!ok) {
        CardOpen(R, L"TABLO", 60.f);
        Txt(info ? L"okuma başarısız" : L"silah bulunamadı — eline bir silah al",
            RXYWH(g_cx, g_cy + 16.f, g_cw, 22.f), f13.Get(), C::red, AL_C);
        g_cy += 60.f;
        CardClose(R);
        return;
    }

    CardOpen(R, L"FİLTRE", CH(2, 0, 0) + 10.f + 44.f);
    R_(L"Sadece değişenler", g_dumpOnlyDiff);
    R_(L"Sıfırları gizle", g_dumpHideZero);
    g_cy += 10.f;
    {
        const float bw = (g_cw - 10.f) * .5f;
        const bool canPoke = mem::CanWrite() && g_dumpSel >= 0;
        if (Button(g_cx, g_cy, bw, 44.f, L"Seçiliye 0 yaz", true, IC_PLAY) && canPoke) {
            g_dumpOrig = cur[g_dumpSel];
            g_dumpWrote = g_dumpSel;
            mem::Write<float>(info + (uintptr_t)g_dumpSel * 4, 0.f);
        }
        if (Button(g_cx + bw + 10.f, g_cy, bw, 44.f, L"Geri al", false, IC_REFRESH) &&
            g_dumpWrote >= 0 && mem::CanWrite()) {
            mem::Write<float>(info + (uintptr_t)g_dumpWrote * 4, g_dumpOrig);
            g_dumpWrote = -1;
        }
    }
    g_cy += 44.f;
    CardClose(R);

    // Satır sayısını önce sayıyoruz: kart yüksekliği buna göre.
    int rows = 0;
    for (int i = 0; i < kDumpSlots; ++i) {
        if (!PlausibleFloat(cur[i])) continue;
        if (g_dumpHideZero && cur[i] == 0.f) continue;
        if (g_dumpOnlyDiff && (!g_dumpHasBase || cur[i] == g_dumpBase[i])) continue;
        ++rows;
    }

    const float rowH = 24.f;
    CardOpen(R, L"OFFSET / DEĞER", 26.f + (rows ? rows : 1) * rowH);
    Txt(L"OFFSET", RXYWH(g_cx, g_cy, 90.f, 20.f), f11caps.Get(), C::textLow, AL_L, 1.1f);
    Txt(L"DEĞER", RXYWH(g_cx + 96.f, g_cy, 110.f, 20.f), f11caps.Get(), C::textLow, AL_R, 1.1f);
    if (g_dumpHasBase)
        Txt(L"ÖNCEKİ", RXYWH(g_cx + 216.f, g_cy, 110.f, 20.f), f11caps.Get(), C::textLow, AL_R, 1.1f);
    g_cy += 26.f;

    if (!rows) {
        Txt(g_dumpOnlyDiff ? L"değişen alan yok — silah değiştirip tekrar bak"
                           : L"okunabilir float yok",
            RXYWH(g_cx, g_cy, g_cw, 22.f), f12.Get(), C::textLow, AL_C);
        g_cy += rowH;
    }

    for (int i = 0; i < kDumpSlots; ++i) {
        if (!PlausibleFloat(cur[i])) continue;
        if (g_dumpHideZero && cur[i] == 0.f) continue;
        const bool diff = g_dumpHasBase && cur[i] != g_dumpBase[i];
        if (g_dumpOnlyDiff && !diff) continue;

        const float ry = g_cy;
        if (ListRow(g_cx - 8.f, ry, g_cw + 16.f, rowH, g_dumpSel == i)) g_dumpSel = i;

        swprintf_s(b, L"+0x%03X", i * 4);
        Txt(b, RXYWH(g_cx, ry, 90.f, rowH), fcode.Get(),
            (g_dumpWrote == i) ? C::amber : C::textMid);
        swprintf_s(b, L"%.4f", cur[i]);
        Txt(b, RXYWH(g_cx + 96.f, ry, 110.f, rowH), fcode.Get(),
            diff ? C::green : C::textHi, AL_R);
        if (g_dumpHasBase) {
            swprintf_s(b, L"%.4f", g_dumpBase[i]);
            Txt(b, RXYWH(g_cx + 216.f, ry, 110.f, rowH), fcode.Get(),
                diff ? C::amber : C::textLow, AL_R);
        }
        g_cy += rowH;
    }
    CardClose(R);
}

// --------------------------------------------------------------- dağıtıcı --
void ScreenDraw(int nav, int tab, Stack L, Stack R) {
    RosterRefresh();            // friend ve player list ekranları canlı veriyle çalışıyor
    switch (nav) {
    case 0:
        if (tab == 0) ScAimbot(L, R);
        else if (tab == 1) ScSilent(L, R);
        else ScTrigger(L, R);
        break;
    case 1:
        if (tab == 0) ScEsp(L, R);
        else if (tab == 1) ScColors(L, R);
        else ScFriends(L, R);
        break;
    case 2:
        if (tab == 0) ScRadar(L, R);
        else ScMarkers(L, R);
        break;
    case 3:
        if (tab == 0) ScPlayer(L, R);
        else if (tab == 1) ScPlayerList(L, R);
        else if (tab == 2) ScTeleport(L, R);
        else if (tab == 3) ScWeapon(L, R);
        else ScSpectators(L, R);
        break;
    case 4:
        if (tab == 0) ScVehicle(L, R);
        else ScVehicleVisual(L, R);
        break;
    default:
        if (tab == 0) ScGui(L, R);
        else if (tab == 1) ScConfig(L, R);
        else if (tab == 2) ScGame(L, R);
        else ScDump(L, R);
        break;
    }
}
