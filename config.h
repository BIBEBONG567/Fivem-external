// Vortex — ayarlar, tuş atamaları, disk kaydı.
#pragma once
#include "core.h"

struct Bind {
    unsigned vk;      // 0 = atanmamış
    int      mode;    // 0 = hold, 1 = toggle
};

// Tamamı POD: dosyaya blok halinde yazılıyor.
struct Cfg {
    // visuals / esp
    bool  enableEsp = true, visibleOnly = false, ignoreDead = false, ignoreInvisible = false;
    float maxDistance = 500.f;
    bool  box = true;        Col boxCol = C::green;
    int   boxType = 0;
    bool  skeleton = true;   Col skelCol = C::green;
    int   skelType = 0;
    bool  snaplines = false; Col snapCol = C::green;
    int   snapPos = 0;
    bool  name = true;       Col nameCol = C::textHi;
    int   namePos = 0;
    bool  distance = true;   Col distCol = C::textMid;
    bool  weapon = true;     Col wepCol = C::amber;
    bool  showGender = true, showServerId = true;
    bool  headCircle = false; Col headCol = C::red;
    float headRadius = 15.f;
    bool  hat = false;        Col hatCol = C::red;
    float hatHeight = 0.20f, hatRadius = 0.25f;
    bool  crosshair = false;  Col crossCol = C::green;
    bool  hpBar = true;       Col hpCol = C::green;
    int   hpPos = 0;          // 0 sol, 1 sağ, 2 üst, 3 alt
    float hpOffset = 8.f, hpThick = 4.f;
    // önizlemedeki yuva yerleşimi
    bool  armorBar = true;    Col armorCol = C::blue;
    int   hpSlot = 0, armorSlot = 1;        // BarSlot
    int   nameSlot = 0, distSlot = 2, weaponSlot = 1;   // TextSlot
    int   espPreset = 0;                                 // Full / Minimal / Box only
    bool  previewPanel = true;                           // yan panel açık mı
    // aim kemik seçimi (14 nokta, panelden tıklanıyor)
    bool  aimBones[14] = { true, true, true, false, false, false, false,
                           false, false, false, false, false, false, false };

    // aim / aimbot
    bool  aimEnable = false, aimVisible = true, aimIgnoreKnocked = false, aimLockOnFire = true;
    int   aimBone = 0;
    float aimFov = 90.f, aimSmooth = 3.4f, aimDist = 320.f;
    float aimSens = 0.35f;          // piksel → fare sayımı
    float aimMaxStep = 55.f;        // tek tikte en fazla kaç sayım
    bool  aimFovCircle = false;  Col aimFovCol = C::green;
    bool  aimTargetLine = false; Col aimLineCol = C::accent;
    bool  aimIgnoreNpc = false, aimIgnoreDead = true, aimIgnoreInvis = true;
    float aimMiss = 0.f;
    // aim / silent
    bool  slEnable = false, slVisible = false, slFovCircle = false;
    float slFov = 100.f, slDist = 300.f, slMiss = 0.f;
    bool  slShowBone = false;
    int   slIndicator = 0;
    bool  slIgnoreNpc = false, slIgnoreDead = false, slIgnoreInvis = false;
    bool  slBypass = true;          // WaveShield bypass (anticheat silah dogrulama atlama)
    bool  slDynamicCave = true;     // VirtualAllocEx ile cave ayir
    // aim / trigger
    bool  trEnable = false, trScoped = true, trTeamCheck = true;
    float trDelay = 85.f, trBurst = 2.f, trDist = 180.f;
    int   trTarget = 0;
    bool  trIgnoreNpc = false, trIgnoreDead = true, trIgnoreInvis = true;

    // radar
    bool  rdEnable = true, rdLockNorth = true, rdHeight = true;
    float rdZoom = 1.6f, rdSize = 260.f, rdDot = 6.f, rdOpacity = 0.85f;
    int   rdPos = 0, rdShape = 0;
    bool  rdGrid = true, rdRing = true;
    bool  rdEnemy = true;  Col rdEnemyCol = C::red;
    bool  rdTeam = true;   Col rdTeamCol = C::blue;
    bool  rdNpc = false;   Col rdNpcCol = C::white;
    bool  rdVehicles = false; Col rdVehCol = C::accent;
    bool  rdArrowDir = true, rdOffscreen = true;
    float rdDist = 300.f;           // radarın kapsadığı yarıçap (metre)

    // player
    bool  pGod = false, pSemiGod = false;
    float pMinHealth = 70.f;
    bool  pNoFall = false, pNightVision = false, pThermal = false, pAbsorption = false;
    float pAbsorb = 50.f;
    bool  pOffline = false, pNoHunger = false, pMeleeBlock = false, pWarning = false;
    bool  pInvisible = false, pNoCollision = false;
    bool  pHealth = false;  float pHealthVal = 200.f;
    bool  pArmor = false;   float pArmorVal = 100.f;
    bool  pFov = false;     float pFovVal = 90.f;
    bool  pSpeed = false;   float pSpeedMul = 1.0f;
    bool  pNoclip = false;  float pNoclipSpeed = 100.f;
    bool  pStrafe = false;  float pStrafeDelay = 100.f;

    // weapon
    bool  wNoRecoil = true, wNoSpread = true, wRapid = false, wInfAmmo = false, wAutoReload = true;
    float wFireRate = 1.0f, wRecoilMul = 0.0f, wSpreadMul = 0.0f;
    float wDamageMul = 1.0f, wBulletSpeed = 1.0f, wMeleeRange = 2.5f;
    bool  wPenetration = false, wExplosive = false;
    int   wImpact = 0;

    // teleport
    float tpX = 1274.42f, tpY = -3089.11f, tpZ = 42.78f, tpHeight = 0.f;
    bool  tpWaypoint = true, tpKeepVehicle = true, tpFade = false;

    // vehicle
    bool  vGod = false, vNoDamage = false, vInstantRepair = false;
    float vBoost = 1.0f;
    int   vSpawn = 0;
    bool  vEsp = true;  Col vEspCol = C::blue;
    bool  vDistance = true, vDriver = false, vEngineBox = false, vPlate = false;
    float vDist = 250.f;
    int   vEspStyle = 0;

    // friends
    bool  frIgnoreAim = true, frIgnoreTrigger = true, frShowTag = true;
    int   frTagPos = 0;
    Col   frColor = C::blue;

    // arayüz
    bool  sStreamProof = false, sHideAltTab = true, sVsync = true, sLowSpec = true;
    float sRenderDelay = 0.f;
    bool  sAnimations = true, sStars = true, catOn = true;
    bool  blockInput = true;        // menü açıkken oyuna girdi sızmasın
    int   railPos = 0;              // 0 = yan, 1 = alt
    int   sTheme = 0;
    bool  sKeybindList = true, sActiveFeatures = true, sFakeFps = false;
    float sFakeMin = 120.f, sFakeMax = 144.f;
    bool  hudSpectators = true;
    int   hudPos = 0;               // köşe ön ayarı
    int   hudX = 18, hudY = 70;     // gerçek konum (sürüklenebilir)
    int   fpsLimit = 3;             // 0 sınırsız, 1:60, 2:120, 3:144, 4:240
    bool  idleThrottle = true;      // hareket yokken kareyi düşür
    bool  specAlert = true, specAutoHide = false;

    // watermark
    bool  wmOn = true;
    float wmSize = 1.0f;
    int   wmPos = 0;                // 0 üst orta, 1 üst sol, 2 üst sağ
    bool  wmFps = true, wmGpu = true, wmCpu = true, wmRam = true, wmClock = true;

    // tuşlar
    Bind  kMenu      { VK_DELETE, 1 };   // sadece menü tuşu hazır gelir
    Bind  kAimbot    { 0, 0 };
    Bind  kSilent    { 0, 0 };
    Bind  kMagic     { 0, 0 };
    Bind  kTrigger   { 0, 0 };
    Bind  kEsp       { 0, 1 };
    Bind  kRapid     { 0, 0 };
    Bind  kGod       { 0, 1 };
    Bind  kInvisible { 0, 1 };
    Bind  kNoclip    { 0, 1 };
    Bind  kStrafe    { 0, 0 };
};
extern Cfg g_cfg;

// tuş tablosu (keybind listesi için)
struct BindInfo { Bind* bind; bool* value; const wchar_t* name; };
int      BindCount();
BindInfo BindAt(int i);

// tuş çalıştırma
void   BindsUpdate();                       // her kare: hold/toggle durumlarını uygular
void   KeyName(unsigned vk, wchar_t* out, int n);
bool   BindCapturing();
void   BindCaptureStart(Bind* b);
void   BindCaptureKey(unsigned vk);         // pencere mesajından
extern Bind* g_capture;

// -------------------------------------------------------------- arkadaşlar --
// Cfg POD olduğu için liste ayrı dosyada: configs\friends.txt.
// Anahtar server/net id; ad yalnızca listede göstermek için.
struct FriendEnt { int netId; std::wstring name; };

const std::vector<FriendEnt>& Friends();
bool IsFriend(int netId);               // çizim döngüsünden çağrılır, O(1)
void FriendAdd(int netId, const wchar_t* name);
void FriendRemove(int netId);
void FriendClear();
void FriendsLoad();
void FriendsSave();

// disk
void   CfgEnsureDir();
bool   CfgSave(const wchar_t* name);
bool   CfgLoad(const wchar_t* name);
void   CfgList(std::vector<std::wstring>& out);
bool   CfgDelete(const wchar_t* name);
